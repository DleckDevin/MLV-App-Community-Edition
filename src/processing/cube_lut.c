/*!
 * \file cube_lut.c
 * \author masc4ii
 * \copyright 2018
 * \brief this module allows loading 1d/3d luts (.cube) and applies them on a picture
 */

#include "cube_lut.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif

#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#define MIN(X, Y) (((X) < (Y)) ? (X) : (Y))
#define MAX(X, Y) (((X) > (Y)) ? (X) : (Y))
#define LIMIT16(X) MAX(MIN(X, 65535), 0)

static inline uint32_t lut_floor_index(float coordinate, uint32_t dimension)
{
    if (!(coordinate > 0.0f)) return 0;
    if (coordinate >= (float)(dimension - 1)) return dimension - 1;
    return (uint32_t)coordinate;
}

static inline uint16_t lut_mix_value(uint16_t input, float output, float factor1, float factor2)
{
    float value = input * factor2 + output * 65535.0f * factor1;
    if (!(value > 0.0f)) return 0;
    if (value >= 65535.0f) return 65535;
    return (uint16_t)(value + 0.5f);
}

//Switch here between trilinear and tetrahedral interpolation
//#define USE_TRILIN_INT

#define LUT3D_INDEX(r, g, b, dim, dim2) (((r) + (g)*(dim) + (b)*(dim2)) * 3)

// //////////////
//Interpolation functions
#if QT_NO_DEBUG
static inline float lerp(float x, float x1, float x2, float q00, float q01) {
#else
float lerp(float x, float x1, float x2, float q00, float q01) {
#endif
    if( ( x2 - x1 ) == 0 ) return q00;
    else return ( ( ( x2 - x ) / ( x2 - x1 ) ) * q00 ) + ( ( ( x - x1 ) / ( x2 - x1 ) ) * q01 );
}

static inline float biLerp(float x, float y, float q11, float q12, float q21, float q22, float x1, float x2, float y1, float y2) {
  float r1 = lerp(x, x1, x2, q11, q21);
  float r2 = lerp(x, x1, x2, q12, q22);

  return lerp(y, y1, y2, r1, r2);
}

static inline float triLerp(float x, float y, float z, float q000, float q001, float q010, float q011, float q100, float q101, float q110, float q111, float x1, float x2, float y1, float y2, float z1, float z2) {
  float x00 = lerp(x, x1, x2, q000, q100);
  float x10 = lerp(x, x1, x2, q010, q110);
  float x01 = lerp(x, x1, x2, q001, q101);
  float x11 = lerp(x, x1, x2, q011, q111);
  float r0 = lerp(y, y1, y2, x00, x10);
  float r1 = lerp(y, y1, y2, x01, x11);

  return lerp(z, z1, z2, r0, r1);
}
// //////////////

//Initialize LUT object
lut_t * init_lut( void )
{
    lut_t *lut = calloc( 1, sizeof( lut_t ) );
    if( lut ) lut->intensity = 100;
    return lut;
}

//Unload the whole lut object
void free_lut(lut_t *lut)
{
    if( lut )
    {
        unload_lut( lut );
        free( lut );
    }
}

static int allocate_lut( lut_t *lut, unsigned int dimension, int is3d, uint32_t *size )
{
    if( lut->cube || dimension < 2 || dimension > UINT16_MAX ) return 0;
    uint64_t count = (uint64_t)dimension * 3;
    if( is3d ) count *= (uint64_t)dimension * dimension;
    if( count > UINT32_MAX || count > SIZE_MAX / sizeof(float) ) return 0;
    lut->cube = malloc( count * sizeof(float) );
    if( !lut->cube ) return 0;
    lut->dimension = dimension;
    lut->is3d = is3d;
    *size = count;
    return 1;
}

int load_lut( lut_t *lut, char *filename, char *error_message )
{
    if( !lut || !error_message ) return -1;
    unload_lut( lut );
    unsigned int dimension;
    unsigned int i = 0;
    char line[250];
    uint32_t lut_size = 0;
    float r, g, b;
    float inMin, inMax;

    FILE *fp = filename ? fopen( filename, "r" ) : NULL;
    if( !fp )
    {
        sprintf( error_message, "Cannot open LUT file." );
        return -1;
    }

    //Settings standard parameters, which mustn't be in cube file
    for( int i = 0; i < 3; i++ )
    {
        lut->domain_min[i] = 0.0;
        lut->domain_max[i] = 1.0;
    }

    while( fgets (line, 250, fp) != NULL ) //No more than 250 characters on the line, cube specification
    {
        if(line[0] == '#' || line[0] == '\n' || line[0] == '\r') //Comment, just skip this line
        {
#ifndef STDOUT_SILENT
            printf("Comment line found and ignored\n");
#endif
            continue;
        }
        else if( sscanf(line, "TITLE%*[ \t]%199[^\n]", lut->title ) == 1)
        {
#ifndef STDOUT_SILENT
            printf("TITLE %s\n", lut->title);
#endif
            continue;
        }
        else if( sscanf(line, "LUT_1D_SIZE%*[ \t]%9u", &dimension) == 1)
        {
            if( !allocate_lut( lut, dimension, 0, &lut_size ) ) goto invalid_lut;
            continue;
        }
        else if( sscanf(line, "LUT_3D_SIZE%*[ \t]%9u", &dimension) == 1)
        {
            if( !allocate_lut( lut, dimension, 1, &lut_size ) ) goto invalid_lut;
            continue;
        }
        else if( sscanf(line, "%f%*[ \t]%f%*[ \t]%f%*[^\n]", &r, &g, &b ) == 3) //Read data
        {
            if( !isfinite(r) || !isfinite(g) || !isfinite(b) ) goto invalid_lut;
            if(!lut_size || i >= lut_size) //File with invalid header or file is too long
            {
                sprintf(error_message, "File with invalid header or file is too long.");
#ifndef STDOUT_SILENT
                printf("%s\n", error_message);
#endif
                unload_lut( lut );
                fclose( fp );
                return -1;
            }
#ifndef STDOUT_SILENT
            printf("Data line #%d values: r = %f, g = %f, b = %f\n", i/3, r, g, b);
#endif
            lut->cube[i+0] = r;
            lut->cube[i+1] = g;
            lut->cube[i+2] = b;
            i+=3;
        }
        else if( sscanf(line, "DOMAIN_MIN%*[ \t]%f%*[ \t]%f%*[ \t]%f%*[^\n]", &lut->domain_min[0], &lut->domain_min[1], &lut->domain_min[2]) == 3) //Read domain min values
        {
#ifndef STDOUT_SILENT
            printf("DOMAIN_MIN %f %f %f\n", lut->domain_min[0], lut->domain_min[1], lut->domain_min[2]);
#endif
            continue;
        }
        else if( sscanf(line, "DOMAIN_MAX%*[ \t]%f%*[ \t]%f%*[ \t]%f%*[^\n]", &lut->domain_max[0], &lut->domain_max[1], &lut->domain_max[2]) == 3) //Read domain max values
        {
#ifndef STDOUT_SILENT
            printf("DOMAIN_MAX %f %f %f\n", lut->domain_max[0], lut->domain_max[1], lut->domain_max[2]);
#endif
            continue;
        }
        else if( sscanf(line, "LUT_1D_INPUT_RANGE%*[ \t]%f%*[ \t]%f%*[^\n]", &inMin, &inMax) == 2) //Read input range values (Resolve created)
        {
            if( !isfinite(inMin) || !isfinite(inMax) || inMax <= inMin ) goto invalid_lut;
            for( int channel = 0; channel < 3; ++channel )
            {
                lut->domain_min[channel] = inMin;
                lut->domain_max[channel] = inMax;
            }
#ifndef STDOUT_SILENT
            printf("LUT_1D_INPUT_RANGE %f %f\n", inMin, inMax);
#endif
            continue;
        }
        else if( sscanf(line, "LUT_3D_INPUT_RANGE%*[ \t]%f%*[ \t]%f%*[^\n]", &inMin, &inMax) == 2) //Read input range values (Resolve created)
        {
            if( !isfinite(inMin) || !isfinite(inMax) || inMax <= inMin ) goto invalid_lut;
            for( int channel = 0; channel < 3; ++channel )
            {
                lut->domain_min[channel] = inMin;
                lut->domain_max[channel] = inMax;
            }
#ifndef STDOUT_SILENT
            printf("LUT_3D_INPUT_RANGE %f %f\n", inMin, inMax);
#endif
            continue;
        }
        else goto invalid_lut;
    }

    if( !lut_size || ferror( fp ) ) goto invalid_lut;
    for( int channel = 0; channel < 3; ++channel )
    {
        float range = lut->domain_max[channel] - lut->domain_min[channel];
        if( !isfinite(range) || range <= 0 ) goto invalid_lut;
    }
    if(i < lut_size) //File is too short
    {
        sprintf(error_message, "File too short.");
#ifndef STDOUT_SILENT
        printf("%s\n", error_message);
#endif
        unload_lut( lut );
        fclose( fp );
        return -3;
    }

    fclose( fp );
    return 0;

invalid_lut:
    sprintf( error_message, "Invalid or unsupported LUT file." );
    unload_lut( lut );
    fclose( fp );
    return -2;
}

//Unload the LUT
void unload_lut( lut_t *lut )
{
    if( !lut ) return;
    free( lut->cube );
    lut->cube = NULL;
    lut->title[0] = '\0';
    lut->is3d = 0;
    lut->dimension = 0;
}

//Apply LUT on picture
void apply_lut(lut_t *lut, int width, int height, uint16_t *image)
{
    if( lut->dimension <= 1 || !lut->cube ) return;
    if( lut->intensity > 100 ) lut->intensity = 100;

    float factor1 = (float)lut->intensity / 100.0f;
    float factor2 = 1.0 - factor1;

    const uint32_t dim = lut->dimension;
    const uint32_t dim2 = dim * dim;
    const float *cube = lut->cube;
    const float scaleA = ( lut->dimension - 1 ) / ( lut->domain_max[0] - lut->domain_min[0] );
    const float scaleB = ( lut->dimension - 1 ) / ( lut->domain_max[1] - lut->domain_min[1] );
    const float scaleC = ( lut->dimension - 1 ) / ( lut->domain_max[2] - lut->domain_min[2] );

    const size_t stride_g = (size_t)dim * 3;
    const size_t stride_b = (size_t)dim2 * 3;

#ifdef __APPLE__
    int workers = (height < 8) ? height : 8;
    dispatch_apply(workers, dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^(size_t chunk) {
        int y_start = (chunk * height) / workers;
        int y_end   = ((chunk + 1) * height) / workers;
        for (int y = y_start; y < y_end; y++)
#else
#pragma omp parallel for schedule(static)
    for (int y = 0; y < height; y++)
#endif
    {
        uint16_t *pix = image + ((size_t)y * width * 3);
        if( lut->is3d == 0 )
        {
            for (int x = 0; x < width; x++, pix += 3)
            {
                float red   = ( (float)pix[0] / 65535.0f - lut->domain_min[0] ) * scaleA;
                float green = ( (float)pix[1] / 65535.0f - lut->domain_min[1] ) * scaleB;
                float blue  = ( (float)pix[2] / 65535.0f - lut->domain_min[2] ) * scaleC;

                uint32_t r0 = lut_floor_index(red, dim);
                uint32_t g0 = lut_floor_index(green, dim);
                uint32_t b0 = lut_floor_index(blue, dim);
                uint32_t r1 = (r0 + 1 < dim) ? r0 + 1 : r0;
                uint32_t g1 = (g0 + 1 < dim) ? g0 + 1 : g0;
                uint32_t b1 = (b0 + 1 < dim) ? b0 + 1 : b0;

                float pix00 = cube[r0 * 3 + 0];
                float pix01 = cube[r1 * 3 + 0];
                float pix10 = cube[g0 * 3 + 1];
                float pix11 = cube[g1 * 3 + 1];
                float pix20 = cube[b0 * 3 + 2];
                float pix21 = cube[b1 * 3 + 2];

                float a = lerp( red,   r0, r1, pix00, pix01 );
                float b = lerp( green, g0, g1, pix10, pix11 );
                float c = lerp( blue,  b0, b1, pix20, pix21 );

                pix[0] = lut_mix_value(pix[0], a, factor1, factor2);
                pix[1] = lut_mix_value(pix[1], b, factor1, factor2);
                pix[2] = lut_mix_value(pix[2], c, factor1, factor2);
            }
        }
        else
        {
#ifdef USE_TRILIN_INT
            for (int x = 0; x < width; x++, pix += 3)
            {
                float red   = ( (float)pix[0] / 65535.0f - lut->domain_min[0] ) * scaleA;
                float green = ( (float)pix[1] / 65535.0f - lut->domain_min[1] ) * scaleB;
                float blue  = ( (float)pix[2] / 65535.0f - lut->domain_min[2] ) * scaleC;

                uint32_t r0 = lut_floor_index(red, dim);
                uint32_t g0 = lut_floor_index(green, dim);
                uint32_t b0 = lut_floor_index(blue, dim);
                uint32_t r1 = (r0 + 1 < dim) ? r0 + 1 : r0;
                uint32_t g1 = (g0 + 1 < dim) ? g0 + 1 : g0;
                uint32_t b1 = (b0 + 1 < dim) ? b0 + 1 : b0;

                for( int i = 0; i < 3; i++ )
                {
                    float q000 = cube[LUT3D_INDEX(r0, g0, b0, dim, dim2) + i];
                    float q001 = cube[LUT3D_INDEX(r0, g0, b1, dim, dim2) + i];
                    float q010 = cube[LUT3D_INDEX(r0, g1, b0, dim, dim2) + i];
                    float q011 = cube[LUT3D_INDEX(r0, g1, b1, dim, dim2) + i];
                    float q100 = cube[LUT3D_INDEX(r1, g0, b0, dim, dim2) + i];
                    float q101 = cube[LUT3D_INDEX(r1, g0, b1, dim, dim2) + i];
                    float q110 = cube[LUT3D_INDEX(r1, g1, b0, dim, dim2) + i];
                    float q111 = cube[LUT3D_INDEX(r1, g1, b1, dim, dim2) + i];

                    float out = triLerp(red, green, blue, q000, q001, q010, q011, q100, q101, q110, q111, r0, r1, g0, g1, b0, b1);
                    pix[i] = lut_mix_value(pix[i], out, factor1, factor2);
                }
            }
#else
            for (int x = 0; x < width; x++, pix += 3)
            {
                float red   = ( (float)pix[0] / 65535.0f - lut->domain_min[0] ) * scaleA;
                float green = ( (float)pix[1] / 65535.0f - lut->domain_min[1] ) * scaleB;
                float blue  = ( (float)pix[2] / 65535.0f - lut->domain_min[2] ) * scaleC;

                uint32_t r0 = lut_floor_index(red, dim);
                uint32_t g0 = lut_floor_index(green, dim);
                uint32_t b0 = lut_floor_index(blue, dim);
                uint32_t r1 = (r0 + 1 < dim) ? r0 + 1 : r0;
                uint32_t g1 = (g0 + 1 < dim) ? g0 + 1 : g0;
                uint32_t b1 = (b0 + 1 < dim) ? b0 + 1 : b0;

                red   -= (float)r0;
                blue  -= (float)b0;
                green -= (float)g0;

                size_t base = ((size_t)r0 + (size_t)g0 * dim + (size_t)b0 * dim2) * 3;
                size_t dr = ((size_t)r1 - (size_t)r0) * 3;
                size_t dg = ((size_t)g1 - (size_t)g0) * stride_g;
                size_t db = ((size_t)b1 - (size_t)b0) * stride_b;

                const float *v0, *v1, *v2, *v3;
                double w0;
                float w1, w2, w3;

                if( green >= blue && blue >= red ) //T1
                {
                    v0 = cube + base;
                    v1 = cube + base + dg;
                    v2 = cube + base + dg + db;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - green;
                    w1 = green - blue;
                    w2 = blue - red;
                    w3 = red;
                }
                else if( blue > red && red > green ) //T2
                {
                    v0 = cube + base;
                    v1 = cube + base + db;
                    v2 = cube + base + dr + db;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - blue;
                    w1 = blue - red;
                    w2 = red - green;
                    w3 = green;
                }
                else if( blue > green && green >= red ) //T3
                {
                    v0 = cube + base;
                    v1 = cube + base + db;
                    v2 = cube + base + dg + db;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - blue;
                    w1 = blue - green;
                    w2 = green - red;
                    w3 = red;
                }
                else if( red >= green && green > blue ) //T4
                {
                    v0 = cube + base;
                    v1 = cube + base + dr;
                    v2 = cube + base + dr + dg;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - red;
                    w1 = red - green;
                    w2 = green - blue;
                    w3 = blue;
                }
                else if( green > red && red >= blue ) //T5
                {
                    v0 = cube + base;
                    v1 = cube + base + dg;
                    v2 = cube + base + dr + dg;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - green;
                    w1 = green - red;
                    w2 = red - blue;
                    w3 = blue;
                }
                else //T6
                {
                    v0 = cube + base;
                    v1 = cube + base + dr;
                    v2 = cube + base + dr + db;
                    v3 = cube + base + dr + dg + db;
                    w0 = 1.0 - red;
                    w1 = red - blue;
                    w2 = blue - green;
                    w3 = green;
                }

                for( uint8_t i = 0; i < 3; i++ )
                {
                    float out = (float)((w0 * v0[i]) + (w1 * v1[i]) + (w2 * v2[i]) + (w3 * v3[i]));
                    pix[i] = lut_mix_value(pix[i], out, factor1, factor2);
                }
            }
#endif
        }
    }
#ifdef __APPLE__
    });
#endif
}
