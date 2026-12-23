/*!
 * \file blur_threaded.c
 * \author masc4ii & ilia3101
 * \copyright 2018
 * \brief a blur using threads
 */

#include "blur_threaded.h"
#include <limits.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))

typedef struct {
    uint16_t *in;
    uint16_t *temp;
    int width;
    int height;
    int radius;
    uint8_t threads;
} blur_context_t;

typedef struct {
    blur_context_t *context;
    int thread_num;
} blur_thread_arg_t;

void* horizontal_blur(void* tnum)
{
    blur_thread_arg_t *argument = tnum;
    blur_context_t *context = argument->context;
    /* Row length */
    int rl = context->width * 3;
    int radius_x = context->radius * 3;
    int blur_diameter = context->radius * 2 + 1;
    int thread_num = argument->thread_num;
    int start = (context->height / context->threads) * thread_num;
    int end;
    if (thread_num == context->threads - 1)
        end = context->height;
    else
        end = (context->height / context->threads)*(thread_num + 1);

    /* Offset - do twice on channel '1' and '2' (Cb and Cr) */
    int limit_x = (context->width-context->radius-1)*3;
    for (int offset = 0; offset < 3; ++offset)
    {
        /* Horizontal blur */
        for (int y = start; y < end; ++y) /* rows */
        {
            uint16_t * temp_row = context->temp + (y * rl)+offset; /* current row ouptut */
            uint16_t * row = context->in + (y * rl)+offset; /* current row */

            int64_t sum = (int64_t)row[0] * blur_diameter;

            /* Split in to 3 parts to avoid MIN/MAX */
            for (int x = -radius_x; x < radius_x; x+=3)
            {
                sum -= row[MAX(x-radius_x, 0)];
                sum += row[x+radius_x+3];
                temp_row[MAX(x, 0)] = sum / blur_diameter;
            }
            for (int x = radius_x; x < limit_x; x+=3)
            {
                sum -= row[x-radius_x];
                sum += row[x+radius_x+3];
                temp_row[x] = sum / blur_diameter;
            }
            for (int x = limit_x; x < rl; x+=3)
            {
                sum -= row[x-radius_x];
                sum += row[MIN(x+radius_x+3, rl-3)];
                temp_row[x] = sum / blur_diameter;
            }
        }
    }

    return NULL;
}

void* vertical_blur(void* tnum)
{
    blur_thread_arg_t *argument = tnum;
    blur_context_t *context = argument->context;
    //* Row length */
    int rl = context->width * 3;
    int blur_diameter = context->radius * 2 + 1;
    int thread_num = argument->thread_num;
    int start = (context->width / context->threads) * thread_num;
    int end;
    if (thread_num == context->threads - 1)
        end = context->width;
    else
        end = (context->width / context->threads)*(thread_num + 1);

    for (int offset =0; offset < 3; ++offset)
    {
        /* Vertical blur */
        int limit_y = context->height-context->radius-1;
        for (int x = start; x < end; ++x) /* columns */
        {
            uint16_t * temp_col = context->in + (x*3);
            uint16_t * col = context->temp + (x*3);

            int64_t sum = (int64_t)context->temp[x*3+offset] * blur_diameter;

            for (int y = -context->radius; y < context->radius; ++y)
            {
                sum -= col[MAX((y-context->radius), 0)*rl+offset];
                sum += col[(y+context->radius+1)*rl+offset];
                temp_col[MAX(y, 0)*rl+offset] = sum / blur_diameter;
            }
            {
                uint16_t * minus = col + (offset);
                uint16_t * plus = col + ((context->radius*2+1)*rl + offset);
                uint16_t * temp = temp_col + (context->radius*rl + offset);
                uint16_t * end = temp_col + (limit_y*rl + offset);
                while (temp < end)
                {
                    sum -= *minus;
                    sum += *plus;
                    *temp = sum / blur_diameter;
                    minus += rl;
                    plus += rl;
                    temp += rl;
                }
            }
            for (int y = limit_y; y < context->height; ++y)
            {
                sum -= col[(y-context->radius)*rl+offset];
                sum += col[MIN((y+context->radius+1), context->height-1)*rl+offset];
                temp_col[y*rl+offset] = sum / blur_diameter;
            }
        }
    }

    return NULL;
}

static int run_blur_stage(void *(*worker)(void *), blur_context_t *context)
{
    pthread_t thread[context->threads];
    blur_thread_arg_t arguments[context->threads];
    int created = 0;

    for (int i = 0; i < context->threads; ++i)
    {
        arguments[i].context = context;
        arguments[i].thread_num = i;
        if (pthread_create(&thread[i], NULL, worker, &arguments[i]) != 0)
            break;
        created++;
    }

    int success = created == context->threads;
    for (int i = 0; i < created; ++i)
    {
        if (pthread_join(thread[i], NULL) != 0)
            success = 0;
    }

    return success;
}

/* Box blur threaded*/
void blur_image_threaded( uint16_t * __restrict in,
                 uint16_t * __restrict temp,
                 int width, int height, int radius,
                 uint8_t threads )
{
    if (!in || !temp || width <= 0 || height <= 0 || radius <= 0 || threads == 0)
        return;
    if (width > INT_MAX / 3 || height > INT_MAX / 3)
        return;
    if ((size_t)width > SIZE_MAX / (size_t)height ||
        (size_t)width * (size_t)height > (size_t)INT_MAX / 3)
        return;
    if (radius > (width - 1) / 2 || radius > (height - 1) / 2)
        return;

    blur_context_t context = {
        in,
        temp,
        width,
        height,
        radius,
        threads
    };

    if (!run_blur_stage(horizontal_blur, &context))
        return;
    run_blur_stage(vertical_blur, &context);
}
