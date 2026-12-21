#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../src/mlv/mcraw/mcraw.h"

static void write_bytes(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fwrite(data, 1, size, file) == size);
    assert(!fclose(file));
}

static void parse_malformed(const char *path, const void *data, size_t size)
{
    write_bytes(path, data, size);
    mr_ctx_t *decoder = mr_decoder_new(0);
    assert(decoder);
    assert(mr_decoder_open(decoder, path) == 0);
    assert(mr_decoder_parse(decoder) != 0);
    mr_decoder_close(decoder);
    mr_decoder_free(decoder);
}

int main(void)
{
    char path[] = "/tmp/mlvapp-mcraw-XXXXXX";
    int descriptor = mkstemp(path);
    assert(descriptor >= 0);
    assert(!close(descriptor));

    unsigned char random_data[128];
    for (size_t index = 0; index < sizeof(random_data); ++index)
        random_data[index] = (unsigned char)(index * 73u + 19u);
    parse_malformed(path, random_data, sizeof(random_data));

    mr_hdr_t header = { .ident = MCRAW_CONTAINER_ID, .version = MCRAW_CONTAINER_VERSION };
    parse_malformed(path, &header, sizeof(header));

    struct {
        mr_hdr_t header;
        mr_item_t item;
        char json[6];
    } invalid_json = {
        .header = { .ident = MCRAW_CONTAINER_ID, .version = MCRAW_CONTAINER_VERSION },
        .item = { .type = METADATA, .size = 6 },
        .json = "false\n"
    };
    parse_malformed(path, &invalid_json, sizeof(invalid_json));

    struct {
        mr_hdr_t header;
        mr_item_t item;
    } truncated_metadata = {
        .header = { .ident = MCRAW_CONTAINER_ID, .version = MCRAW_CONTAINER_VERSION },
        .item = { .type = METADATA, .size = UINT32_MAX }
    };
    parse_malformed(path, &truncated_metadata, sizeof(truncated_metadata));

    FILE *file = fopen(path, "wb+");
    assert(file);
    mr_item_t item = { .type = AUDIO_DATA, .size = 128 };
    assert(fwrite(&item, 1, sizeof(item), file) == sizeof(item));
    assert(!fflush(file));
    mr_packet_t packet = { 0 };
    assert(mr_read_audio_packet(file, 0, &packet) == kMrErrorRead);
    mr_packet_free(&packet);
    assert(!fclose(file));

    for (unsigned mutation = 0; mutation < sizeof(header); ++mutation)
    {
        mr_hdr_t mutated = header;
        ((unsigned char *)&mutated)[mutation] ^= 0xff;
        parse_malformed(path, &mutated, sizeof(mutated));
    }

    assert(!unlink(path));
    return 0;
}
