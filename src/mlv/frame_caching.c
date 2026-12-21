/* Yeas, we have another background thread */
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

#include "video_mlv.h"
#include "../debayer/debayer.h"
#include "../ca_correct/CA_correct_RT.h"
#include "../debayer/wb_conversion.h"

#include "librtprocesswrapper.h"

#define MIN(X, Y) (((X) < (Y)) ? (X) : (Y))
#define MAX(X, Y) (((X) > (Y)) ? (X) : (Y))
#define LIMIT16(X) MAX(MIN(X, 65535), 0)

#ifndef STDOUT_SILENT
#define DEBUG(CODE) CODE
#else
#define DEBUG(CODE)
#endif

void resetMlvCache(mlvObject_t * video)
{
    mark_mlv_uncached(video);
}

static void *cache_worker(void *context);

static void stop_cache_locked(mlvObject_t *video)
{
    video->stop_caching = 1;
    pthread_cond_broadcast(&video->cache_changed);
    while (video->cache_thread_count) pthread_cond_wait(&video->cache_changed, &video->g_mutexFind);
    video->cache_next = 0;
    if (video->cached_frames) memset(video->cached_frames, MLV_FRAME_NOT_CACHED, video->cache_limit_frames);
    free(video->cache_memory_block);
    free(video->rgb_raw_frames);
    video->cache_memory_block = NULL;
    video->rgb_raw_frames = NULL;
    video->cache_limit_frames = 0;
}

void disableMlvCaching(mlvObject_t *video)
{
    pthread_mutex_lock(&video->g_mutexCount);
    pthread_mutex_lock(&video->g_mutexFind);
    stop_cache_locked(video);
    pthread_mutex_unlock(&video->g_mutexFind);
    pthread_mutex_unlock(&video->g_mutexCount);
}

static void start_cache_locked(mlvObject_t *video)
{
    if (video->stop_caching || !isMlvActive(video) || !video->cache_limit_frames ||
        (uint64_t)video->cache_thread_count >= video->cache_limit_frames) return;
    pthread_attr_t attributes;
    if (pthread_attr_init(&attributes)) return;
    if (!pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED))
    {
        pthread_t thread;
        ++video->cache_thread_count;
        if (pthread_create(&thread, &attributes, cache_worker, video)) --video->cache_thread_count;
    }
    pthread_attr_destroy(&attributes);
}

void add_mlv_cache_thread(mlvObject_t *video)
{
    pthread_mutex_lock(&video->g_mutexFind);
    start_cache_locked(video);
    pthread_mutex_unlock(&video->g_mutexFind);
}

static void configure_cache(mlvObject_t *video, uint64_t bytes, int enable)
{
    pthread_mutex_lock(&video->g_mutexFind);
    int enabled = enable || !video->stop_caching;
    stop_cache_locked(video);
    video->cache_limit_bytes = bytes;
    video->cache_limit_mb = bytes >> 20;
    video->stop_caching = !enabled;
    uint64_t samples = (uint64_t)getMlvWidth(video) * getMlvHeight(video) * 3;
    uint64_t frame_size = samples * sizeof(uint16_t);
    if (enabled && isMlvActive(video) && video->cached_frames && frame_size && frame_size <= SIZE_MAX)
    {
        uint64_t frames = MIN(bytes / frame_size, getMlvFrames(video));
        if (frames && frames <= SIZE_MAX / frame_size && frames <= SIZE_MAX / sizeof(uint16_t *))
        {
            video->cache_memory_block = calloc(frames, frame_size);
            video->rgb_raw_frames = malloc(frames * sizeof(uint16_t *));
            if (video->cache_memory_block && video->rgb_raw_frames)
            {
                video->cache_limit_frames = frames;
                for (uint64_t index = 0; index < frames; ++index)
                    video->rgb_raw_frames[index] = video->cache_memory_block + samples * index;
                for (int worker = 0; worker < video->cpu_cores && (uint64_t)worker < frames; ++worker)
                    start_cache_locked(video);
            }
            else stop_cache_locked(video);
        }
    }
    pthread_mutex_unlock(&video->g_mutexFind);
}

void enableMlvCaching(mlvObject_t *video)
{
    pthread_mutex_lock(&video->g_mutexCount);
    configure_cache(video, video->cache_limit_bytes, 1);
    pthread_mutex_unlock(&video->g_mutexCount);
}

void setMlvRawCacheLimitMegaBytes(mlvObject_t *video, uint64_t megaByteLimit)
{
    if (megaByteLimit > (UINT64_MAX >> 20)) return;
    pthread_mutex_lock(&video->g_mutexCount);
    configure_cache(video, megaByteLimit << 20, 0);
    pthread_mutex_unlock(&video->g_mutexCount);
}

void setMlvRawCacheLimitFrames(mlvObject_t *video, uint64_t frameLimit)
{
    uint64_t frame_size = (uint64_t)getMlvWidth(video) * getMlvHeight(video) * 3 * sizeof(uint16_t);
    if (!isMlvActive(video) || !frame_size) return;
    frameLimit = MIN(frameLimit, getMlvFrames(video));
    if (frameLimit > UINT64_MAX / frame_size) return;
    pthread_mutex_lock(&video->g_mutexCount);
    configure_cache(video, frameLimit * frame_size, 0);
    pthread_mutex_unlock(&video->g_mutexCount);
}

void mark_mlv_uncached(mlvObject_t *video)
{
    pthread_mutex_lock(&video->g_mutexFind);
    video->current_cached_frame_active = 0;
    for (uint64_t index = 0; index < video->cache_limit_frames; ++index)
    {
        uint8_t state = video->cached_frames[index];
        video->cached_frames[index] = state == MLV_FRAME_BEING_CACHED || state == MLV_FRAME_INVALIDATED
            ? MLV_FRAME_INVALIDATED : MLV_FRAME_NOT_CACHED;
    }
    pthread_mutex_unlock(&video->g_mutexFind);
}

void clear_mlv_cache(mlvObject_t *video)
{
    pthread_mutex_lock(&video->g_mutexCount);
    configure_cache(video, video->cache_limit_bytes, 0);
    pthread_mutex_unlock(&video->g_mutexCount);
}

static int claim_cache_frame(mlvObject_t *video, uint64_t *index)
{
    pthread_mutex_lock(&video->g_mutexFind);
    uint64_t frame = video->cache_next;
    video->cache_next = 0;
    if (!video->stop_caching)
    {
        if (frame >= video->cache_limit_frames || video->cached_frames[frame] != MLV_FRAME_NOT_CACHED)
        {
            frame = 0;
            while (frame < video->cache_limit_frames && video->cached_frames[frame] != MLV_FRAME_NOT_CACHED) ++frame;
        }
        if (frame < video->cache_limit_frames)
        {
            video->cached_frames[frame] = MLV_FRAME_BEING_CACHED;
            *index = frame;
            pthread_mutex_unlock(&video->g_mutexFind);
            return 1;
        }
    }
    pthread_mutex_unlock(&video->g_mutexFind);
    return 0;
}

static void *cache_worker(void *context)
{
    mlvObject_t *video = context;
    uint32_t height = getMlvHeight(video);
    uint32_t width = getMlvWidth(video);
    uint32_t pixelsize = width * height;

    float *imagefloat1d = malloc((size_t)pixelsize * sizeof(float));
    float **imagefloat2d = malloc(height * sizeof(float *));
    float *red1d = malloc((size_t)pixelsize * sizeof(float));
    float **red2d = malloc(height * sizeof(float *));
    float *green1d = malloc((size_t)pixelsize * sizeof(float));
    float **green2d = malloc(height * sizeof(float *));
    float *blue1d = malloc((size_t)pixelsize * sizeof(float));
    float **blue2d = malloc(height * sizeof(float *));
    if (!imagefloat1d || !imagefloat2d || !red1d || !red2d || !green1d || !green2d || !blue1d || !blue2d)
        goto cleanup;
    for (uint32_t row = 0; row < height; ++row)
    {
        imagefloat2d[row] = imagefloat1d + row * width;
        red2d[row] = red1d + row * width;
        green2d[row] = green1d + row * width;
        blue2d[row] = blue1d + row * width;
    }

    amazeinfo_t amaze_params = {
        .rawData =  imagefloat2d,
        .red     =  red2d,
        .green   =  green2d,
        .blue    =  blue2d,
        .winx    =  0,
        .winy    =  0,
        .winw    =  getMlvWidth(video),
        .winh    =  getMlvHeight(video),
        .cfa     =  0
    };
    uint64_t cache_frame;
    while (claim_cache_frame(video, &cache_frame))
    {
        int raw_frame_status;
        pthread_mutex_lock( &video->cache_mutex ); //cache mutex used first time ;)
        raw_frame_status = getMlvRawFrameFloat(video, cache_frame, imagefloat1d);
        pthread_mutex_unlock( &video->cache_mutex );

        if (raw_frame_status)
        {
            pthread_mutex_lock(&video->g_mutexFind);
            if (video->cached_frames[cache_frame] == MLV_FRAME_BEING_CACHED)
                video->cached_frames[cache_frame] = MLV_FRAME_FAILED;
            pthread_cond_broadcast(&video->cache_changed);
            pthread_mutex_unlock(&video->g_mutexFind);
            continue;
        }

        /* Single thread AMaZE */
        demosaic(&amaze_params);

        /* To 16-bit */
        uint16_t * out = video->rgb_raw_frames[cache_frame];
        for (uint32_t i = 0; pixelsize > 10 && i < pixelsize-10; i++)
        {
            uint16_t * pix = out + (i*3);
            pix[0] = (uint16_t)MIN(red1d[i], 65535);
            pix[1] = (uint16_t)MIN(green1d[i], 65535);
            pix[2] = (uint16_t)MIN(blue1d[i], 65535);
        }

        pthread_mutex_lock( &video->g_mutexFind );
        video->cached_frames[cache_frame] = video->cached_frames[cache_frame] == MLV_FRAME_INVALIDATED
            ? MLV_FRAME_NOT_CACHED : MLV_FRAME_IS_CACHED;
        pthread_cond_broadcast(&video->cache_changed);
        pthread_mutex_unlock( &video->g_mutexFind );

        DEBUG( printf("Debayered frame %" PRIu64 "/%" PRIu64 " has been cached.\n", cache_frame+1, video->cache_limit_frames); )
    }

cleanup:
    free(red1d);
    free(red2d);
    free(green1d);
    free(green2d);
    free(blue1d);
    free(blue2d);
    free(imagefloat2d);
    free(imagefloat1d);

    pthread_mutex_lock(&video->g_mutexFind);
    --video->cache_thread_count;
    pthread_cond_broadcast(&video->cache_changed);
    pthread_mutex_unlock(&video->g_mutexFind);
    return NULL;
}

/* Gets a freshly debayered frame every time ( temp memory should be Width * Height * sizeof(float) ) */
int get_mlv_raw_frame_debayered( mlvObject_t * video,
                                 uint64_t frame_index,
                                 float * temp_memory,
                                 uint16_t * output_frame,
                                 int debayer_type ) /* 0=bilinear 1=amaze ... */
{
    int width = getMlvWidth(video);
    int height = getMlvHeight(video);

    /* Get the raw data in B&W */
    if (getMlvRawFrameFloat(video, frame_index, temp_memory))
    {
        memset(output_frame, 0, (size_t)width * height * 3 * sizeof(uint16_t));
        return 1;
    }

    wb_convert_info_t wb_info;

    /* WB conversion for ideal debayer result, not for bilinear, easy and non debayer */
    if( !( debayer_type == 0 || debayer_type == 2 || debayer_type == 3 ) )
    {
        wb_convert(&wb_info, temp_memory, width, height, getMlvBlackLevel(video));

        /* CA correction, multithreaded, not for bilinear, easy and non debayer because not visible and slow */
        if( video->ca_red <= -0.1 || video->ca_red >= 0.1
         || video->ca_blue <= -0.1 || video->ca_blue >= 0.1 )
        {
            /* 2d array for CA correction */
            float ** __restrict imagefloat2d = (float **)malloc(height * sizeof(float *));
            for (int y = 0; y < height; ++y) imagefloat2d[y] = (float *)(temp_memory+(y*width));

            /* the magic CA correction function */
            /*CA_correct_RT(imagefloat2d, 0, 0, width, height,
                          0, 0, width, height,
                          0, video->ca_red, video->ca_blue);*/ /*auto, red, blue*/

            lrtpCaCorrect( imagefloat2d, 0, 0, width, height,
                           0, 0, video->ca_red, video->ca_blue, 0 );
            free(imagefloat2d);
        }
    }

    /* Debayer */
    if (/*debayer_type == 1 ||*/ debayer_type == 4 || debayer_type == 5 || /*debayer_type == 6 ||*/ debayer_type == 7 || debayer_type == 8)
    {
        //AMaZE and AHD disabled from librtprocess because of bad artifacts
        debayerLibRtProcess(output_frame, temp_memory, width, height, debayer_type, video->processing->cam_matrix);
    }
    else if (debayer_type == 1 )
    {
        debayerAmaze(output_frame, temp_memory, width, height, getMlvCpuCores(video), getMlvBlackLevel(video));
    }
    else if(debayer_type == 2 || debayer_type == 3)
    {
        /* threaded easy types */
        debayerEasy(output_frame, temp_memory, width, height, getMlvCpuCores(video), debayer_type);
    }
    else if (debayer_type == 6 )
    {
        debayerAhd(output_frame, temp_memory, width, height);
    }
    else
    {
        /* Debayer quickly (bilinearly) */
        debayerBasic(output_frame, temp_memory, width, height, 1);
    }

    /* WB conversion undo for ideal debayer result */
    if( !( debayer_type == 0 || debayer_type == 2 || debayer_type == 3 ) )
        wb_undo(&wb_info, output_frame, width, height, getMlvBlackLevel(video));

    return 0;
}
