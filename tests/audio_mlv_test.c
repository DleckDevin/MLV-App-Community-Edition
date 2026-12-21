#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mlv_include.h"

static void setup_video(mlvObject_t *video, uint16_t channels, uint64_t samples)
{
    memset(video, 0, sizeof(*video));
    video->MLVI.audioClass = 1;
    video->MLVI.sourceFpsNom = 24;
    video->MLVI.sourceFpsDenom = 1;
    video->WAVI.format = 1;
    video->WAVI.channels = channels;
    video->WAVI.bitsPerSample = 16;
    video->WAVI.samplingRate = 48000;
    video->frame_rate = 120.0;
    video->frames = 3;
    video->audios = 1;
    video->video_index = calloc(video->frames, sizeof(*video->video_index));
    video->audio_index = calloc(1, sizeof(*video->audio_index));
    video->audio_data = calloc(samples, channels * sizeof(int16_t));
    video->IDNT.cameraName[0] = 'T';
    video->IDNT.cameraSerial[0] = '1';
    video->IDNT.cameraModel = 1;
    video->RTCI.tm_year = 124;
    video->RTCI.tm_mon = 0;
    video->RTCI.tm_mday = 1;
    assert(video->video_index && video->audio_index && video->audio_data);
    video->audio_size = video->audio_buffer_size = samples * channels * sizeof(int16_t);

    int16_t *samples_data = (int16_t *)video->audio_data;
    for (uint64_t sample = 0; sample < samples * channels; ++sample)
        samples_data[sample] = (int16_t)(sample % 30000);
}

static void tear_down(mlvObject_t *video)
{
    free(video->video_index);
    free(video->audio_index);
    free(video->audio_data);
}

static void test_exact_frame_boundaries(void)
{
    mlvObject_t video;
    uint64_t offset = 0;
    uint64_t size = 0;
    setup_video(&video, 2, 6000);

    assert(getMlvAudioCut(&video, 1, 1, &offset, &size) == 0);
    assert(offset == 0 && size == 8000);
    assert(getMlvAudioCut(&video, 2, 3, &offset, &size) == 0);
    assert(offset == 8000 && size == 16000);
    assert(getMlvAudioCut(&video, 0, 1, &offset, &size) != 0);
    assert(getMlvAudioCut(&video, 3, 4, &offset, &size) != 0);

    FILE *stream = tmpfile();
    assert(stream);
    assert(writeMlvAudioToWaveCutStream(&video, stream, 2, 3) == 0);
    assert(fseek(stream, -16000, SEEK_END) == 0);
    int16_t first_sample[2] = { 0, 0 };
    assert(fread(first_sample, sizeof(first_sample), 1, stream) == 1);
    assert(first_sample[0] == 4000 && first_sample[1] == 4001);
    fclose(stream);
    tear_down(&video);
}

static void test_short_tail_and_pcm_format(void)
{
    mlvObject_t video;
    uint64_t offset = 0;
    uint64_t size = 0;
    setup_video(&video, 1, 4500);

    assert(getMlvAudioCut(&video, 3, 3, &offset, &size) == 0);
    assert(offset == 8000 && size == 1000);
    video.WAVI.format = 0;
    assert(getMlvAudioCut(&video, 1, 1, &offset, &size) != 0);
    tear_down(&video);
}

int main(void)
{
    test_exact_frame_boundaries();
    test_short_tail_and_pcm_format();
    return 0;
}
