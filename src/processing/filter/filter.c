#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>

#include "filter.h"

#define MIN(X, Y) (((X) < (Y)) ? (X) : (Y))
#define MAX(X, Y) (((X) > (Y)) ? (X) : (Y))
#define LIMIT16(X) MAX(MIN(X, 65535), 0)

/* Nothing to see here */
#include "film.h"

filterObject_t * initFilterObject()
{
    filterObject_t * filter = calloc(1, sizeof(filterObject_t));
    if (!filter)
        return NULL;

    /* 
     * """""""""Diclaimer"""""""""
     * These networks are *definitely* *not* imitating any well known plugin 
     * that claims to convert anything to film or anything like that.
     */

    /* FJ preset */
    char filmprofile_fj[] = FILM_FJ;
    filter->net_fj = genann_read(filmprofile_fj);

    /* Kodak Vision 3 preset */
    char filmprofile_vis3[] = FILM_VIS3;
    filter->net_vis3 = genann_read(filmprofile_vis3);

    /* Kodak Portra 400 preset */
    char filmprofile_p400[] = FILM_P400;
    filter->net_p400 = genann_read(filmprofile_p400);

    /* Kodak Ektar 100 */
    char filmprofile_kodak_ektar[] = FILM_KODAK_EKTAR;
    filter->net_kodak_ektar = genann_read(filmprofile_kodak_ektar);

    /* Toy Camera */
    char filmprofile_toyc[] = FILM_TOYC;
    filter->net_toyc = genann_read(filmprofile_toyc);

    /* Sepia Tone */
    char filmprofile_sepia[] = FILM_SEPIA;
    filter->net_sepia = genann_read(filmprofile_sepia);

    /* Cinematic 1 */
    char filmprofile_cine1[] = FILM_CINE1;
    filter->net_cine1 = genann_read(filmprofile_cine1);

    /* Cinematic 2 */
    char filmprofile_cine2[] = FILM_CINE2;
    filter->net_cine2 = genann_read(filmprofile_cine2);

    /* Cinematic 3 */
    char filmprofile_cine3[] = FILM_CINE3;
    filter->net_cine3 = genann_read(filmprofile_cine3);

    if (!filter->net_fj || !filter->net_vis3 || !filter->net_p400 ||
        !filter->net_kodak_ektar || !filter->net_toyc || !filter->net_sepia ||
        !filter->net_cine1 || !filter->net_cine2 || !filter->net_cine3)
    {
        freeFilterObject(filter);
        return NULL;
    }

    filterObjectSetFilterStrength(filter, 1.0);

    return filter;
}

static genann * filter_network(filterObject_t * filter)
{
    switch (filter->filter_option)
    {
        case FILTER_FILM_FJ: return filter->net_fj;
        case FILTER_FILM_VIS3: return filter->net_vis3;
        case FILTER_FILM_P400: return filter->net_p400;
        case FILTER_FILM_E100: return filter->net_kodak_ektar;
        case FILTER_TOYC: return filter->net_toyc;
        case FILTER_SEPIA: return filter->net_sepia;
        case FILTER_CINE1: return filter->net_cine1;
        case FILTER_CINE2: return filter->net_cine2;
        case FILTER_CINE3: return filter->net_cine3;
        default: return NULL;
    }
}

static size_t filter_lut_index(double value)
{
    if (!(value > 0.0))
        return 0;
    if (value >= 1.0)
        return 65535;
    return (size_t)(value * 65535.0);
}

void applyFilterObject( filterObject_t * filter,
                        int width, int height,
                        uint16_t * image )
{
    if (!filter || !image || width <= 0 || height <= 0 || filter->strength < 0.01)
        return;

    if ((size_t)width > SIZE_MAX / (size_t)height)
        return;
    size_t pixel_count = (size_t)width * (size_t)height;
    if (pixel_count > SIZE_MAX / 3)
        return;

    double pixel[3];

    uint16_t * end = image + (pixel_count * 3);

    /* We need a copy or it gets messed up on many threads */
    genann * source = filter_network(filter);
    if (!source)
        return;
    genann * net = genann_copy(source);
    if (!net)
        return;

    for (uint16_t * pix = image; pix < end; pix += 3)
    {
        pixel[0] = ((double)pix[0])/65535.0;
        pixel[1] = ((double)pix[1])/65535.0;
        pixel[2] = ((double)pix[2])/65535.0;
        const double * filtered = genann_run(net, pixel);
        pix[0] = LIMIT16(filter->processed[filter_lut_index(filtered[0])] + filter->original[pix[0]]);
        pix[1] = LIMIT16(filter->processed[filter_lut_index(filtered[1])] + filter->original[pix[1]]);
        pix[2] = LIMIT16(filter->processed[filter_lut_index(filtered[2])] + filter->original[pix[2]]);
    }

    genann_free(net);
}

/* Set effect strength, 0.0-1.0 */
void filterObjectSetFilterStrength(filterObject_t * filter, double strength)
{
    if (!filter)
        return;
    if (!(strength >= 0.0))
        strength = 0.0;
    if (strength > 1.0)
        strength = 1.0;
    filter->strength = strength;
    double istrength = 1.0 - strength;
    for (int i = 0; i < 65536; ++i)
    {
        filter->processed[i] = (int32_t)(strength * (double)i);
        filter->original[i] = (int32_t)(istrength * (double)i);
    }
}

void freeFilterObject(filterObject_t * filter)
{
    if (!filter)
        return;
    genann_free(filter->net_fj);
    genann_free(filter->net_vis3);
    genann_free(filter->net_p400);
    genann_free(filter->net_kodak_ektar);
    genann_free(filter->net_toyc);
    genann_free(filter->net_sepia);
    genann_free(filter->net_cine1);
    genann_free(filter->net_cine2);
    genann_free(filter->net_cine3);
    free(filter);
}

void filterObjectSetFilter(filterObject_t * filter, int filterID)
{
    if (!filter)
        return;
    filter->filter_option = filterID;
}
