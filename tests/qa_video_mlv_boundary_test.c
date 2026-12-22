#define _FILE_OFFSET_BITS 64

#include <assert.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mlv/video_mlv.h"

static void write_bytes(FILE *stream, const void *data, size_t size)
{
    assert(fwrite(data, 1, size, stream) == size);
}

static char *make_fixture(int bad_vidf_size, int truncate_vidf, int bad_timebase)
{
    char path[] = "/tmp/mlv-boundary-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *stream = fdopen(fd, "wb");
    assert(stream);

    mlv_file_hdr_t file = { 0 };
    memcpy(file.fileMagic, "MLVI", 4);
    file.blockSize = sizeof(file);
    file.versionString[0] = 'v';
    file.fileGuid = 1;
    file.fileCount = 1;
    file.sourceFpsNom = bad_timebase ? 0 : 24;
    file.sourceFpsDenom = 1;
    write_bytes(stream, &file, sizeof(file));

    mlv_rawi_hdr_t raw = { 0 };
    memcpy(raw.blockType, "RAWI", 4);
    raw.blockSize = sizeof(raw);
    raw.xRes = 3;
    raw.yRes = 3;
    raw.raw_info.width = 3;
    raw.raw_info.height = 3;
    raw.raw_info.bits_per_pixel = 14;
    raw.raw_info.black_level = 0;
    raw.raw_info.white_level = 16383;
    raw.raw_info.cfa_pattern = 0x02010100;
    write_bytes(stream, &raw, sizeof(raw));

    uint8_t frame[16] = { 0 };
    mlv_vidf_hdr_t video = { 0 };
    memcpy(video.blockType, "VIDF", 4);
    video.blockSize = sizeof(video) + sizeof(frame);
    video.frameNumber = 0;
    if (bad_vidf_size) video.blockSize = sizeof(video) - 1;
    write_bytes(stream, &video, sizeof(video));
    if (!truncate_vidf) write_bytes(stream, frame, sizeof(frame));

    assert(!fclose(stream));
    char *result = strdup(path);
    assert(result);
    return result;
}

static int open_fixture(const char *path, char *error_message)
{
    mlvObject_t *video = initMlvObject();
    assert(video);
    int result = openMlvClip(video, (char *)path, MLV_OPEN_FULL, error_message);
    if (result == MLV_ERR_NONE)
    {
        uint16_t pixels[9] = { 0 };
        assert(getMlvRawFrameUint16(video, 0, pixels) == 0);
    }
    freeMlvObject(video);
    return result;
}

static void expect_rejected(int bad_vidf_size, int truncate_vidf, int bad_timebase)
{
    char error_message[256] = { 0 };
    char *path = make_fixture(bad_vidf_size, truncate_vidf, bad_timebase);
    assert(open_fixture(path, error_message) != MLV_ERR_NONE);
    assert(error_message[0]);
    assert(!unlink(path));
    free(path);
}

int main(void)
{
    char error_message[256] = { 0 };
    char *valid_path = make_fixture(0, 0, 0);
    assert(open_fixture(valid_path, error_message) == MLV_ERR_NONE);
    assert(!unlink(valid_path));
    free(valid_path);

    expect_rejected(1, 0, 0);
    expect_rejected(0, 1, 0);
    expect_rejected(0, 0, 1);
    return 0;
}
