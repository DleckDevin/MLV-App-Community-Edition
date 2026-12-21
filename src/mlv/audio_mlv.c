#ifndef _WIN32
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <pthread.h>
#include <inttypes.h>
#include <limits.h>
#ifndef _WIN32
#include <sys/types.h>
#endif

#include "audio_mlv.h"
#include "video_mlv.h"
#include "atomic_output.h"

#include "mcraw/mcraw.h"

/* Usefull macros */
#include "macros.h"

#define MIN(a,b) (((a)<(b))?(a):(b))

static const char * iXML =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<BWFXML>"
    "<IXML_VERSION>1.5</IXML_VERSION>"
    "<PROJECT>%s</PROJECT>"
    "<NOTE>%s</NOTE>"
    "<CIRCLED>FALSE</CIRCLED>"
    "<BLACKMAGIC-KEYWORDS>%s</BLACKMAGIC-KEYWORDS>"
    "<TAPE>%d</TAPE>"
    "<SCENE>%d</SCENE>"
    "<BLACKMAGIC-SHOT>%d</BLACKMAGIC-SHOT>"
    "<TAKE>%d</TAKE>"
    "<BLACKMAGIC-ANGLE>ms</BLACKMAGIC-ANGLE>"
    "<SPEED>"
    "<MASTER_SPEED>%d/%d</MASTER_SPEED>"
    "<CURRENT_SPEED>%d/%d</CURRENT_SPEED>"
    "<TIMECODE_RATE>%d/%d</TIMECODE_RATE>"
    "<TIMECODE_FLAG>NDF</TIMECODE_FLAG>"
    "</SPEED>"
    "</BWFXML>";

#pragma pack(push,1)

typedef struct {
    char description[256];
    char originator[32];
    char originator_reference[32];
    char origination_date[10];      //yyyy:mm:dd
    char origination_time[8];       //hh:mm:ss
    uint64_t time_reference;
    uint16_t version;
    uint8_t umid[64];
    int16_t loudness_value;
    int16_t loudness_range;
    int16_t max_true_peak_level;
    int16_t max_momentary_loudness;
    int16_t max_short_term_loudness;
    uint8_t reserved[180];
    char coding_history[4];
} wave_bext_t;

typedef struct {
    //file header
    char RIFF[4];               // "RIFF"
    uint32_t file_size;
    char WAVE[4];               // "WAVE"
    //bext subchunk
    char bext_id[4];
    uint32_t bext_size;
    wave_bext_t bext;
    //iXML subchunk
    char iXML_id[4];
    uint32_t iXML_size;
    char iXML[1024];
    //subchunk1
    char fmt[4];                // "fmt"
    uint32_t subchunk1_size;    // 16
    uint16_t audio_format;      // 1 (PCM)
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    //subchunk2
    char data[4];               // "data"
    uint32_t subchunk2_size;
    //audio data start
} wave_header_t;

#pragma pack(pop)

static int file_set_pos(FILE *stream, uint64_t offset, int whence)
{
#if defined(__WIN32) || defined(_WIN32)
    if (offset > INT64_MAX) return -1;
    return fseeko64(stream, (int64_t)offset, whence);
#else
    if (offset > INT64_MAX) return -1;
    return fseeko(stream, (off_t)offset, whence);
#endif
}

/* When allocating memory for audio use this */
static int initMlvAudioSize(mlvObject_t *video, uint64_t *size)
{
    if (!video || !size || !video->audio_index) return -1;
    *size = 0;
    for (uint32_t i = 0; i < video->audios; ++i)
    {
        if (video->audio_index[i].frame_size > UINT64_MAX - *size) return -1;
        *size += video->audio_index[i].frame_size;
    }
    return 0;
}

static uint32_t pcmFrameBytes(mlvObject_t *video)
{
    if (!video) return 0;
    uint32_t bits = getMlvAudioBitsPerSample(video);
    uint64_t bytes = (uint64_t)getMlvAudioChannels(video) * (bits / 8);
    if (!bytes || bits % 8 || bytes > UINT16_MAX || video->WAVI.format != 1 ||
        !getMlvSampleRate(video) || getMlvSampleRate(video) > UINT32_MAX / bytes ||
        !video->MLVI.sourceFpsNom || !video->MLVI.sourceFpsDenom) return 0;
    return (uint32_t)bytes;
}

static uint64_t sampleAtFrame(mlvObject_t *video, uint64_t frame)
{
    uint64_t numerator = (uint64_t)getMlvSampleRate(video) * video->MLVI.sourceFpsDenom;
    uint32_t denominator = video->MLVI.sourceFpsNom;
    return frame * (numerator / denominator) + frame * (numerator % denominator) / denominator;
}

int getMlvAudioCut(mlvObject_t *video, uint32_t cut_in, uint32_t cut_out, uint64_t *offset, uint64_t *size)
{
    if (!video || !offset || !size || !doesMlvHaveAudio(video) || !video->audio_data || !video->video_index ||
        !cut_in || cut_in > cut_out || cut_out > getMlvFrames(video)) return -1;
    uint32_t bytes = pcmFrameBytes(video);
    if (!bytes) return -1;

    uint64_t available = MIN(video->audio_size, video->audio_buffer_size) / bytes;
    uint64_t start = sampleAtFrame(video, cut_in - 1);
    uint64_t end = sampleAtFrame(video, cut_out);
    if (start >= available || end < start) return -1;
    uint64_t count = MIN(end - start, available - start);
    if (!count) return -1;
    *offset = start * bytes;
    *size = count * bytes;
    return 0;
}

/* Generate the header for the audio wave file */
static wave_header_t generateMlvAudioToWaveHeader(mlvObject_t * video, uint64_t wave_data_size, uint32_t frame_offset)
{
    uint64_t file_size = wave_data_size + (wave_data_size & 1) + sizeof(wave_header_t);
    /* time reference is the audio sample count from recording start */
    uint64_t time_reference = sampleAtFrame(video, frame_offset);

    wave_header_t wave_header = {
        .RIFF                = {'R','I','F','F'},
        .file_size           = file_size - 8,
        .WAVE                = {'W','A','V','E'},
        .bext_id             = {'b','e','x','t'},
        .bext_size           = sizeof( wave_bext_t ),
        .bext.time_reference = time_reference,
        .bext.version        = 0x1,
        .bext.coding_history = {'P','C','M',' '},
        .iXML_id             = {'i','X','M','L'},
        .iXML_size           = 1024,
        .fmt                 = {'f','m','t',' '},
        .subchunk1_size      = 16,
        .audio_format        = 1,
        .num_channels        = getMlvAudioChannels(video),
        .sample_rate         = getMlvSampleRate(video),
        .byte_rate           = getMlvSampleRate(video) * pcmFrameBytes(video),
        .block_align         = pcmFrameBytes(video),
        .bits_per_sample     = getMlvAudioBitsPerSample(video),
        .data                = {'d','a','t','a'},
        .subchunk2_size      = wave_data_size
    };

    char temp[64] = { 0 };
    snprintf(temp, sizeof(temp), "Exported MLV Audio");
    memcpy(wave_header.bext.description, temp, 32);
    snprintf(temp, sizeof(temp), "%s", getMlvCamera(video));
    memcpy(wave_header.bext.originator, temp, 32);
    snprintf(temp, sizeof(temp), "JPCAN%04d%.8s%02d%02d%02d%09d", getMlvCameraModel(video), getMlvCameraSerial(video), getMlvTmHour(video), getMlvTmMin(video), getMlvTmSec(video), rand());
    memcpy(wave_header.bext.originator_reference, temp, 32);
    snprintf(temp, sizeof(temp), "%04d:%02d:%02d", getMlvTmYear(video), getMlvTmMonth(video), getMlvTmDay(video));
    memcpy(wave_header.bext.origination_date, temp, 10);
    snprintf(temp, sizeof(temp), "%02d:%02d:%02d", getMlvTmHour(video), getMlvTmMin(video), getMlvTmSec(video));
    memcpy(wave_header.bext.origination_time, temp, 8);

    char * project = "MLV App";
    char * notes = "";
    char * keywords = "";
    int tape = 1, scene = 1, shot = 1, take = 1;
    int fps_denom = video->MLVI.sourceFpsDenom;
    int fps_nom = video->MLVI.sourceFpsNom;
    snprintf(wave_header.iXML, wave_header.iXML_size, iXML, project, notes, keywords, tape, scene, shot, take, fps_nom, fps_denom, fps_nom, fps_denom, fps_nom, fps_denom);

    return wave_header;
}

static int writeWave(mlvObject_t *video, FILE *stream, const char *path, uint32_t cut_in, uint32_t cut_out)
{
    uint64_t offset, size;
    if ((!path && !stream) || (path && !*path) || getMlvAudioCut(video, cut_in, cut_out, &offset, &size) ||
        size > UINT32_MAX - sizeof(wave_header_t) + 8 - (size & 1)) return -1;
    wave_header_t header = generateMlvAudioToWaveHeader(video, size, cut_in - 1);
    const uint8_t padding = 0;
    output_part_t parts[] = { { &header, sizeof(header) }, { video->audio_data + offset, size }, { &padding, size & 1 } };
    if (path) return write_atomic_output(path, parts, 3) ? -1 : 0;
    if (!stream) return -1;
    for (size_t index = 0; index < 3; ++index)
        if (fwrite(parts[index].data, 1, parts[index].size, stream) != parts[index].size) return -1;
    return ferror(stream) ? -1 : 0;
}

int writeMlvAudioToWaveCutStream(mlvObject_t *video, FILE *stream, uint32_t cut_in, uint32_t cut_out)
{
    return writeWave(video, stream, NULL, cut_in, cut_out);
}

int writeMlvAudioToWaveCut(mlvObject_t *video, char *path, uint32_t cut_in, uint32_t cut_out)
{
    return writeWave(video, NULL, path, cut_in, cut_out);
}

int writeMlvAudioToWave(mlvObject_t *video, char *path)
{
    return video ? writeMlvAudioToWaveCut(video, path, 1, getMlvFrames(video)) : -1;
}

static int readAudioPacket(mlvObject_t *video, uint32_t index, uint8_t **buffer, uint64_t *capacity, uint64_t *used)
{
    frame_index_t *packet = video->audio_index + index;
    if (!video->file || packet->chunk_num >= video->filenum || !video->file[packet->chunk_num]) return -1;
    FILE *stream = video->file[packet->chunk_num];
    uint32_t size = packet->frame_size;
    if (isMcrawLoaded(video))
    {
        mr_item_t item;
        if (file_set_pos(stream, packet->block_offset, SEEK_SET) || fread(&item, sizeof(item), 1, stream) != 1 ||
            item.type != AUDIO_DATA || (video->mcraw_data_end && (packet->frame_offset > video->mcraw_data_end ||
            item.size > video->mcraw_data_end - packet->frame_offset))) return -1;
        size = item.size;
    }
    else if (file_set_pos(stream, packet->frame_offset, SEEK_SET)) return -1;

    if (!size || size > SIZE_MAX - *used) return -1;
    if (*used + size > *capacity)
    {
        uint64_t next = *used + size;
        if (*capacity <= SIZE_MAX / 2 && next < *capacity * 2) next = *capacity * 2;
        uint8_t *grown = realloc(*buffer, next);
        if (!grown) return -1;
        *buffer = grown;
        *capacity = next;
    }
    if (fread(*buffer + *used, 1, size, stream) != size) return -1;
    *used += size;
    if (!index && (isMcrawLoaded(video)))
    {
        mr_audio_metadata_t metadata;
        if (fread(&metadata, sizeof(metadata), 1, stream) == 1 && metadata.item.type == AUDIO_DATA_METADATA &&
            metadata.item.size == sizeof(metadata.timestampNs) && metadata.timestampNs >= 0)
            packet->frame_time = metadata.timestampNs / 1000;
        else if (!packet->frame_time) packet->frame_time = video->video_index[0].frame_time;
    }
    return 0;
}

void readMlvAudioData(mlvObject_t *video)
{
    if (!video || !doesMlvHaveAudio(video) || !video->audio_index || !video->video_index ||
        !video->main_file_mutex || !video->frames) return;
    uint32_t bytes = pcmFrameBytes(video);
    uint64_t capacity;
    if (!bytes || initMlvAudioSize(video, &capacity) || capacity > SIZE_MAX) return;
    uint8_t *buffer = capacity ? malloc(capacity) : NULL;
    if (capacity && !buffer) return;
    uint64_t used = 0;
    for (uint32_t index = 0; index < video->audios; ++index)
    {
        pthread_mutex_t *mutex = video->main_file_mutex + video->audio_index[index].chunk_num;
        pthread_mutex_lock(mutex);
        int failed = readAudioPacket(video, index, &buffer, &capacity, &used);
        pthread_mutex_unlock(mutex);
        if (failed)
        {
            free(buffer);
            return;
        }
    }

    uint64_t picture = video->video_index[0].frame_time;
    uint64_t sound = video->audio_index[0].frame_time;
    uint64_t delta = picture > sound ? picture - sound : sound - picture;
    uint64_t rate = getMlvSampleRate(video);
    uint64_t duration = sampleAtFrame(video, video->frames);
    if (delta > UINT64_MAX / rate || duration > SIZE_MAX / bytes)
    {
        free(buffer);
        return;
    }
    uint64_t shift = delta * rate / 1000000;
    uint64_t skip = picture > sound ? shift : 0;
    uint64_t silence = sound > picture ? shift : 0;
    if (skip >= used / bytes || silence >= duration)
    {
        free(buffer);
        return;
    }
    uint64_t samples = MIN(used / bytes - skip, duration - silence);
    if (silence > UINT64_MAX - samples || samples + silence > SIZE_MAX / bytes)
    {
        free(buffer);
        return;
    }
    uint64_t size = (samples + silence) * bytes;
    if (size > capacity)
    {
        uint8_t *grown = realloc(buffer, size);
        if (!grown)
        {
            free(buffer);
            return;
        }
        buffer = grown;
        capacity = size;
    }
    if (shift) memmove(buffer + silence * bytes, buffer + skip * bytes, samples * bytes);
    if (silence) memset(buffer, 0, silence * bytes);
    video->audio_data = buffer;
    video->audio_buffer_size = capacity;
    video->audio_size = size;
}
