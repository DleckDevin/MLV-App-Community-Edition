/*
lj92.c
(c) Andrew Baldwin 2014

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lj92.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

//#define SLOW_HUFF
//#define DEBUG

typedef struct _ljp {
    u8* data;
    int datalen;
    int scanstart;
    int ix;
    int x; // Width
    int y; // Height
    int bits; // Bit depth
    int components;  // Components(Nf)
    int writelen; // Write rows this long
    int skiplen; // Skip this many values after each row
    u16* linearize; // Linearization table
    int linlen;
    //int sssshist[16];

    // Huffman table - only one supported, and probably needed
#ifdef SLOW_HUFF
    int* maxcode;
    int* mincode;
    int* valptr;
    u8* huffval;
    int* huffsize;
    int* huffcode;
#else
    u16* hufflut;
    int huffbits;
#endif
    // Parse state
    int cnt;
    u32 b;
    int entropy_error;
    int have_huff;
    int have_sof;
    u16* image;
    u16* rowcache;
    u16* outrow[2];
} ljp;

static int find(ljp* self) {
    while (self->ix < self->datalen) {
        while (self->ix < self->datalen && self->data[self->ix] != 0xff)
            self->ix++;
        if (self->ix >= self->datalen)
            return -1;
        while (self->ix < self->datalen && self->data[self->ix] == 0xff)
            self->ix++;
        if (self->ix >= self->datalen)
            return -1;
        int marker = self->data[self->ix++];
        if (marker != 0x00)
            return marker;
    }
    return -1;
}

#define BEH(ptr) ((((int)(*&ptr))<<8)|(*(&ptr+1)))

static int segment_end(const ljp* self, int minimum_length, int* end) {
    if (self->ix < 0 || self->ix > self->datalen - 2)
        return LJ92_ERROR_CORRUPT;
    int length = BEH(self->data[self->ix]);
    if (length < minimum_length || length > self->datalen - self->ix)
        return LJ92_ERROR_CORRUPT;
    *end = self->ix + length;
    return LJ92_ERROR_NONE;
}

static int parseHuff(ljp* self) {
    int ret = LJ92_ERROR_CORRUPT;
    int end;
    if (segment_end(self, 19, &end) != LJ92_ERROR_NONE)
        return ret;
    const u8* huffhead = &self->data[self->ix]; // xstruct.unpack('>HB16B',self.data[self->ix:self->ix+19])
    const u8* bits = &huffhead[2];
    int hufflen = BEH(huffhead[0]);
    int symbol_count = 0;
    for (int i = 1; i <= 16; i++)
        symbol_count += bits[i];
    if (symbol_count <= 0 || symbol_count > 256 || symbol_count != hufflen - 19)
        return ret;

    int left = 1;
    for (int i = 1; i <= 16; i++) {
        left = (left << 1) - bits[i];
        if (left < 0)
            return ret;
    }
#ifdef SLOW_HUFF
    u8* huffval = calloc((size_t)symbol_count,sizeof(u8));
    if (huffval == NULL) return LJ92_ERROR_NO_MEMORY;
    self->huffval = huffval;
    for (int hix=0;hix<symbol_count;hix++) {
        huffval[hix] = self->data[self->ix+19+hix];
#ifdef DEBUG
        printf("huffval[%d]=%d\n",hix,huffval[hix]);
#endif
    }
    self->ix = end;
    // Generate huffman table
    int k = 0;
    int i = 1;
    int j = 1;
    int huffsize_needed = 1;
    // First calculate how long huffsize needs to be
    while (i<=16) {
        while (j<=bits[i]) {
            huffsize_needed++;
            k = k+1;
            j = j+1;
        }
        i = i+1;
        j = 1;
    }
    // Now allocate and do it
    int* huffsize = calloc(huffsize_needed,sizeof(int));
    if (huffsize == NULL) return LJ92_ERROR_NO_MEMORY;
    self->huffsize = huffsize;
    k = 0;
    i = 1;
    j = 1;
    // First calculate how long huffsize needs to be
    int hsix = 0;
    while (i<=16) {
        while (j<=bits[i]) {
            huffsize[hsix++] = i;
            k = k+1;
            j = j+1;
        }
        i = i+1;
        j = 1;
    }
    huffsize[hsix++] = 0;

    // Calculate the size of huffcode array
    int huffcode_needed = 0;
    k = 0;
    int code = 0;
    int si = huffsize[0];
    while (1) {
        while (huffsize[k] == si) {
            huffcode_needed++;
            code = code+1;
            k = k+1;
        }
        if (huffsize[k] == 0)
            break;
        while (huffsize[k] != si) {
            code = code << 1;
            si = si + 1;
        }
    }
    // Now fill it
    int* huffcode = calloc(huffcode_needed,sizeof(int));
    if (huffcode == NULL) return LJ92_ERROR_NO_MEMORY;
    self->huffcode = huffcode;
    int hcix = 0;
    k = 0;
    code = 0;
    si = huffsize[0];
    while (1) {
        while (huffsize[k] == si) {
            huffcode[hcix++] = code;
            code = code+1;
            k = k+1;
        }
        if (huffsize[k] == 0)
            break;
        while (huffsize[k] != si) {
            code = code << 1;
            si = si + 1;
        }
    }

    i = 0;
    j = 0;

    int* maxcode = calloc(17,sizeof(int));
    if (maxcode == NULL) return LJ92_ERROR_NO_MEMORY;
    self->maxcode = maxcode;
    int* mincode = calloc(17,sizeof(int));
    if (mincode == NULL) return LJ92_ERROR_NO_MEMORY;
    self->mincode = mincode;
    int* valptr = calloc(17,sizeof(int));
    if (valptr == NULL) return LJ92_ERROR_NO_MEMORY;
    self->valptr = valptr;

    while (1) {
        while (1) {
            i++;
            if (i>16)
                break;
            if (bits[i]!=0)
                break;
            maxcode[i] = -1;
        }
        if (i>16)
            break;
        valptr[i] = j;
        mincode[i] = huffcode[j];
        j = j+bits[i]-1;
        maxcode[i] = huffcode[j];
        j++;
    }
    free(huffsize);
    self->huffsize = NULL;
    free(huffcode);
    self->huffcode = NULL;
    ret = LJ92_ERROR_NONE;
#else
    /* Calculate huffman direct lut */
    u8* huffvals = &self->data[self->ix+19];
    int maxbits = 16;
    while (maxbits>0) {
        if (bits[maxbits]) break;
        maxbits--;
    }
    if (maxbits <= 0)
        return ret;
    self->huffbits = maxbits;
    /* Now fill the lut */
    size_t lut_size = (size_t)1 << maxbits;
    u16* hufflut = malloc(lut_size * sizeof(u16));
    if (hufflut == NULL) return LJ92_ERROR_NO_MEMORY;
    for (size_t lut_index = 0; lut_index < lut_size; lut_index++)
        hufflut[lut_index] = UINT16_MAX;
    self->hufflut = hufflut;
    int i = 0;
    int hv = 0;
    int rv = 0;
    int vl = 0; // i
    int hcode;
    int bitsused = 1;
#ifdef DEBUG
    printf("%04x:%x:%d:%x\n",i,huffvals[hv],bitsused,1<<(maxbits-bitsused));
#endif
    while (i < (int)lut_size) {
        if (bitsused>maxbits) {
            break; // Done. Should never get here!
        }
        if (vl >= bits[bitsused]) {
            bitsused++;
            vl = 0;
            continue;
        }
        if (rv == 1 << (maxbits-bitsused)) {
            rv = 0;
            vl++;
            hv++;
            if (hv >= symbol_count)
                break;
#ifdef DEBUG
            printf("%04x:%x:%d:%x\n",i,huffvals[hv],bitsused,1<<(maxbits-bitsused));
#endif
            continue;
        }
        hcode = huffvals[hv];
        hufflut[i] = hcode<<8 | bitsused;
        //printf("%d %d %d\n",i,bitsused,hcode);
        i++;
        rv++;
    }
    ret = LJ92_ERROR_NONE;
#endif
    self->ix = end;
    self->have_huff = 1;
    return ret;
}

static int parseSof3(ljp* self) {
    int end;
    if (segment_end(self, 8, &end) != LJ92_ERROR_NONE)
        return LJ92_ERROR_CORRUPT;
    self->y = BEH(self->data[self->ix+3]);
    self->x = BEH(self->data[self->ix+5]);
    self->bits = self->data[self->ix+2];
    self->components = self->data[self->ix + 7];
    if (self->x <= 0 || self->y <= 0 || self->bits < 1 || self->bits > 16 || self->components <= 0)
        return LJ92_ERROR_CORRUPT;
    if (end - self->ix < 8 + 3 * self->components ||
        self->x > INT_MAX / self->components ||
        (uint64_t)self->x * (uint64_t)self->y > (uint64_t)INT_MAX / (uint64_t)self->components)
        return LJ92_ERROR_CORRUPT;
    self->ix = end;
    self->have_sof = 1;
    return LJ92_ERROR_NONE;
}

static int parseBlock(ljp* self) {
    int end;
    if (segment_end(self, 2, &end) != LJ92_ERROR_NONE)
        return LJ92_ERROR_CORRUPT;
    self->ix = end;
    return LJ92_ERROR_NONE;
}

#ifdef SLOW_HUFF
static int nextbit(ljp* self) {
    if (self->cnt == 0) {
        if (self->ix < 0 || self->ix >= self->datalen) {
            self->entropy_error = 1;
            return 0;
        }
        u8 next = self->data[self->ix++];
        if (next == 0xff) {
            if (self->ix >= self->datalen || self->data[self->ix++] != 0x00) {
                self->entropy_error = 1;
                return 0;
            }
        }
        self->b = next;
        self->cnt = 8;
    }
    int bit = self->b >> 7;
    self->cnt--;
    self->b = (self->b << 1) & 0xff;
    return bit;
}

static int decode(ljp* self) {
    int i = 1;
    int code = nextbit(self);
    while (i <= 16 && code > self->maxcode[i]) {
        i++;
        code = (code << 1) + nextbit(self);
    }
    if (self->entropy_error || i > 16) {
        self->entropy_error = 1;
        return 0;
    }
    int j = self->valptr[i];
    j = j + code - self->mincode[i];
    if (j < 0 || j >= 256) {
        self->entropy_error = 1;
        return 0;
    }
    return self->huffval[j];
}

static int receive(ljp* self,int ssss) {
    if (ssss == 16)
        return 1 << 15;
    int v = 0;
    for (int i = 0; i < ssss; i++)
        v = (v << 1) + nextbit(self);
    return v;
}

static int extend(ljp* self,int v,int t) {
    (void)self;
    if (t == 0) return 0;
    int vt = 1<<(t-1);
    if (v < vt) {
        vt = -((1 << t) - 1);
        v = v + vt;
    }
    return v;
}
#endif

#ifndef SLOW_HUFF
static int entropy_byte(ljp* self, u8* value) {
    if (self->ix < 0 || self->ix >= self->datalen) {
        self->entropy_error = 1;
        return 0;
    }
    *value = self->data[self->ix++];
    if (*value == 0xff) {
        if (self->ix >= self->datalen || self->data[self->ix++] != 0x00) {
            self->entropy_error = 1;
            return 0;
        }
    }
    return 1;
}

static int ensure_bits(ljp* self, int count) {
    while (self->cnt < count) {
        u8 value;
        if (!entropy_byte(self, &value))
            return 0;
        self->b = (self->b << 8) | value;
        self->cnt += 8;
    }
    return 1;
}

static u32 take_bits(ljp* self, int count) {
    if (count == 0)
        return 0;
    u32 value = self->b >> (self->cnt - count);
    self->cnt -= count;
    self->b = self->cnt == 0 ? 0 : self->b & (((u32)1 << self->cnt) - 1);
    return value;
}
#endif

inline static int nextdiff(ljp* self) {
#ifdef SLOW_HUFF
    int t = decode(self);
    if (self->entropy_error)
        return 0;
    int diff = receive(self,t);
    if (self->entropy_error)
        return 0;
    return extend(self,diff,t);
#else
    if (!ensure_bits(self, self->huffbits))
        return 0;
    u32 index = self->b >> (self->cnt - self->huffbits);
    u16 ssssused = self->hufflut[index];
    int usedbits = ssssused & 0xff;
    int t = ssssused >> 8;
    if (ssssused == UINT16_MAX || usedbits <= 0 || usedbits > self->huffbits || t > 16) {
        self->entropy_error = 1;
        return 0;
    }
    take_bits(self, usedbits);
    if (t == 16)
        return 1 << 15;
    if (t == 0)
        return 0;
    if (!ensure_bits(self, t))
        return 0;
    int diff = (int)take_bits(self, t);
    int vt = 1 << (t - 1);
    if (diff < vt)
        diff -= (1 << t) - 1;
    return diff;
#endif
}

static int finish_entropy(ljp* self) {
    if (self->entropy_error || self->ix < 0 || self->ix > self->datalen - 2)
        return LJ92_ERROR_CORRUPT;
    if (self->data[self->ix] != 0xff || self->data[self->ix + 1] != 0xd9)
        return LJ92_ERROR_CORRUPT;
    return LJ92_ERROR_NONE;
}

static int output_value(ljp* self, int value, int* output) {
    if (self->linearize) {
        if (value < 0 || value >= self->linlen)
            return LJ92_ERROR_CORRUPT;
        *output = self->linearize[value];
    } else {
        *output = value;
    }
    return LJ92_ERROR_NONE;
}

static int parsePred6(ljp* self) {
    int ret = LJ92_ERROR_CORRUPT;
    self->ix = self->scanstart;
    int scan_length;
    if (segment_end(self, 6, &scan_length) != LJ92_ERROR_NONE)
        return ret;
    self->ix = scan_length;
    self->cnt = 0;
    self->b = 0;
    self->entropy_error = 0;
    int write = self->writelen;
    int c = 0;
    int pixels = self->y * self->x;
    u16* out = self->image;
    u16* temprow;
    u16* thisrow = self->outrow[0];
    u16* lastrow = self->outrow[1];

    int diff;
    int Px;
    int col = 0;
    int left = 0;
    int linear;

    diff = nextdiff(self);
    if (self->entropy_error)
        return ret;
    Px = 1 << (self->bits-1);
    left = (u16)(Px + diff);
    if (output_value(self, left, &linear) != LJ92_ERROR_NONE)
        return ret;
    thisrow[col++] = (u16)left;
    out[c++] = (u16)linear;
    --write;
    int rowcount = self->x - 1;
    while (rowcount--) {
        diff = nextdiff(self);
        if (self->entropy_error)
            return ret;
        Px = left;
        left = (u16)(Px + diff);
        if (output_value(self, left, &linear) != LJ92_ERROR_NONE)
            return ret;
        thisrow[col++] = (u16)left;
        out[c++] = (u16)linear;
        if (--write == 0) {
            out += self->skiplen;
            write = self->writelen;
        }
    }
    temprow = lastrow;
    lastrow = thisrow;
    thisrow = temprow;
    while (c < pixels) {
        col = 0;
        diff = nextdiff(self);
        if (self->entropy_error)
            return ret;
        Px = lastrow[col];
        left = (u16)(Px + diff);
        if (output_value(self, left, &linear) != LJ92_ERROR_NONE)
            return ret;
        thisrow[col++] = (u16)left;
        out[c++] = (u16)linear;
        rowcount = self->x - 1;
        if (--write == 0) {
            out += self->skiplen;
            write = self->writelen;
        }
        while (rowcount--) {
            diff = nextdiff(self);
            if (self->entropy_error)
                return ret;
            Px = lastrow[col] + ((left - lastrow[col-1]) >> 1);
            left = (u16)(Px + diff);
            if (output_value(self, left, &linear) != LJ92_ERROR_NONE)
                return ret;
            thisrow[col++] = (u16)left;
            out[c++] = (u16)linear;
            if (--write == 0) {
                out += self->skiplen;
                write = self->writelen;
            }
        }
        temprow = lastrow;
        lastrow = thisrow;
        thisrow = temprow;
    }
    if (finish_entropy(self) != LJ92_ERROR_NONE)
        return ret;
    return LJ92_ERROR_NONE;
}

static int parseScan(ljp* self) {
    int scan_end;
    if (segment_end(self, 6, &scan_end) != LJ92_ERROR_NONE)
        return LJ92_ERROR_CORRUPT;
    int compcount = self->data[self->scanstart + 2];
    if (compcount <= 0 || compcount != self->components ||
        compcount > (scan_end - self->scanstart - 6) / 2)
        return LJ92_ERROR_CORRUPT;
    int pred_offset = self->scanstart + 3 + 2 * compcount;
    if (pred_offset + 2 >= scan_end || self->data[pred_offset + 1] != 0 ||
        self->data[pred_offset + 2] != 0)
        return LJ92_ERROR_CORRUPT;
    int pred = self->data[pred_offset];
    if (pred < 0 || pred > 7)
        return LJ92_ERROR_CORRUPT;
    if (pred == 6 && self->components != 1)
        return LJ92_ERROR_CORRUPT;
    if (pred == 6)
        return parsePred6(self);

    self->ix = scan_end;
    self->cnt = 0;
    self->b = 0;
    self->entropy_error = 0;
    u16* out = self->image;
    u16* thisrow = self->outrow[0];
    u16* lastrow = self->outrow[1];

    for (int row = 0; row < self->y; row++) {
        for (int col = 0; col < self->x; col++) {
            int colx = col * self->components;
            for (int c = 0; c < self->components; c++) {
                int Px;
                if ((col == 0) && (row == 0)) {
                    Px = 1 << (self->bits - 1);
                } else if (row == 0) {
                    Px = thisrow[(col - 1) * self->components + c];
                } else if (col == 0) {
                    Px = lastrow[c];
                } else {
                    int prev_colx = (col - 1) * self->components;
                    int left = thisrow[prev_colx + c];
                    switch (pred) {
                        case 0:
                            Px = 0;
                            break;
                        case 1:
                            Px = left;
                            break;
                        case 2:
                            Px = lastrow[colx + c];
                            break;
                        case 3:
                            Px = lastrow[prev_colx + c];
                            break;
                        case 4:
                            Px = left + lastrow[colx + c] - lastrow[prev_colx + c];
                            break;
                        case 5:
                            Px = left + ((lastrow[colx + c] - lastrow[prev_colx + c]) >> 1);
                            break;
                        case 6:
                            Px = lastrow[colx + c] + ((left - lastrow[prev_colx + c]) >> 1);
                            break;
                        case 7:
                            Px = (left + lastrow[colx + c]) >> 1;
                            break;
                        default:
                            return LJ92_ERROR_CORRUPT;
                    }
                }

                int diff = nextdiff(self);
                if (self->entropy_error)
                    return LJ92_ERROR_CORRUPT;
                int value = (u16)(Px + diff);
                int linear;
                if (output_value(self, value, &linear) != LJ92_ERROR_NONE)
                    return LJ92_ERROR_CORRUPT;
                thisrow[colx + c] = (u16)value;
                out[colx + c] = (u16)linear;
            }
        }

        u16* temprow = lastrow;
        lastrow = thisrow;
        thisrow = temprow;
        out += self->x * self->components + self->skiplen;
    }
    if (finish_entropy(self) != LJ92_ERROR_NONE)
        return LJ92_ERROR_CORRUPT;
    return LJ92_ERROR_NONE;
}

static int parseImage(ljp* self) {
    int ret = LJ92_ERROR_NONE;
    while (1) {
        int nextMarker = find(self);
        if (nextMarker == 0xc4)
            ret = parseHuff(self);
        else if (nextMarker == 0xc3)
            ret = parseSof3(self);
        else if (nextMarker == 0xfe)// Comment
            ret = parseBlock(self);
        else if (nextMarker == 0xd9) // End of image
            ret = LJ92_ERROR_CORRUPT;
        else if (nextMarker == 0xda) {
            if (!self->have_huff || !self->have_sof)
                ret = LJ92_ERROR_CORRUPT;
            else {
                self->scanstart = self->ix;
                ret = LJ92_ERROR_NONE;
            }
            break;
        } else if (nextMarker == 0x01 || (nextMarker >= 0xd0 && nextMarker <= 0xd8) ||
                   nextMarker == 0xdd) {
            ret = LJ92_ERROR_CORRUPT;
        } else if (nextMarker == -1) {
            ret = LJ92_ERROR_CORRUPT;
            break;
        } else
            ret = parseBlock(self);
        if (ret != LJ92_ERROR_NONE) break;
    }
    return ret;
}

static int findSoI(ljp* self) {
    int ret = LJ92_ERROR_CORRUPT;
    if (find(self)==0xd8)
        ret = parseImage(self);
    return ret;
}

static void free_memory(ljp* self) {
#ifdef SLOW_HUFF
    free(self->maxcode);
    self->maxcode = NULL;
    free(self->mincode);
    self->mincode = NULL;
    free(self->valptr);
    self->valptr = NULL;
    free(self->huffval);
    self->huffval = NULL;
    free(self->huffsize);
    self->huffsize = NULL;
    free(self->huffcode);
    self->huffcode = NULL;
#else
    free(self->hufflut);
    self->hufflut = NULL;
#endif
    free(self->rowcache);
    self->rowcache = NULL;
}

int lj92_open(lj92* lj,
              uint8_t* data, int datalen,
              int* width,int* height, int* bitdepth, int* components) {
    if (lj == NULL)
        return LJ92_ERROR_BAD_HANDLE;
    *lj = NULL;
    if (data == NULL || datalen <= 0 || width == NULL || height == NULL ||
        bitdepth == NULL || components == NULL)
        return LJ92_ERROR_CORRUPT;

    ljp* self = (ljp*)calloc(1, sizeof(ljp));
    if (self == NULL)
        return LJ92_ERROR_NO_MEMORY;

    self->data = (u8*)data;
    self->datalen = datalen;

    int ret = findSoI(self);

    if (ret == LJ92_ERROR_NONE) {
        size_t row_values = (size_t)self->x * (size_t)self->components;
        if (row_values > SIZE_MAX / (2 * sizeof(u16)))
            ret = LJ92_ERROR_CORRUPT;
        else {
            u16* rowcache = (u16*)calloc(2, row_values * sizeof(u16));
            if (rowcache == NULL)
                ret = LJ92_ERROR_NO_MEMORY;
            else {
                self->rowcache = rowcache;
                self->outrow[0] = rowcache;
                self->outrow[1] = &rowcache[row_values];
            }
        }
    }

    if (ret != LJ92_ERROR_NONE) {
        free_memory(self);
        free(self);
    } else {
        *width = self->x;
        *height = self->y;
        *bitdepth = self->bits;
        *components = self->components;
        *lj = self;
    }
    return ret;
}

int lj92_decode(lj92 lj,
                uint16_t* target,int writeLength, int skipLength,
                uint16_t* linearize,int linearizeLength) {
    ljp* self = lj;
    if (self == NULL)
        return LJ92_ERROR_BAD_HANDLE;
    if (target == NULL || writeLength < self->x * self->components || skipLength < 0 ||
        skipLength > INT_MAX - self->x * self->components ||
        (linearize != NULL && linearizeLength <= 0) ||
        (linearize == NULL && linearizeLength < 0))
        return LJ92_ERROR_CORRUPT;
    self->image = target;
    self->writelen = writeLength;
    self->skiplen = skipLength;
    self->linearize = linearize;
    self->linlen = linearizeLength;
    return parseScan(self);
}

void lj92_close(lj92 lj) {
    ljp* self = lj;
    if (self != NULL)
        free_memory(self);
    free(self);
}

/* Encoder implementation */

typedef struct _lje {
    uint16_t* image;
    int width;
    int height;
    int bitdepth;
    int readLength;
    int skipLength;
    uint16_t* delinearize;
    int delinearizeLength;
    uint8_t* encoded;
    int encodedWritten;
    int encodedLength;
    int hist[18]; // SSSS frequency histogram
    int bits[18];
    int huffval[18];
    u16 huffenc[18];
    u16 huffbits[18];
    int huffsym[18];
} lje;

static inline int differenceCategory(int32_t diff) {
    return diff ? 32 - __builtin_clz((unsigned)abs(diff)) : 0;
}

static int encoder_sample(const lje* self, uint16_t input, uint16_t* output) {
    uint32_t value = input;
    if (self->delinearize) {
        if (self->delinearizeLength <= 0 || value >= (uint32_t)self->delinearizeLength)
            return LJ92_ERROR_TOO_WIDE;
        value = self->delinearize[value];
    }
    uint32_t max_value = self->bitdepth == 16 ? UINT32_C(65536) : (UINT32_C(1) << self->bitdepth);
    if (value >= max_value)
        return LJ92_ERROR_TOO_WIDE;
    *output = (uint16_t)value;
    return LJ92_ERROR_NONE;
}

int frequencyScan(lje* self) {
    // Scan through the tile using the standard type 6 prediction
    // Need to cache the previous 2 row in target coordinates because of tiling
    uint16_t* pixel = self->image;
    int pixcount = self->width*self->height;
    int scan = self->readLength;
    uint16_t* rowcache = (uint16_t*)calloc(2, (size_t)self->width * sizeof(uint16_t));
    if (!rowcache) return LJ92_ERROR_NO_MEMORY;
    uint16_t* rows[2];
    rows[0] = rowcache;
    rows[1] = &rowcache[self->width];

    int col = 0;
    int row = 0;
    int Px = 0;
    int32_t diff = 0;
    //int maxval = (1 << self->bitdepth);
    while (pixcount--) {
        uint16_t p;
        int sample_result = encoder_sample(self, *pixel, &p);
        if (sample_result != LJ92_ERROR_NONE) {
            free(rowcache);
            return sample_result;
        }
        rows[1][col] = p;

        if ((row == 0)&&(col == 0))
            Px = 1 << (self->bitdepth-1);
        else if (row == 0)
            Px = rows[1][col-1];
        else if (col == 0)
            Px = rows[0][col];
        else
            Px = rows[0][col] + ((rows[1][col-1] - rows[0][col-1])>>1);
        diff = rows[1][col] - Px;
        diff = diff%65536;
        diff = (int16_t)diff;
        self->hist[differenceCategory(diff)]++;
        //printf("%d %d %d %d %d %d\n",col,row,p,Px,diff,ssss);
        pixel++;
        scan--;
        col++;
        if (scan==0) { pixel += self->skipLength; scan = self->readLength; }
        if (col==self->width) {
            uint16_t* tmprow = rows[1];
            rows[1] = rows[0];
            rows[0] = tmprow;
            col=0;
            row++;
        }
    }
#ifdef DEBUG
    int sort[17];
    for (int h=0;h<17;h++) {
        sort[h] = h;
        printf("%d:%d\n",h,self->hist[h]);
    }
#endif
    free(rowcache);
    return LJ92_ERROR_NONE;
}

void createEncodeTable(lje* self) {
    float freq[18];
    int codesize[18];
    int others[18];

    // Calculate frequencies
    float totalpixels = self->width * self->height;
    for (int i=0;i<17;i++) {
        freq[i] = (float)(self->hist[i])/totalpixels;
#ifdef DEBUG
        printf("%d:%f\n",i,freq[i]);
#endif
        codesize[i] = 0;
        others[i] = -1;
    }
    codesize[17] = 0;
    others[17] = -1;
    freq[17] = 1.0f;

    float v1f,v2f;
    int v1,v2;

    while (1) {
        v1f=3.0f;
        v1=-1;
        for (int i=0;i<18;i++) {
            if ((freq[i]<=v1f) && (freq[i]>0.0f)) {
                v1f = freq[i];
                v1 = i;
            }
        }
#ifdef DEBUG
        printf("v1:%d,%f\n",v1,v1f);
#endif
        v2f=3.0f;
        v2=-1;
        for (int i=0;i<18;i++) {
            if (i==v1) continue;
            if ((freq[i]<v2f) && (freq[i]>0.0f)) {
                v2f = freq[i];
                v2 = i;
            }
        }
        if (v2==-1) break; // Done

        freq[v1] += freq[v2];
        freq[v2] = 0.0f;

        while (1) {
            codesize[v1]++;
            if (others[v1]==-1) break;
            v1 = others[v1];
        }
        others[v1] = v2;
        while (1) {
            codesize[v2]++;
            if (others[v2]==-1) break;
            v2 = others[v2];
        }
    }
    int* bits = self->bits;
    memset(bits,0,sizeof(self->bits));
    for (int i=0;i<18;i++) {
        if (codesize[i]!=0) {
            bits[codesize[i]]++;
        }
    }
#ifdef DEBUG
    for (int i=0;i<18;i++) {
        printf("bits:%d,%d,%d\n",i,bits[i],codesize[i]);
    }
#endif
    //adjust bits, this step is a must to remove a code with all ones
    //and fix bug of overriding SSSS-0 category with the code with all ones.
    int I = 17;
    while(1) {
        if(bits[I] > 0) {
            int J = I - 1;
            do {
                J = J - 1;
            } while(bits[J] <= 0);
            bits[I] = bits[I] - 2;
            bits[I - 1] = bits[I - 1] + 1; 
            bits[J + 1] = bits[J + 1] + 2;
            bits[J] = bits [J] - 1;
        } else {
            I = I - 1;
            if(I != 16) {
                continue;
            }
            while(bits[I] == 0) {
                I = I - 1;
            }
            bits[I] = bits[I] - 1;
            break;
        }  
    }
#ifdef DEBUG
for (int i=0;i<18;i++) {
    printf("Adjusted bits:%d,%d,%d\n",i,bits[i],codesize[i]);
}
#endif
    int* huffval = self->huffval;
    int i=1;
    int k=0;
    int j;
    memset(huffval,0,sizeof(self->huffval));
    while (i<=32) {
        j=0;
        while (j<17) {
            if (codesize[j]==i) {
                huffval[k++] = j;
            }
            j++;
        }
        i++;
    }
#ifdef DEBUG
    for (i=0;i<18;i++) {
        printf("i=%d,huffval[i]=%x\n",i,huffval[i]);
    }
#endif
    int maxbits = 16;
    while (maxbits>0) {
        if (bits[maxbits]) break;
        maxbits--;
    }
    u16* huffenc = self->huffenc;
    u16* huffbits = self->huffbits;
    int* huffsym = self->huffsym;
    memset(huffenc,0,sizeof(self->huffenc));
    memset(huffbits,0,sizeof(self->huffbits));
    memset(self->huffsym,0,sizeof(self->huffsym));
    i = 0;
    //int hv = 0;
    int rv = 0;
    int vl = 0; // i
    //int hcode;
    int bitsused = 1;
    int sym = 0;
    //printf("%04x:%x:%d:%x\n",i,huffvals[hv],bitsused,1<<(maxbits-bitsused));
    while (i<1<<maxbits) {
        if (bitsused>maxbits) {
            break; // Done. Should never get here!
        }
        if (vl >= bits[bitsused]) {
            bitsused++;
            vl = 0;
            continue;
        }
        if (rv == 1 << (maxbits-bitsused)) {
            rv = 0;
            vl++;
            //hv++;
            //printf("%04x:%x:%d:%x\n",i,huffvals[hv],bitsused,1<<(maxbits-bitsused));
            continue;
        }
        huffbits[sym] = bitsused;
        huffenc[sym++] = i>>(maxbits-bitsused);
        //printf("%d %d %d\n",i,bitsused,hcode);
        i+= (1<<(maxbits-bitsused));
        rv = 1<<(maxbits-bitsused);
    }
    for (i=0;i<18;i++) {
        if (huffbits[i]>0) {
            huffsym[huffval[i]] = i;
        }
#ifdef DEBUG
        printf("huffval[%d]=%d,huffenc[%d]=%x,bits=%d\n",i,huffval[i],i,huffenc[i],huffbits[i]);
#endif
        if (huffbits[i]>0) {
            huffsym[huffval[i]] = i;
        }
    }
#ifdef DEBUG
    for (i=0;i<18;i++) {
        printf("huffsym[%d]=%d\n",i,huffsym[i]);
    }
#endif
}

void writeHeader(lje* self) {
    int w = self->encodedWritten;
    uint8_t* e = self->encoded;
    e[w++] = 0xff; e[w++] = 0xd8; //SOI
    e[w++] = 0xff; e[w++] = 0xc4; //HUFF
    // Write HUFF
        int count = 0;
        for (int i=0;i<17;i++) {
            count += self->bits[i];
        }
        e[w++] = 0x0; e[w++] = 17+2+count; //Lf, frame header length
        e[w++] = 0; // Table ID
        for (int i=1;i<17;i++) {
            e[w++] = self->bits[i];
        }
        for (int i=0;i<count;i++) {
            e[w++] = self->huffval[i];
        }
    e[w++] = 0xff; e[w++] = 0xc3; //SOF3
        // Write SOF
        e[w++] = 0x0; e[w++] = 11; //Lf, frame header length
        e[w++] = self->bitdepth;
        e[w++] = self->height>>8; e[w++] = self->height&0xFF;
        e[w++] = self->width>>8; e[w++] = self->width&0xFF;
        e[w++] = 1; // Components
        e[w++] = 0; // Component ID
        e[w++] = 0x11; // Component X/Y
        e[w++] = 0; // Unused (Quantisation)
    e[w++] = 0xff; e[w++] = 0xda; //SCAN
    // Write SCAN
        e[w++] = 0x0; e[w++] = 8; //Ls, scan header length
        e[w++] = 1; // Components
        e[w++] = 0; //
        e[w++] = 0; //
        e[w++] = 6; // Predictor
        e[w++] = 0; //
        e[w++] = 0; //
    self->encodedWritten = w;
}

void writePost(lje* self) {
    int w = self->encodedWritten;
    uint8_t* e = self->encoded;
    e[w++] = 0xff; e[w++] = 0xd9; //EOI
    self->encodedWritten = w;
}

int writeBody(lje* self) {
    // Scan through the tile using the standard type 6 prediction
    // Need to cache the previous 2 row in target coordinates because of tiling
    uint16_t* pixel = self->image;
    int pixcount = self->width*self->height;
    int scan = self->readLength;
    uint16_t* rowcache = (uint16_t*)calloc(2, (size_t)self->width * sizeof(uint16_t));
    if (!rowcache) return LJ92_ERROR_NO_MEMORY;
    uint16_t* rows[2];
    rows[0] = rowcache;
    rows[1] = &rowcache[self->width];

    int col = 0;
    int row = 0;
    int Px = 0;
    int32_t diff = 0;
    uint8_t* out = self->encoded;
    int written = self->encodedWritten;
    uint64_t pending = 0;
    unsigned pendingBits = 0;
    struct {
        uint32_t prefix;
        uint32_t mask;
        unsigned bits;
    } codes[17];
    for (int category = 0; category <= 16; ++category) {
        const int symbol = self->huffsym[category];
        const unsigned magnitudeBits = category == 16 ? 0 : category;
        codes[category].prefix = (uint32_t)self->huffenc[symbol] << magnitudeBits;
        codes[category].mask = (1u << magnitudeBits) - 1;
        codes[category].bits = self->huffbits[symbol] + magnitudeBits;
    }
    while (pixcount--) {
        uint16_t p;
        int sample_result = encoder_sample(self, *pixel, &p);
        if (sample_result != LJ92_ERROR_NONE) {
            free(rowcache);
            return sample_result;
        }
        rows[1][col] = p;

        if ((row == 0)&&(col == 0))
            Px = 1 << (self->bitdepth-1);
        else if (row == 0)
            Px = rows[1][col-1];
        else if (col == 0)
            Px = rows[0][col];
        else
            Px = rows[0][col] + ((rows[1][col-1] - rows[0][col-1])>>1);
        diff = rows[1][col] - Px;
        diff = diff%65536;
        diff = (int16_t)diff;
        const int category = differenceCategory(diff);
        const uint32_t magnitude = ((uint32_t)diff - (diff < 0)) & codes[category].mask;
        pending = (pending << codes[category].bits) | codes[category].prefix | magnitude;
        pendingBits += codes[category].bits;
        while (pendingBits >= 8) {
            pendingBits -= 8;
            const uint8_t byte = pending >> pendingBits;
            if (written >= self->encodedLength - 2 - (byte == 0xff)) {
                free(rowcache);
                return LJ92_ERROR_ENCODER;
            }
            out[written++] = byte;
            if (byte == 0xff) out[written++] = 0;
        }

        pixel++;
        scan--;
        col++;
        if (scan==0) { pixel += self->skipLength; scan = self->readLength; }
        if (col==self->width) {
            uint16_t* tmprow = rows[1];
            rows[1] = rows[0];
            rows[0] = tmprow;
            col=0;
            row++;
        }
    }
    // Flush the final bits
    if (pendingBits) {
        if (written >= self->encodedLength - 2) {
            free(rowcache);
            return LJ92_ERROR_ENCODER;
        }
        out[written++] = pending << (8 - pendingBits);
    }
#ifdef DEBUG
    int sort[18];
    for (int h=0;h<18;h++) {
        sort[h] = h;
        printf("%d:%d\n",h,self->hist[h]);
    }
    printf("Total bytes: %d\n",written);
#endif
    free(rowcache);
    self->encodedWritten = written;
    return LJ92_ERROR_NONE;
}
int lj92_encode_into(uint16_t *image, int width, int height, int bitdepth,
                     int readLength, int skipLength, uint16_t *delinearize, int delinearizeLength,
                     uint8_t *encoded, int capacity, int *encodedLength) {
    if (encodedLength != NULL)
        *encodedLength = 0;
    if (!image || !encoded || !encodedLength || capacity < 66 || width <= 0 || height <= 0 ||
        width > UINT16_MAX || height > UINT16_MAX || width > INT_MAX / height || bitdepth < 1 || bitdepth > 16 ||
        readLength < width || skipLength < 0 || readLength > INT_MAX - skipLength ||
        (delinearize != NULL && delinearizeLength <= 0) ||
        (delinearize == NULL && delinearizeLength < 0))
        return LJ92_ERROR_ENCODER;
    lje encoder = {0};
    lje *self = &encoder;
    self->image = image;
    self->width = width;
    self->height = height;
    self->bitdepth = bitdepth;
    self->readLength = readLength;
    self->skipLength = skipLength;
    self->delinearize = delinearize;
    self->delinearizeLength = delinearizeLength;
    self->encodedLength = capacity;
    self->encoded = encoded;
    // Scan through data to gather frequencies of ssss prefixes
    int ret = frequencyScan(self);
    if (ret != LJ92_ERROR_NONE) return ret;
    // Create encoded table based on frequencies
    createEncodeTable(self);
    // Write JPEG head and scan header
    writeHeader(self);
    // Scan through and do the compression
    ret = writeBody(self);
    if (ret != LJ92_ERROR_NONE) return ret;
    // Finish
    writePost(self);
#ifdef DEBUG
    printf("written:%d\n",self->encodedWritten);
#endif
    *encodedLength = self->encodedWritten;
    return LJ92_ERROR_NONE;
}

int lj92_encode(uint16_t* image, int width, int height, int bitdepth,
                int readLength, int skipLength,
                uint16_t* delinearize,int delinearizeLength,
                uint8_t** encoded, int* encodedLength) {
    if (encoded != NULL)
        *encoded = NULL;
    if (encodedLength != NULL)
        *encodedLength = 0;
    if (!image || !encoded || !encodedLength || width <= 0 || height <= 0 ||
        width > UINT16_MAX || height > UINT16_MAX || width > INT_MAX / height ||
        width > (INT_MAX - 200) / 3 / height || bitdepth < 1 || bitdepth > 16 ||
        readLength < width || skipLength < 0 || readLength > INT_MAX - skipLength ||
        (delinearize != NULL && delinearizeLength <= 0) ||
        (delinearize == NULL && delinearizeLength < 0))
        return LJ92_ERROR_ENCODER;
    int capacity = width * height * 3 + 200;
    uint8_t *buffer = malloc(capacity);
    if (!buffer) return LJ92_ERROR_NO_MEMORY;
    int result = lj92_encode_into(image, width, height, bitdepth, readLength, skipLength, delinearize,
                                  delinearizeLength, buffer, capacity, encodedLength);
    if (result != LJ92_ERROR_NONE) {
        free(buffer);
        return result;
    }
    uint8_t *trimmed = realloc(buffer, *encodedLength);
    *encoded = trimmed ? trimmed : buffer;
    return LJ92_ERROR_NONE;
}

