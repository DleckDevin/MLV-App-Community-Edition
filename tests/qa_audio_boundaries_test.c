#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/mlv/audio_mlv.h"

static void make_video(mlvObject_t *video, uint8_t *audio, size_t audio_size, frame_index_t *frames)
{
    memset(video, 0, sizeof(*video));
    video->MLVI.audioClass = 1;
    video->MLVI.sourceFpsNom = 24;
    video->MLVI.sourceFpsDenom = 1;
    video->WAVI.format = 1;
    video->WAVI.channels = 2;
    video->WAVI.bitsPerSample = 16;
    video->WAVI.samplingRate = 48000;
    video->frames = 4;
    video->frame_rate = 24.0;
    video->audios = 1;
    video->audio_data = audio;
    video->audio_size = audio_size;
    video->audio_buffer_size = audio_size;
    video->video_index = frames;
    video->IDNT.cameraName[0] = 'Q';
    video->IDNT.cameraName[1] = '\0';
    video->IDNT.cameraSerial[0] = '1';
    video->IDNT.cameraSerial[1] = '\0';
    video->RTCI.tm_year = 126;
    video->RTCI.tm_mon = 11;
    video->RTCI.tm_mday = 21;
    video->RTCI.tm_hour = 12;
    video->RTCI.tm_min = 34;
    video->RTCI.tm_sec = 56;
}

static uint32_t read_u32(const unsigned char *data)
{
    uint32_t value;
    memcpy(&value, data, sizeof(value));
    return value;
}

int main(void)
{
    const size_t audio_size = 32000;
    uint8_t *audio = malloc(audio_size);
    assert(audio);
    for (size_t index = 0; index < audio_size; ++index) audio[index] = (uint8_t)(index * 37u);

    frame_index_t frames[] = { { .frame_number = 0, .frame_time = 0 } };
    mlvObject_t video;
    make_video(&video, audio, audio_size, frames);

    uint64_t offset = 0;
    uint64_t size = 0;
    assert(getMlvAudioCut(&video, 0, 1, &offset, &size) != 0);
    assert(getMlvAudioCut(&video, 3, 2, &offset, &size) != 0);
    assert(getMlvAudioCut(&video, 1, 5, &offset, &size) != 0);
    assert(getMlvAudioCut(&video, 1, 1, &offset, &size) == 0);
    assert(offset == 0);
    assert(size == 8000);
    assert(getMlvAudioCut(&video, 2, 3, &offset, &size) == 0);
    assert(offset == 8000);
    assert(size == 16000);
    assert(getMlvAudioCut(&video, 4, 4, &offset, &size) == 0);
    assert(offset == 24000);
    assert(size == 8000);

    FILE *stream = tmpfile();
    assert(stream);
    assert(writeMlvAudioToWaveCutStream(&video, stream, 2, 3) == 0);
    assert(!fflush(stream));
    assert(!fseek(stream, 0, SEEK_END));
    long file_size = ftell(stream);
    assert(file_size == 1690 + 16000);
    assert(!fseek(stream, 0, SEEK_SET));

    unsigned char header[1690];
    assert(fread(header, 1, sizeof(header), stream) == sizeof(header));
    assert(!memcmp(header, "RIFF", 4));
    assert(!memcmp(header + 8, "WAVE", 4));
    assert(read_u32(header + 4) == (uint32_t)file_size - 8);
    assert(!memcmp(header + 1682, "data", 4));
    assert(read_u32(header + 1686) == 16000);
    unsigned char exported[32];
    assert(fread(exported, 1, sizeof(exported), stream) == sizeof(exported));
    assert(!memcmp(exported, audio + 8000, sizeof(exported)));
    assert(!fclose(stream));

    char path[] = "/tmp/mlvapp-audio-XXXXXX";
    int descriptor = mkstemp(path);
    assert(descriptor >= 0);
    assert(!close(descriptor));
    assert(writeMlvAudioToWaveCut(&video, path, 1, 1) == 0);
    stream = fopen(path, "rb");
    assert(stream);
    assert(!fseek(stream, 0, SEEK_END));
    assert(ftell(stream) == 1690 + 8000);
    assert(!fclose(stream));
    assert(!unlink(path));

    free(audio);
    return 0;
}
