#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mcraw.h"

static int write_item(FILE *file, enum mr_item_type type, uint32_t size)
{
    mr_item_t item = { type, size };
    return fwrite(&item, sizeof(item), 1, file) == 1;
}

static int write_fixture(const char *path, int bad_video_offset, int truncate_frame,
                         int bad_metadata_size, int include_audio, int numeric_overflow)
{
    static const uint8_t frame_data[] = { 1, 2, 3, 4 };
    const char *file_metadata = numeric_overflow
        ? "{\"whiteLevel\":999999999999999999999,\"blackLevel\":64,\"sensorArrangement\":\"RGGB\"}"
        : "{\"whiteLevel\":4095,\"blackLevel\":64,\"sensorArrangement\":\"RGGB\",\"deviceModel\":\"Probe\"}";
    const char *frame_metadata = "{\"width\":4,\"height\":4,\"originalWidth\":4,\"originalHeight\":4,\"pixelFormat\":\"raw16\",\"asShotNeutral\":[1,1,1]}";
    const uint8_t audio_data[] = { 8, 7, 6, 5 };
    mr_hdr_t file_header = {{ 'M', 'O', 'T', 'I', 'O', 'N', ' ' }, MCRAW_CONTAINER_VERSION };
    FILE *file = fopen(path, "wb");
    int64_t video_offset;
    int64_t audio_offset = 0;
    int64_t index_data_offset;
    mr_buffer_offset_t video_index;
    mr_item_t index_item = { BUFFER_INDEX, 0 };
    mr_buffer_index_t index;

    if (!file) return 0;
    if (fwrite(&file_header, sizeof(file_header), 1, file) != 1 ||
        !write_item(file, METADATA, (uint32_t)strlen(file_metadata)) ||
        fwrite(file_metadata, strlen(file_metadata), 1, file) != 1) goto fail;

    video_offset = ftell(file);
    if (!write_item(file, BUFFER, sizeof(frame_data)) ||
        fwrite(frame_data, truncate_frame ? sizeof(frame_data) - 2 : sizeof(frame_data), 1, file) != 1 ||
        !write_item(file, METADATA, bad_metadata_size ? 1000000U : (uint32_t)strlen(frame_metadata)) ||
        (!bad_metadata_size && fwrite(frame_metadata, strlen(frame_metadata), 1, file) != 1)) goto fail;

    if (include_audio) {
        audio_offset = ftell(file);
        if (!write_item(file, AUDIO_DATA, sizeof(audio_data)) ||
            fwrite(audio_data, sizeof(audio_data), 1, file) != 1 ||
            !write_item(file, AUDIO_INDEX, 0)) goto fail;

        mr_audio_index_t audio_index = { 1, 0 };
        mr_buffer_offset_t audio_entry = { audio_offset, 2000000 };
        if (fwrite(&audio_index, sizeof(audio_index), 1, file) != 1 ||
            fwrite(&audio_entry, sizeof(audio_entry), 1, file) != 1) goto fail;
    }

    index_data_offset = ftell(file);
    video_index.offset = bad_video_offset ? INT64_MAX : video_offset;
    video_index.timestamp = 1000000;
    index = (mr_buffer_index_t){ (int32_t)(int32_t)MCRAW_INDEX_MAGIC_NUMBER, 1, index_data_offset };
    if (fwrite(&video_index, sizeof(video_index), 1, file) != 1 ||
        fwrite(&index_item, sizeof(index_item), 1, file) != 1 ||
        fwrite(&index, sizeof(index), 1, file) != 1) goto fail;

    fclose(file);
    return 1;

fail:
    fclose(file);
    return 0;
}

static int check(int condition, const char *message)
{
    if (!condition) fprintf(stderr, "FAIL: %s\n", message);
    return condition;
}

int main(void)
{
    char path[256];
    mr_ctx_t *decoder;
    int result;
    int passed = 1;

    snprintf(path, sizeof(path), "/tmp/mcraw-parser-%ld.mcraw", (long)getpid());
    decoder = mr_decoder_new(0);
    passed &= check(decoder != NULL, "decoder allocation");
    if (!decoder) return 1;

    passed &= check(write_fixture(path, 0, 0, 0, 1, 0), "write valid fixture");
    result = mr_decoder_open(decoder, path);
    result = result ? result : mr_decoder_parse(decoder);
    passed &= check(result == 0, "valid fixture parses");
    passed &= check(mr_get_frame_count(decoder) == 1, "video frame count");
    passed &= check(mr_get_audio_packet_count(decoder) == 1, "audio index discovery");
    passed &= check(mr_get_cfa_pattern(decoder) == 0x02010100, "uppercase CFA metadata");
    passed &= check(mr_get_compression_type(decoder) == MOTIONCAM_COMPRESSION_TYPE, "compression default");
    mr_decoder_close(decoder);

    passed &= check(write_fixture(path, 0, 0, 0, 0, 1), "write overflow metadata fixture");
    result = mr_decoder_open(decoder, path);
    result = result ? result : mr_decoder_parse(decoder);
    passed &= check(result == 0, "overflow metadata remains compatible");
    passed &= check(mr_get_frame_count(decoder) == 1, "overflow metadata frame count");
    mr_decoder_close(decoder);

    passed &= check(write_fixture(path, 1, 0, 0, 0, 0), "write bad offset fixture");
    result = mr_decoder_open(decoder, path);
    result = result ? result : mr_decoder_parse(decoder);
    passed &= check(result != 0, "bad video offset rejected");
    passed &= check(mr_get_frame_count(decoder) == 0, "failed parse clears frame index");
    mr_decoder_close(decoder);

    passed &= check(write_fixture(path, 0, 1, 0, 0, 0), "write truncated fixture");
    result = mr_decoder_open(decoder, path);
    result = result ? result : mr_decoder_parse(decoder);
    passed &= check(result != 0, "truncated frame rejected");
    mr_decoder_close(decoder);

    passed &= check(write_fixture(path, 0, 0, 1, 0, 0), "write bad metadata fixture");
    result = mr_decoder_open(decoder, path);
    result = result ? result : mr_decoder_parse(decoder);
    passed &= check(result != 0, "truncated metadata rejected");
    mr_decoder_close(decoder);

    mr_decoder_free(decoder);
    unlink(path);
    return passed ? 0 : 1;
}
