#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mlv/liblj92/lj92.h"

static int fail(const char *name, int line) {
    fprintf(stderr, "FAIL %s:%d\n", name, line);
    return 1;
}

#define CHECK(condition) do { if (!(condition)) return fail(#condition, __LINE__); } while (0)

static int find_marker(const uint8_t *data, int length, uint8_t marker) {
    for (int i = 0; i + 1 < length; i++) {
        if (data[i] == 0xff && data[i + 1] == marker)
            return i + 1;
    }
    return -1;
}

static int decode_result(uint8_t *data, int length) {
    lj92 decoder = NULL;
    int width = 0;
    int height = 0;
    int bitdepth = 0;
    int components = 0;
    int result = lj92_open(&decoder, data, length, &width, &height, &bitdepth, &components);
    if (result == LJ92_ERROR_NONE) {
        uint16_t output[64] = {0};
        result = lj92_decode(decoder, output, 64, 0, NULL, 0);
        lj92_close(decoder);
    }
    return result;
}

static int encode_image(const uint16_t *image, int width, int height, int bitdepth,
                        uint8_t **encoded, int *encoded_length) {
    return lj92_encode((uint16_t *)image, width, height, bitdepth, width, 0,
                       NULL, 0, encoded, encoded_length);
}

int main(void) {
    const uint16_t image8[16] = {
        0, 1, 17, 31,
        32, 63, 64, 95,
        96, 127, 128, 159,
        160, 191, 223, 255
    };
    uint8_t *encoded8 = NULL;
    int encoded8_length = 0;
    CHECK(encode_image(image8, 4, 4, 8, &encoded8, &encoded8_length) == LJ92_ERROR_NONE);
    CHECK(encoded8 != NULL && encoded8_length > 0);

    uint8_t *unchanged = malloc((size_t)encoded8_length);
    CHECK(unchanged != NULL);
    memcpy(unchanged, encoded8, (size_t)encoded8_length);
    lj92 decoder = NULL;
    int width = 0;
    int height = 0;
    int bitdepth = 0;
    int components = 0;
    CHECK(lj92_open(&decoder, unchanged, encoded8_length, &width, &height, &bitdepth, &components) == LJ92_ERROR_NONE);
    CHECK(width == 4 && height == 4 && bitdepth == 8 && components == 1);
    CHECK(memcmp(unchanged, encoded8, (size_t)encoded8_length) == 0);
    uint16_t decoded8[16] = {0};
    CHECK(lj92_decode(decoder, decoded8, 16, 0, NULL, 0) == LJ92_ERROR_NONE);
    CHECK(memcmp(decoded8, image8, sizeof(image8)) == 0);
    lj92_close(decoder);
    free(unchanged);

    const uint16_t image16[9] = {0, 1, 255, 256, 1023, 4095, 32768, 65534, 65535};
    uint8_t *encoded16 = NULL;
    int encoded16_length = 0;
    CHECK(encode_image(image16, 3, 3, 16, &encoded16, &encoded16_length) == LJ92_ERROR_NONE);
    CHECK(encoded16 != NULL && encoded16_length > 0);
    decoder = NULL;
    CHECK(lj92_open(&decoder, encoded16, encoded16_length, &width, &height, &bitdepth, &components) == LJ92_ERROR_NONE);
    uint16_t decoded16[9] = {0};
    CHECK(lj92_decode(decoder, decoded16, 9, 0, NULL, 0) == LJ92_ERROR_NONE);
    CHECK(memcmp(decoded16, image16, sizeof(image16)) == 0);
    lj92_close(decoder);

    for (int length = 0; length < encoded8_length; length++)
        CHECK(decode_result(encoded8, length) != LJ92_ERROR_NONE);

    int huff_marker = find_marker(encoded8, encoded8_length, 0xc4);
    int sof_marker = find_marker(encoded8, encoded8_length, 0xc3);
    int scan_marker = find_marker(encoded8, encoded8_length, 0xda);
    CHECK(huff_marker > 0 && sof_marker > 0 && scan_marker > 0);

    uint8_t *corrupt = malloc((size_t)encoded8_length);
    CHECK(corrupt != NULL);
    memcpy(corrupt, encoded8, (size_t)encoded8_length);
    corrupt[huff_marker + 1] = 0;
    corrupt[huff_marker + 2] = 0;
    CHECK(decode_result(corrupt, encoded8_length) != LJ92_ERROR_NONE);

    memcpy(corrupt, encoded8, (size_t)encoded8_length);
    corrupt[sof_marker + 4] = 0xff;
    corrupt[sof_marker + 5] = 0xff;
    corrupt[sof_marker + 6] = 0xff;
    corrupt[sof_marker + 7] = 0xff;
    CHECK(decode_result(corrupt, encoded8_length) != LJ92_ERROR_NONE);

    memcpy(corrupt, encoded8, (size_t)encoded8_length);
    corrupt[scan_marker + 1] = 0;
    corrupt[scan_marker + 2] = 0;
    CHECK(decode_result(corrupt, encoded8_length) != LJ92_ERROR_NONE);

    memcpy(corrupt, encoded8, (size_t)encoded8_length);
    int entropy_start = scan_marker + 1 + ((int)corrupt[scan_marker + 1] << 8) + corrupt[scan_marker + 2];
    CHECK(entropy_start + 1 < encoded8_length);
    corrupt[entropy_start] = 0xff;
    corrupt[entropy_start + 1] = 0xd0;
    CHECK(decode_result(corrupt, encoded8_length) != LJ92_ERROR_NONE);

    CHECK(decode_result(encoded8, encoded8_length - 2) != LJ92_ERROR_NONE);
    CHECK(lj92_open(NULL, encoded8, encoded8_length, &width, &height, &bitdepth, &components) == LJ92_ERROR_BAD_HANDLE);
    decoder = NULL;
    CHECK(lj92_open(&decoder, NULL, 0, &width, &height, &bitdepth, &components) == LJ92_ERROR_CORRUPT);
    CHECK(lj92_decode(NULL, decoded8, 16, 0, NULL, 0) == LJ92_ERROR_BAD_HANDLE);

    uint16_t too_wide[1] = {256};
    uint8_t output[128] = {0};
    int output_length = 0;
    CHECK(lj92_encode_into(too_wide, 1, 1, 8, 1, 0, NULL, 0,
                           output, (int)sizeof(output), &output_length) == LJ92_ERROR_TOO_WIDE);
    CHECK(lj92_encode_into((uint16_t *)image8, 4, 4, 8, 0, 0, NULL, 0,
                           output, (int)sizeof(output), &output_length) == LJ92_ERROR_ENCODER);
    uint16_t delinearize[1] = {0};
    CHECK(lj92_encode_into((uint16_t *)image8, 4, 4, 8, 4, 0, delinearize, 1,
                           output, (int)sizeof(output), &output_length) == LJ92_ERROR_TOO_WIDE);

    free(corrupt);
    free(encoded16);
    free(encoded8);
    puts("lj92 boundary tests passed");
    return 0;
}
