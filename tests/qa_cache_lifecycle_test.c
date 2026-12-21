#include <assert.h>
#include <pthread.h>
#include <stdlib.h>

#include "../src/mlv/video_mlv.h"

int main(void)
{
    mlvObject_t video = { 0 };
    assert(!pthread_mutex_init(&video.g_mutexFind, NULL));
    assert(!pthread_mutex_init(&video.g_mutexCount, NULL));
    assert(!pthread_cond_init(&video.cache_changed, NULL));

    video.cache_limit_frames = 3;
    video.cache_limit_bytes = 1234;
    video.cache_next = 2;
    video.cached_frames = malloc(video.cache_limit_frames);
    video.cache_memory_block = malloc(64);
    video.rgb_raw_frames = malloc(3 * sizeof(*video.rgb_raw_frames));
    assert(video.cached_frames && video.cache_memory_block && video.rgb_raw_frames);
    video.cached_frames[0] = MLV_FRAME_NOT_CACHED;
    video.cached_frames[1] = MLV_FRAME_BEING_CACHED;
    video.cached_frames[2] = MLV_FRAME_INVALIDATED;

    mark_mlv_uncached(&video);
    assert(video.cached_frames[0] == MLV_FRAME_NOT_CACHED);
    assert(video.cached_frames[1] == MLV_FRAME_INVALIDATED);
    assert(video.cached_frames[2] == MLV_FRAME_INVALIDATED);

    disableMlvCaching(&video);
    assert(video.stop_caching);
    assert(video.cache_next == 0);
    assert(video.cache_limit_frames == 0);
    assert(video.cache_memory_block == NULL);
    assert(video.rgb_raw_frames == NULL);
    assert(video.cached_frames[0] == MLV_FRAME_NOT_CACHED);
    assert(video.cached_frames[1] == MLV_FRAME_NOT_CACHED);
    assert(video.cached_frames[2] == MLV_FRAME_NOT_CACHED);

    disableMlvCaching(&video);
    assert(video.cache_limit_frames == 0);
    free(video.cached_frames);
    pthread_cond_destroy(&video.cache_changed);
    pthread_mutex_destroy(&video.g_mutexCount);
    pthread_mutex_destroy(&video.g_mutexFind);
    return 0;
}
