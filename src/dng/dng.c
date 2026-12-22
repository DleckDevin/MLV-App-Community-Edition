/*
 * Copyright (C) 2014 David Milligan
 *
 * Updated and modified by bouncyball (2016-2017)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the
 * Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor,
 * Boston, MA  02110-1301, USA.
 */

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef __SSSE3__
#include <tmmintrin.h>
#endif
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <errno.h>
#include <unistd.h>
#endif

#include "dng.h"
#include "dng_tag_codes.h"
#include "dng_tag_types.h"
#include "dng_tag_values.h"
#include "../mlv/camid/camera_id.h"

#include "../mlv/liblj92/lj92.h"
#include "../mlv/llrawproc/llrawproc.h"
#include "../mlv/mcraw/mcraw.h"
#include "../mlv/macros.h"
#include "../mlv/atomic_output.h"

#define IFD0_COUNT 41
#define EXIF_IFD_COUNT 11
#define PACK(a) (((uint16_t)a[1] << 16) | ((uint16_t)a[0]))
#define PACK2(a,b) (((uint16_t)b << 16) | ((uint16_t)a))
#define STRING_ENTRY(a,b,c) (uint32_t)(strlen(a) + 1), add_string(a, b, c)
#define RATIONAL_ENTRY(a,b,c,d) (d/2), add_array(a, b, c, d)
#define RATIONAL_ENTRY2(a,b,c,d) 1, add_rational(a, b, c, d)
#define ARRAY_ENTRY(a,b,c,d) d, add_array(a, b, c, d)
#define HEADER_SIZE 2048
#define COUNT(x) ((int)(sizeof(x)/sizeof((x)[0])))

#define SOFTWARE_NAME "MLV App"
#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))
#define COERCE(x,lo,hi) MAX(MIN((x),(hi)),(lo))
#define ABS(a) ((a) > 0 ? (a) : -(a))
#define ROR16(v,a) ((v) >> (a) | (v) << (16-(a)))
#define ROL16(v,a) ((v) << (a) | (v) >> (16-(a)))
#define log2(x) log((float)(x))/log(2.)

#ifdef __WIN32
#define FMT_SIZE "%u"
#else
#define FMT_SIZE "%zu"
#endif

static int dng_read_at(mlvObject_t *mlv_data, uint16_t chunk, uint64_t offset, void *buffer, size_t size)
{
    if (!size || offset > INT64_MAX || size > (uint64_t)INT64_MAX - offset) return 0;

    FILE *stream = mlv_data->file[chunk];
    size_t total = 0;
#ifdef _WIN32
    HANDLE source = (HANDLE)_get_osfhandle(_fileno(stream));
    HANDLE handle = ReOpenFile(source, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0);
    if (handle == INVALID_HANDLE_VALUE)
    {
        pthread_mutex_lock(mlv_data->main_file_mutex + chunk);
        int success = fseeko64(stream, offset, SEEK_SET) == 0 && fread(buffer, size, 1, stream) == 1;
        pthread_mutex_unlock(mlv_data->main_file_mutex + chunk);
        return success;
    }

    LARGE_INTEGER position;
    position.QuadPart = offset;
    if (SetFilePointerEx(handle, position, NULL, FILE_BEGIN))
    {
        while (total < size)
        {
            DWORD request = (DWORD)MIN(size - total, MAXDWORD);
            DWORD bytes = 0;
            if (!ReadFile(handle, (char *)buffer + total, request, &bytes, NULL) || !bytes) break;
            total += bytes;
        }
    }
    CloseHandle(handle);
#else
    int fd = fileno(stream);
    while (total < size)
    {
        off_t position = (off_t)(offset + total);
        if (position < 0 || (uint64_t)position != offset + total) return 0;
        ssize_t bytes = pread(fd, (char *)buffer + total, size - total, position);
        if (bytes < 0 && errno == EINTR) continue;
        if (bytes <= 0) return 0;
        total += (size_t)bytes;
    }
#endif
    return total == size;
}

static int dng_path_is_input(mlvObject_t *mlv_data, const char *path)
{
    if (!mlv_data || !path) return 1;
#ifdef _WIN32
    const DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD error = GetLastError();
        return error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
    }
    if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) return 1;
    HANDLE target = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (target == INVALID_HANDLE_VALUE) return 1;
    BY_HANDLE_FILE_INFORMATION target_info;
    int result = !GetFileInformationByHandle(target, &target_info);
    for (int chunk = 0; !result && chunk < mlv_data->filenum; ++chunk)
    {
        if (!mlv_data->file[chunk]) { result = 1; break; }
        BY_HANDLE_FILE_INFORMATION source_info;
        HANDLE source = (HANDLE)_get_osfhandle(_fileno(mlv_data->file[chunk]));
        if (source == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(source, &source_info))
            result = 1;
        else if (source_info.dwVolumeSerialNumber == target_info.dwVolumeSerialNumber &&
                 source_info.nFileIndexHigh == target_info.nFileIndexHigh &&
                 source_info.nFileIndexLow == target_info.nFileIndexLow)
            result = 1;
    }
    CloseHandle(target);
    return result;
#else
    struct stat target;
    if (lstat(path, &target) != 0) return errno == ENOENT ? 0 : 1;
    if (!S_ISREG(target.st_mode)) return 1;
    for (int chunk = 0; chunk < mlv_data->filenum; ++chunk)
    {
        if (!mlv_data->file[chunk]) return 1;
        struct stat source;
        if (fstat(fileno(mlv_data->file[chunk]), &source) != 0) return 1;
        if (source.st_dev == target.st_dev && source.st_ino == target.st_ino) return 1;
    }
    return 0;
#endif
}

//MLV WB modes
enum
{
    WB_AUTO         = 0,
    WB_SUNNY        = 1,
    WB_SHADE        = 8,
    WB_CLOUDY       = 2,
    WB_TUNGSTEN     = 3,
    WB_FLUORESCENT  = 4,
    WB_FLASH        = 5,
    WB_CUSTOM       = 6,
    WB_KELVIN       = 9
};

/*****************************************************************************************************
 * Kelvin/Green to RGB Multipliers from UFRAW
 *****************************************************************************************************/

#define COLORS 3

/* Convert between Temperature and RGB.
 * Base on information from http://www.brucelindbloom.com/
 * The fit for D-illuminant between 4000K and 23000K are from CIE
 * The generalization to 2000K < T < 4000K and the blackbody fits
 * are my own and should be taken with a grain of salt.
 */
static const double XYZ_to_RGB[3][3] = {
    { 3.24071,    -0.969258,  0.0556352 },
    { -1.53726,    1.87599,    -0.203996 },
    { -0.498571,    0.0415557,  1.05707 }
};

static const double xyz_rgb[3][3] = {
    { 0.412453, 0.357580, 0.180423 },
    { 0.212671, 0.715160, 0.072169 },
    { 0.019334, 0.119193, 0.950227 }
};

static inline void temperature_to_RGB(double T, double RGB[3])
{
    int c;
    double xD, yD, X, Y, Z, max;
    // Fit for CIE Daylight illuminant
    if (T <= 4000)
    {
        xD = 0.27475e9 / (T * T * T) - 0.98598e6 / (T * T) + 1.17444e3 / T + 0.145986;
    }
    else if (T <= 7000)
    {
        xD = -4.6070e9 / (T * T * T) + 2.9678e6 / (T * T) + 0.09911e3 / T + 0.244063;
    }
    else
    {
        xD = -2.0064e9 / (T * T * T) + 1.9018e6 / (T * T) + 0.24748e3 / T + 0.237040;
    }
    yD = -3 * xD * xD + 2.87 * xD - 0.275;
    
    // Fit for Blackbody using CIE standard observer function at 2 degrees
    //xD = -1.8596e9/(T*T*T) + 1.37686e6/(T*T) + 0.360496e3/T + 0.232632;
    //yD = -2.6046*xD*xD + 2.6106*xD - 0.239156;
    
    // Fit for Blackbody using CIE standard observer function at 10 degrees
    //xD = -1.98883e9/(T*T*T) + 1.45155e6/(T*T) + 0.364774e3/T + 0.231136;
    //yD = -2.35563*xD*xD + 2.39688*xD - 0.196035;
    
    X = xD / yD;
    Y = 1;
    Z = (1 - xD - yD) / yD;
    max = 0;
    for (c = 0; c < 3; c++) {
        RGB[c] = X * XYZ_to_RGB[0][c] + Y * XYZ_to_RGB[1][c] + Z * XYZ_to_RGB[2][c];
        if (RGB[c] > max) max = RGB[c];
    }
    for (c = 0; c < 3; c++) RGB[c] = RGB[c] / max;
}

static inline void pseudoinverse (double (*in)[3], double (*out)[3], int size)
{
    double work[3][6], num;
    int i, j, k;
    
    for (i=0; i < 3; i++) {
        for (j=0; j < 6; j++)
            work[i][j] = j == i+3;
        for (j=0; j < 3; j++)
            for (k=0; k < size; k++)
                work[i][j] += in[k][i] * in[k][j];
    }
    for (i=0; i < 3; i++) {
        num = work[i][i];
        for (j=0; j < 6; j++)
            work[i][j] /= num;
        for (k=0; k < 3; k++) {
            if (k==i) continue;
            num = work[k][i];
            for (j=0; j < 6; j++)
                work[k][j] -= work[i][j] * num;
        }
    }
    for (i=0; i < size; i++)
        for (j=0; j < 3; j++)
            for (out[i][j]=k=0; k < 3; k++)
                out[i][j] += work[j][k+3] * in[i][k];
}

static inline void cam_xyz_coeff (double cam_xyz[4][3], float pre_mul[4], float rgb_cam[3][4])
{
    double cam_rgb[4][3], inverse[4][3], num;
    int i, j, k;
    
    for (i=0; i < COLORS; i++)                /* Multiply out XYZ colorspace */
        for (j=0; j < 3; j++)
            for (cam_rgb[i][j] = k=0; k < 3; k++)
                cam_rgb[i][j] += cam_xyz[i][k] * xyz_rgb[k][j];
    
    for (i=0; i < COLORS; i++) {                /* Normalize cam_rgb so that */
        for (num=j=0; j < 3; j++)                /* cam_rgb * (1,1,1) is (1,1,1,1) */
            num += cam_rgb[i][j];
        for (j=0; j < 3; j++)
            cam_rgb[i][j] /= num;
        pre_mul[i] = 1 / num;
    }
    pseudoinverse (cam_rgb, inverse, COLORS);
    for (i=0; i < 3; i++)
        for (j=0; j < COLORS; j++)
            rgb_cam[i][j] = inverse[j][i];
}


static void kelvin_green_to_multipliers(double temperature, double green, double chanMulArray[3], uint32_t cam_id)
{
    float pre_mul[4], rgb_cam[3][4];
    double cam_xyz[4][3];
    double rgbWB[3];
    double cam_rgb[3][3];
    double rgb_cam_transpose[4][3];
    int c, cc, i, j;

    int32_t * color_matrix = camidGetColorMatrix2(cam_id);
    for (i = 0; i < 9; i++)
    {
        cam_xyz[i/3][i%3] = (double)color_matrix[i*2] / (double)color_matrix[i*2 + 1];
    }
    
    for (i = 9; i < 12; i++)
    {
        cam_xyz[i/3][i%3] = 0;
    }
    
    cam_xyz_coeff (cam_xyz, pre_mul, rgb_cam);
    
    for (i = 0; i < 4; i++) for (j = 0; j < 3; j++)
    {
        rgb_cam_transpose[i][j] = rgb_cam[j][i];
    }
    
    pseudoinverse(rgb_cam_transpose, cam_rgb, 3);
    
    temperature_to_RGB(temperature, rgbWB);
    rgbWB[1] = rgbWB[1] / green;
    
    for (c = 0; c < 3; c++)
    {
        double chanMulInv = 0;
        for (cc = 0; cc < 3; cc++)
            chanMulInv += 1 / pre_mul[c] * cam_rgb[c][cc] * rgbWB[cc];
        chanMulArray[c] = 1 / chanMulInv;
    }
    
    /* normalize green multiplier */
    chanMulArray[0] /= chanMulArray[1];
    chanMulArray[2] /= chanMulArray[1];
    chanMulArray[1] = 1;
}

static void get_white_balance(mlv_wbal_hdr_t wbal_hdr, int32_t *wbal, uint32_t cam_id)
{
    if(wbal_hdr.wb_mode == WB_CUSTOM)
    {
        wbal[0] = wbal_hdr.wbgain_r; wbal[1] = wbal_hdr.wbgain_g;
        wbal[2] = wbal_hdr.wbgain_g; wbal[3] = wbal_hdr.wbgain_g;
        wbal[4] = wbal_hdr.wbgain_b; wbal[5] = wbal_hdr.wbgain_g;
    }
    else
    {
        double kelvin = 5500;
        double green = 1.0;
        
        //TODO: G/M shift, not sure how this relates to "green" parameter
        if(wbal_hdr.wb_mode == WB_AUTO || wbal_hdr.wb_mode == WB_KELVIN)
        {
            kelvin = wbal_hdr.kelvin;
        }
        else if(wbal_hdr.wb_mode == WB_SUNNY)
        {
            kelvin = 5500;
        }
        else if(wbal_hdr.wb_mode == WB_SHADE)
        {
            kelvin = 7000;
        }
        else if(wbal_hdr.wb_mode == WB_CLOUDY)
        {
            kelvin = 6000;
        }
        else if(wbal_hdr.wb_mode == WB_TUNGSTEN)
        {
            kelvin = 3200;
        }
        else if(wbal_hdr.wb_mode == WB_FLUORESCENT)
        {
            kelvin = 4000;
        }
        else if(wbal_hdr.wb_mode == WB_FLASH)
        {
            kelvin = 5500;
        }
        double chanMulArray[3];
        kelvin_green_to_multipliers(kelvin, green, chanMulArray, cam_id);
        wbal[0] = 1000000; wbal[1] = (int32_t)(chanMulArray[0] * 1000000);
        wbal[2] = 1000000; wbal[3] = (int32_t)(chanMulArray[1] * 1000000);
        wbal[4] = 1000000; wbal[5] = (int32_t)(chanMulArray[2] * 1000000);
    }
}

/*****************************************************************************************************/


static uint16_t tiff_header[] = { byteOrderII, magicTIFF, 8, 0};

struct directory_entry {
    uint16_t tag;
    uint16_t type;
    uint32_t count;
    uint32_t value;
};

/* CDNG tag codes */
enum
{
    tcTimeCodes             = 51043,
    tcFrameRate             = 51044,
    tcTStop                 = 51058,
    tcReelName              = 51081,
    tcCameraLabel           = 51105,
};

static uint32_t add_array(int32_t * array, uint8_t * buffer, uint32_t * data_offset, size_t length)
{
    uint32_t result = *data_offset;
    memcpy(buffer + result, array, length * sizeof(int32_t));
    *data_offset += length * sizeof(int32_t);
    return result;
}

static uint32_t add_string(const char *str, uint8_t *buffer, uint32_t *data_offset)
{
    uint32_t result = 0;
    size_t length = strlen(str) + 1;
    if(length <= 4)
    {
        //we can fit in 4 bytes, so just pack the string into result
        memcpy(&result, str, length);
    }
    else
    {
        result = *data_offset;
        memcpy(buffer + result, str, length);
        *data_offset += length;
        //align to 2 bytes
        if(*data_offset % 2) *data_offset += 1;
    }
    return result;
}

static uint32_t add_rational(int32_t numerator, int32_t denominator, uint8_t * buffer, uint32_t * data_offset)
{
    uint32_t result = *data_offset;
    memcpy(buffer + *data_offset, &numerator, sizeof(int32_t));
    *data_offset += sizeof(int32_t);
    memcpy(buffer + *data_offset, &denominator, sizeof(int32_t));
    *data_offset += sizeof(int32_t);
    return result;
}

static inline uint8_t to_tc_byte(int value)
{
    return (((value / 10) << 4) | (value % 10));
}

static uint32_t add_timecode(double framerate, int frame, uint8_t * buffer, uint32_t * data_offset)
{
    uint32_t result = *data_offset;
    memset(buffer + *data_offset, 0, 8);
    int hours, minutes, seconds, frames;
    
    /*
    //use drop frame if the framerate is close to 30 / 1.001
    int drop_frame = round((1.0 - framerate / ceil(framerate)) * 1000) == 1 && ceil(framerate) == 30;
    
    if (drop_frame)
    {
        int d = frame / 17982;
        int m = frame % 17982;
        int f = frame + 18 * d + 2 * (MAX(0, m - 2) / 1798);
        
        hours = ((f / 30) / 60) / 60;
        minutes = ((f / 30) / 60) % 60;
        seconds = (f / 30) % 60;
        frames = f % 30;
    }
    */
    
    //round the framerate to the next largest integral framerate
    //tc will not match real world time if framerate is not an integer
    double time = framerate == 0 ? 0 : frame / (framerate > 1 ? round(framerate) : framerate);
    hours = (int)floor(time / 3600);
    minutes = ((int)floor(time / 60)) % 60;
    seconds = ((int)floor(time)) % 60;
    frames = framerate > 1 ? (frame % ((int)round(framerate))) : 0;
    
    buffer[*data_offset] = to_tc_byte(frames) & 0x3F;
    //if(drop_frame) buffer[*data_offset] = buffer[*data_offset] | (1 << 7); //set the drop frame bit
    buffer[*data_offset + 1] = to_tc_byte(seconds) & 0x7F;
    buffer[*data_offset + 2] = to_tc_byte(minutes) & 0x7F;
    buffer[*data_offset + 3] = to_tc_byte(hours) & 0x3F;
    
    *data_offset += 8;
    return result;
}

static void add_ifd(struct directory_entry * ifd, uint8_t * header, size_t * position, int count, uint32_t next_ifd_offset)
{
    *(uint16_t*)(header + *position) = count;
    *position += sizeof(uint16_t);
    memcpy(header + *position, ifd, count * sizeof(struct directory_entry));
    *position += count * sizeof(struct directory_entry);
    memcpy(header + *position, &next_ifd_offset, sizeof(uint32_t));
    *position += sizeof(uint32_t);
}

static char * format_datetime(char * datetime, mlvObject_t * mlv_data)
{
    uint32_t seconds = mlv_data->RTCI.tm_sec + (uint32_t)((mlv_data->VIDF.timestamp - mlv_data->RTCI.timestamp) / 1000000);
    uint32_t minutes = mlv_data->RTCI.tm_min + seconds / 60;
    uint32_t hours = mlv_data->RTCI.tm_hour + minutes / 60;
    uint32_t days = mlv_data->RTCI.tm_mday + hours / 24;
    //TODO: days could also overflow in the month, but this is no longer simple modulo arithmetic like with hr:min:sec
    sprintf(datetime, "%04d:%02d:%02d %02d:%02d:%02d",
            1900 + mlv_data->RTCI.tm_year,
            mlv_data->RTCI.tm_mon + 1,
            days,
            hours % 24,
            minutes % 60,
            seconds % 60);
    return datetime;
}

static const char *dngProperty(const char *properties, const char *key)
{
    size_t length = strlen(key);
    while (properties && *properties)
    {
        properties += strspn(properties, " \t\r\n");
        if (!strncmp(properties, key, length) && properties[length] == ':')
        {
            const char *value = properties + length + 1;
            return value + strspn(value, " \t");
        }
        properties = strpbrk(properties, "\r\n");
    }
    return NULL;
}

static int loadDngPropertiesString(const char *properties, const char *key, char *value, size_t capacity)
{
    const char *text = dngProperty(properties, key);
    if (!text || !capacity) return 0;
    size_t length = strcspn(text, "\r\n");
    if (length >= capacity) length = capacity - 1;
    memcpy(value, text, length);
    value[length] = 0;
    return (int)length;
}

static void loadDngPropertiesInt(const char *properties, const char *key, int *value)
{
    const char *text = dngProperty(properties, key);
    if (!text || !*text || *text == '\r' || *text == '\n') return;
    char *end;
    long parsed = strtol(text, &end, 10);
    if (end == text || parsed < 0 || parsed > UINT16_MAX) return;
    end += strspn(end, " \t");
    if (!*end || *end == '\r' || *end == '\n') *value = (int)parsed;
}

/* generates the CDNG header. The result is written into dng_data struct */
static void dng_fill_header(mlvObject_t * mlv_data, dngObject_t * dng_data, uint32_t frame_index, const char *props_filename)
{
    uint8_t * header = dng_data->header_buf;
    size_t position = 0;
    if(header)
    {
        memset(header, 0 , HEADER_SIZE);
        memcpy(header + position, tiff_header, sizeof(tiff_header));
        position += sizeof(tiff_header);
        
        uint32_t exif_ifd_offset = (uint32_t)(position + sizeof(uint16_t) + IFD0_COUNT * sizeof(struct directory_entry) + sizeof(uint32_t));
        uint32_t data_offset = exif_ifd_offset + sizeof(uint16_t) + EXIF_IFD_COUNT * sizeof(struct directory_entry) + sizeof(uint32_t);

        camera_id_t *camid = camidGet(mlv_data->IDNT.cameraModel);

        /* Use camid from mlv_data if current cam is default */
        if (!camid->cameraModel) {
            camid = &mlv_data->camid;
        }

        char *props_buffer = NULL;

        if (props_filename != NULL)
        {
            FILE *fd = fopen(props_filename, "rb");

            if (fd != NULL)
            {
                long file_size = fseek(fd, 0, SEEK_END) ? -1 : ftell(fd);
                if (file_size > 0 && !fseek(fd, 0, SEEK_SET))
                {
                    props_buffer = calloc((size_t)file_size + 1, 1);
                    if (props_buffer && fread(props_buffer, 1, file_size, fd) != (size_t)file_size)
                    {
                        free(props_buffer);
                        props_buffer = NULL;
                    }
                }
                fclose(fd);
            }
        }

        /* 'Make' Tag */
        char make[33] = { 0 };
        memcpy(make, mlv_data->IDNT.cameraName, 32);
        char * space = strchr(make, ' ');
        if(space) *space = 0x0;

        /* 'Camera Model Name' Tag */
        char model[33] = { 0 };
        memcpy(model, mlv_data->IDNT.cameraName, 32);

        /* 'Camera Serial Number' Tag */
        char serial[33] = { 0 };
        memcpy(serial, mlv_data->IDNT.cameraSerial, 32);
        
        /* 'Unique Camera Model' Tag */
        const char * unique_model = camid->cameraName[UNIQ];

        char unique_model2[64] = "";
        if (loadDngPropertiesString(props_buffer, "UniqueCameraModel", unique_model2, 64) > 0) {
            unique_model = unique_model2;
        }

        int black_level = mlv_data->llrawproc->dng_black_level;
        loadDngPropertiesInt(props_buffer, "BlackLevel", &black_level);

        int white_level = mlv_data->llrawproc->dng_white_level;
        loadDngPropertiesInt(props_buffer, "WhiteLevel", &white_level);


        /* Focal resolution stuff */
        int32_t focal_resolution_x[2] = { camid->focal_resolution_x[0], camid->focal_resolution_x[1] };
        int32_t focal_resolution_y[2] = { camid->focal_resolution_y[0], camid->focal_resolution_y[1] };

        /* Picture aspect ratio */
        int manual_ar = 0;
        int32_t pic_ar[4] = {1,1,1,1};
        int32_t * par = NULL;
        if(dng_data->par[0])
        {
#ifndef STDOUT_SILENT
            //printf("cDNG: manual aspect ratio used\n");
#endif
            manual_ar = 1;
            par = dng_data->par;
        }
        else
        {
#ifndef STDOUT_SILENT
            printf("cDNG: auto detected aspect ratio used\n");
#endif
            par = pic_ar;
        }

        /* If RAWC block present calculate AR and FR from binning/skipping values */
        if(mlv_data->RAWC.blockType[0])
        {
            int sampling_x = mlv_data->RAWC.binning_x + mlv_data->RAWC.skipping_x;
            int sampling_y = mlv_data->RAWC.binning_y + mlv_data->RAWC.skipping_y;

            if(!manual_ar)
            {
                par[2] = sampling_y; par[3] = sampling_x;
            }

            focal_resolution_x[1] = focal_resolution_x[1] * sampling_x;
            focal_resolution_y[1] = focal_resolution_y[1] * sampling_y;
        }
        else // use old method to calculate aspect ratio and detect crop_rec
        {
            double rawW = mlv_data->RAWI.raw_info.active_area.x2 - mlv_data->RAWI.raw_info.active_area.x1;
            double rawH = mlv_data->RAWI.raw_info.active_area.y2 - mlv_data->RAWI.raw_info.active_area.y1;
            double aspect_ratio = rawW / rawH;
            //check the aspect ratio of the original raw buffer, if it's > 2 and we're not in crop mode, then this is probably squeezed footage
            if(aspect_ratio > 2.0 && rawH <= 720 && llrpDetectFocusDotFixMode(mlv_data) != 2)
            {
                if(!manual_ar)
                {
                    // 5x3 line skpping
                    par[2] = 5; par[3] = 3;
                }

                focal_resolution_x[1] = focal_resolution_x[1] * 3;
                focal_resolution_y[1] = focal_resolution_y[1] * 5;
            }
            //if the width is larger than 2000, we're probably not in crop mode
            else if(rawW < 2000)
            {
                focal_resolution_x[1] = focal_resolution_x[1] * 3;
                focal_resolution_y[1] = focal_resolution_y[1] * 3;
            }
        }

        //we get the active area of the original raw source, not the recorded data, so overwrite the active area if the recorded data does
        //not contain the OB areas
        int32_t active_area[4];
        memcpy(active_area, mlv_data->RAWI.raw_info.dng_active_area, sizeof(active_area));
        if(mlv_data->RAWI.xRes < active_area[3] || mlv_data->RAWI.yRes < active_area[2])
        {
            active_area[0] = active_area[1] = 0;
            active_area[2] = mlv_data->RAWI.yRes;
            active_area[3] = mlv_data->RAWI.xRes;
        }
        
        /* FPS stuff*/
        int32_t frame_rate[2] = {mlv_data->MLVI.sourceFpsNom, mlv_data->MLVI.sourceFpsDenom};
        if(dng_data->fps_float > 0)
        {
            frame_rate[0] = (int32_t)(dng_data->fps_float * 1000);
            frame_rate[1] = 1000;
        }
        double frame_rate_f = frame_rate[1] == 0 ? 0 : (double)frame_rate[0] / (double)frame_rate[1];
        
        /* Date */
        char datetime[255];

        /* Baseline exposure stuff */
        int32_t basline_exposure[2] = {mlv_data->RAWI.raw_info.exposure_bias[0],mlv_data->RAWI.raw_info.exposure_bias[1]};
        if(basline_exposure[1] == 0)
        {
            basline_exposure[0] = 0;
            basline_exposure[1] = 1;
        }

        /* Time code stuff */
        //number of frames since midnight
        int tc_frame = (int)mlv_data->video_index[frame_index].frame_number;// + (uint64_t)((mlv_data->RTCI.tm_hour * 3600 + mlv_data->RTCI.tm_min * 60 + mlv_data->RTCI.tm_sec) * mlv_data->MLVI.sourceFpsNom) / (uint64_t)mlv_data->MLVI.sourceFpsDenom;
        
        /* White balance stuff */
        int32_t wbal[6];
        get_white_balance(mlv_data->WBAL, wbal, mlv_data->IDNT.cameraModel);

        uint32_t cfa_pattern = mlv_data->RAWI.raw_info.cfa_pattern;
        if (cfa_pattern == 0) {
            cfa_pattern = 0x02010100;   // RGGB
        }

        /* tcReelName */
        #ifdef _WIN32
        const char *base = strrchr(mlv_data->path, '\\');
        if (!base) base = strrchr(mlv_data->path, '/');
        #else
        const char *base = strrchr(mlv_data->path, '/');
        #endif
        base = base ? base + 1 : mlv_data->path;
        const char *extension = strrchr(base, '.');
        size_t length = extension ? (size_t)(extension - base) : strlen(base);
        char reel_name[256] = {0};
        memcpy(reel_name, base, length < sizeof(reel_name) ? length : sizeof(reel_name) - 1);


        /* Fill up IFD structs */
        struct directory_entry IFD0[IFD0_COUNT] =
        {
            {tcNewSubFileType,              ttLong,     1,      sfMainImage},
            {tcImageWidth,                  ttLong,     1,      mlv_data->RAWI.xRes},
            {tcImageLength,                 ttLong,     1,      mlv_data->RAWI.yRes},
            {tcBitsPerSample,               ttShort,    1,      mlv_data->llrawproc->dng_bit_depth},
            {tcCompression,                 ttShort,    1,      (!(dng_data->raw_output_state % 2)) ? ccUncompressed : ccJPEG},
            {tcPhotometricInterpretation,   ttShort,    1,      piCFA},
            {tcFillOrder,                   ttShort,    1,      1},
            {tcMake,                        ttAscii,    STRING_ENTRY(make, header, &data_offset)},
            {tcModel,                       ttAscii,    STRING_ENTRY(model, header, &data_offset)},
            {tcStripOffsets,                ttLong,     1,      (uint32_t)HEADER_SIZE},
            {tcOrientation,                 ttShort,    1,      1},
            {tcSamplesPerPixel,             ttShort,    1,      1},
            {tcRowsPerStrip,                ttShort,    1,      mlv_data->RAWI.yRes},
            {tcStripByteCounts,             ttLong,     1,      dng_data->image_size},
            {tcPlanarConfiguration,         ttShort,    1,      pcInterleaved},
            {tcSoftware,                    ttAscii,    STRING_ENTRY(SOFTWARE_NAME, header, &data_offset)},
            {tcDateTime,                    ttAscii,    STRING_ENTRY(format_datetime(datetime, mlv_data), header, &data_offset)},
            {tcCFARepeatPatternDim,         ttShort,    2,      0x00020002}, //2x2
            {tcCFAPattern,                  ttByte,     4,      cfa_pattern},
            {tcExifIFD,                     ttLong,     1,      exif_ifd_offset},
            {tcDNGVersion,                  ttByte,     4,      0x00000401}, //1.4.0.0 in little endian
            {tcUniqueCameraModel,           ttAscii,    STRING_ENTRY(unique_model, header, &data_offset)},
            {tcBlackLevel,                  ttLong,     1,      black_level},
            {tcWhiteLevel,                  ttLong,     1,      white_level},
            {tcDefaultScale,                ttRational, RATIONAL_ENTRY(par, header, &data_offset, 4)},
            {tcDefaultCropOrigin,           ttShort,    2,      PACK(mlv_data->RAWI.raw_info.crop.origin)},
            {tcDefaultCropSize,             ttShort,    2,      PACK2((active_area[3] - active_area[1]), (active_area[2] - active_area[0]))},
            {tcColorMatrix1,                ttSRational,RATIONAL_ENTRY(camid->ColorMatrix1, header, &data_offset, 18)},
            {tcColorMatrix2,                ttSRational,RATIONAL_ENTRY(camid->ColorMatrix2, header, &data_offset, 18)},
            {tcAsShotNeutral,               ttRational, RATIONAL_ENTRY(wbal, header, &data_offset, 6)},
            {tcBaselineExposure,            ttSRational,RATIONAL_ENTRY(basline_exposure, header, &data_offset, 2)},
            {tcCameraSerialNumber,          ttAscii,    STRING_ENTRY(serial, header, &data_offset)},
            {tcCalibrationIlluminant1,      ttShort,    1,      lsStandardLightA},
            {tcCalibrationIlluminant2,      ttShort,    1,      lsD65},
            {tcActiveArea,                  ttLong,     ARRAY_ENTRY(active_area, header, &data_offset, 4)},
            {tcForwardMatrix1,              ttSRational,RATIONAL_ENTRY(camid->ForwardMatrix1, header, &data_offset, 18)},
            {tcForwardMatrix2,              ttSRational,RATIONAL_ENTRY(camid->ForwardMatrix2, header, &data_offset, 18)},
            {tcTimeCodes,                   ttByte,     8,      add_timecode(frame_rate_f, tc_frame, header, &data_offset)},
            {tcFrameRate,                   ttSRational,RATIONAL_ENTRY(frame_rate, header, &data_offset, 2)},
            {tcReelName,                    ttAscii,    STRING_ENTRY(reel_name, header, &data_offset)},
            {tcBaselineExposureOffset,      ttSRational,RATIONAL_ENTRY2(0, 1, header, &data_offset)},
        };
        
        struct directory_entry EXIF_IFD[EXIF_IFD_COUNT] =
        {
            {tcExposureTime,                ttRational, RATIONAL_ENTRY2((int32_t)mlv_data->EXPO.shutterValue/1000, 1000, header, &data_offset)},
            {tcFNumber,                     ttRational, RATIONAL_ENTRY2(mlv_data->LENS.aperture, 100, header, &data_offset)},
            {tcISOSpeedRatings,             ttShort,    1,      mlv_data->EXPO.isoValue},
            {tcSensitivityType,             ttShort,    1,      stISOSpeed},
            {tcExifVersion,                 ttUndefined,4,      0x30333230},
            {tcSubjectDistance,             ttRational, RATIONAL_ENTRY2(mlv_data->LENS.focalDist, 100, header, &data_offset)},
            {tcFocalLength,                 ttRational, RATIONAL_ENTRY2(mlv_data->LENS.focalLength, 1, header, &data_offset)},
            {tcFocalPlaneXResolutionExif,   ttRational, RATIONAL_ENTRY(focal_resolution_x, header, &data_offset, 2)},
            {tcFocalPlaneYResolutionExif,   ttRational, RATIONAL_ENTRY(focal_resolution_x, header, &data_offset, 2)},
            {tcFocalPlaneResolutionUnitExif,ttShort,    1,      camid->focal_unit}, //inches
            {tcLensModelExif,               ttAscii,    STRING_ENTRY((char*)mlv_data->LENS.lensName, header, &data_offset)},
        };
        
        /* update the StripOffsets to the correct location
           the image data starts where our extra data ends */
        IFD0[9].value = data_offset;

        add_ifd(IFD0, header, &position, IFD0_COUNT, 0);
        add_ifd(EXIF_IFD, header, &position, EXIF_IFD_COUNT, 0);
        
        /* set real header size */
        dng_data->header_size = data_offset;

        if (props_buffer != NULL) {
            free(props_buffer);
        }
    }
}

/* unpack bits to 16 bit little endian and converts to real 14bit if less then 14bit depth detected
   output_buffer - the buffer where the result will be written
   input_buffer - a buffer containing the packed imaged data
   width - image width
   height - image height
   bpp - raw data bits per pixel
*/
static inline uint16_t unpack_sample(const uint16_t *input, uint64_t bit, unsigned depth)
{
    size_t word = bit / 16;
    unsigned end = (bit % 16) + depth;
    uint32_t pair = (uint32_t)input[word] << 16;
    if (end > 16) pair |= input[word + 1];
    return (pair >> (32 - end)) & ((1u << depth) - 1);
}

void dng_unpack_image_bits(uint16_t *output, uint16_t *input, int width, int height, uint32_t bpp)
{
    if (!bpp || bpp > 16) return;
    uint32_t pixels = (uint32_t)width * height;
    uint32_t done = 0;
    if (bpp == 10 || bpp == 12 || bpp == 14)
    {
        uint32_t groups = pixels / 8;
#ifdef __SSSE3__
        if (groups) --groups;
        __m128i previous, current, factors;
        if (bpp == 14)
        {
            previous = _mm_setr_epi8(-1,-1,0,1,2,3,4,5,6,7,8,9,10,11,12,13);
            current = _mm_setr_epi8(0,1,2,3,4,5,6,7,8,9,10,11,12,13,-1,-1);
            factors = _mm_setr_epi16(16384,4096,1024,256,64,16,4,1);
        }
        else if (bpp == 12)
        {
            previous = _mm_setr_epi8(-1,-1,0,1,2,3,4,5,4,5,6,7,8,9,10,11);
            current = _mm_setr_epi8(0,1,2,3,4,5,-1,-1,6,7,8,9,10,11,-1,-1);
            factors = _mm_setr_epi16(4096,256,16,1,4096,256,16,1);
        }
        else
        {
            previous = _mm_setr_epi8(-1,-1,0,1,0,1,2,3,4,5,4,5,6,7,8,9);
            current = _mm_setr_epi8(0,1,2,3,2,3,4,5,6,7,6,7,8,9,-1,-1);
            factors = _mm_setr_epi16(1024,16,16384,256,4,4096,64,1);
        }
        const __m128i mask = _mm_set1_epi16((1u << bpp) - 1);
#endif
        #pragma omp parallel for schedule(static)
        for (uint32_t group = 0; group < groups; ++group)
        {
            const uint16_t *words = input + group * (bpp / 2);
            uint16_t *samples = output + group * 8;
#ifdef __SSSE3__
            __m128i packed = _mm_loadu_si128((const __m128i *)words);
            __m128i upper = _mm_mullo_epi16(_mm_shuffle_epi8(packed, previous), factors);
            __m128i lower = _mm_mulhi_epu16(_mm_shuffle_epi8(packed, current), factors);
            _mm_storeu_si128((__m128i *)samples, _mm_and_si128(_mm_or_si128(upper, lower), mask));
#else
            if (bpp == 14)
            {
                samples[0] = words[0] >> 2;
                samples[1] = ((words[0] & 3) << 12) | (words[1] >> 4);
                samples[2] = ((words[1] & 15) << 10) | (words[2] >> 6);
                samples[3] = ((words[2] & 63) << 8) | (words[3] >> 8);
                samples[4] = ((words[3] & 255) << 6) | (words[4] >> 10);
                samples[5] = ((words[4] & 1023) << 4) | (words[5] >> 12);
                samples[6] = ((words[5] & 4095) << 2) | (words[6] >> 14);
                samples[7] = words[6] & 16383;
            }
            else if (bpp == 12)
            {
                for (int half = 0; half < 2; ++half, words += 3, samples += 4)
                {
                    samples[0] = words[0] >> 4;
                    samples[1] = ((words[0] & 15) << 8) | (words[1] >> 8);
                    samples[2] = ((words[1] & 255) << 4) | (words[2] >> 12);
                    samples[3] = words[2] & 4095;
                }
            }
            else
            {
                samples[0] = words[0] >> 6;
                samples[1] = ((words[0] & 63) << 4) | (words[1] >> 12);
                samples[2] = (words[1] >> 2) & 1023;
                samples[3] = ((words[1] & 3) << 8) | (words[2] >> 8);
                samples[4] = ((words[2] & 255) << 2) | (words[3] >> 14);
                samples[5] = (words[3] >> 4) & 1023;
                samples[6] = ((words[3] & 15) << 6) | (words[4] >> 10);
                samples[7] = words[4] & 1023;
            }
#endif
        }
        done = groups * 8;
    }
    for (uint32_t index = done; index < pixels; ++index)
        output[index] = unpack_sample(input, (uint64_t)index * bpp, bpp);
}

/* pack bits to 16 bit little endian and convert to big endian (raw payload DNG spec)
   output_buffer - the buffer where the result will be written
   input_buffer - a buffer containing the unpacked imaged data
   width - image width
   height - image height
   bpp - raw data bits per pixel 
*/
void dng_pack_image_bits(uint16_t * output_buffer, uint16_t * input_buffer, int width, int height, uint32_t bpp, int big_endian)
{
    uint32_t pixel_count = (uint32_t)width * height;
    if (pixel_count == 0) return;

    if (bpp == 14)
    {
        uint32_t blocks = pixel_count / 8;
        uint32_t rem = pixel_count % 8;
        const uint16_t * in = input_buffer;
        uint16_t * out = output_buffer;

        for (uint32_t b = 0; b < blocks; b++)
        {
            uint32_t p0 = in[0], p1 = in[1], p2 = in[2], p3 = in[3];
            uint32_t p4 = in[4], p5 = in[5], p6 = in[6], p7 = in[7];

            uint16_t w0 = (uint16_t)((p0 << 2) | (p1 >> 12));
            uint16_t w1 = (uint16_t)((p1 << 4) | (p2 >> 10));
            uint16_t w2 = (uint16_t)((p2 << 6) | (p3 >> 8));
            uint16_t w3 = (uint16_t)((p3 << 8) | (p4 >> 6));
            uint16_t w4 = (uint16_t)((p4 << 10) | (p5 >> 4));
            uint16_t w5 = (uint16_t)((p5 << 12) | (p6 >> 2));
            uint16_t w6 = (uint16_t)((p6 << 14) | p7);

            if (big_endian) {
                out[0] = ROL16(w0, 8);
                out[1] = ROL16(w1, 8);
                out[2] = ROL16(w2, 8);
                out[3] = ROL16(w3, 8);
                out[4] = ROL16(w4, 8);
                out[5] = ROL16(w5, 8);
                out[6] = ROL16(w6, 8);
            } else {
                out[0] = w0; out[1] = w1; out[2] = w2; out[3] = w3;
                out[4] = w4; out[5] = w5; out[6] = w6;
            }
            in += 8;
            out += 7;
        }

        if (rem == 0) return;
        input_buffer = (uint16_t *)in;
        output_buffer = out;
        pixel_count = rem;
    }
    else if (bpp == 12)
    {
        uint32_t blocks = pixel_count / 4;
        uint32_t rem = pixel_count % 4;
        const uint16_t * in = input_buffer;
        uint16_t * out = output_buffer;

        for (uint32_t b = 0; b < blocks; b++)
        {
            uint32_t p0 = in[0], p1 = in[1], p2 = in[2], p3 = in[3];

            uint16_t w0 = (uint16_t)((p0 << 4) | (p1 >> 8));
            uint16_t w1 = (uint16_t)((p1 << 8) | (p2 >> 4));
            uint16_t w2 = (uint16_t)((p2 << 12) | p3);

            if (big_endian) {
                out[0] = ROL16(w0, 8);
                out[1] = ROL16(w1, 8);
                out[2] = ROL16(w2, 8);
            } else {
                out[0] = w0; out[1] = w1; out[2] = w2;
            }
            in += 4;
            out += 3;
        }

        if (rem == 0) return;
        input_buffer = (uint16_t *)in;
        output_buffer = out;
        pixel_count = rem;
    }

    if (bpp == 10)
    {
        while (pixel_count >= 8)
        {
            const uint16_t *in = input_buffer;
            uint16_t words[5] = {
                (in[0] << 6) | (in[1] >> 4),
                (in[1] << 12) | (in[2] << 2) | (in[3] >> 8),
                (in[3] << 8) | (in[4] >> 2),
                (in[4] << 14) | (in[5] << 4) | (in[6] >> 6),
                (in[6] << 10) | in[7]
            };
            for (int word = 0; word < 5; ++word)
                output_buffer[word] = big_endian ? ROL16(words[word], 8) : words[word];
            input_buffer += 8;
            output_buffer += 5;
            pixel_count -= 8;
        }
    }
    if (!bpp || bpp > 16) return;
    uint32_t pending = 0, bits = 0;
    for (uint32_t index = 0; index < pixel_count; ++index)
    {
        pending = (pending << bpp) | input_buffer[index];
        bits += bpp;
        if (bits >= 16)
        {
            bits -= 16;
            uint16_t word = pending >> bits;
            *output_buffer++ = big_endian && bpp != 16 ? ROL16(word, 8) : word;
        }
    }
    if (bits)
    {
        uint16_t word = pending << (16 - bits);
        *output_buffer = big_endian ? ROL16(word, 8) : word;
    }
}

/* decompress LJ92 image to output_buffer */
int dng_decompress_image(uint16_t * output_buffer, uint16_t * input_buffer, size_t input_buffer_size, int width, int height, uint32_t bpp)
{
    int columns, rows, depth, components;
    lj92 decoder_object;

    if (!output_buffer || !input_buffer || !bpp || bpp > 16 || width <= 0 || height <= 0 ||
        width > INT_MAX / height || input_buffer_size > INT_MAX) return LJ92_ERROR_CORRUPT;
    int ret = lj92_open(&decoder_object, (uint8_t*)input_buffer, (int)input_buffer_size, &columns, &rows, &depth, &components);
    if(ret != LJ92_ERROR_NONE)
    {
#ifndef STDOUT_SILENT
        printf("LJ92 decoder: Failed with error code (%d)\n", ret);
#endif
        memset(output_buffer, 0, width * height * sizeof(uint16_t));
        return ret;
    }

    if (columns <= 0 || rows <= 0 || components <= 0 || depth <= 0 || depth > 16 ||
        (uint64_t)columns * rows * components != (uint64_t)width * height)
        ret = LJ92_ERROR_CORRUPT;
    else
        ret = lj92_decode(decoder_object, output_buffer, width * height, 0, NULL, 0);
    if(ret != LJ92_ERROR_NONE)
    {
#ifndef STDOUT_SILENT
        printf("LJ92 decoder: Failed with error code (%d)\n", ret);
#endif
        memset(output_buffer, 0, width * height * sizeof(uint16_t));
    }

    lj92_close(decoder_object);
    return ret;
}

/* compress input_buffer to LJ92 image */
int dng_compress_image(uint16_t * output_buffer, uint16_t * input_buffer, size_t * output_buffer_size, int width, int height, uint32_t bpp)
{
    if (output_buffer_size != NULL)
        *output_buffer_size = 0;
    if (!output_buffer || !input_buffer || !output_buffer_size || !bpp || bpp > 16 ||
        width <= 0 || height <= 0 || height % 2 || width > INT_MAX / 2 / height)
        return LJ92_ERROR_ENCODER;
    int length = 0;
    int ret = lj92_encode_into(input_buffer, width * 2, height / 2, (int)bpp, width * height, 0, NULL, 0,
                               (uint8_t *)output_buffer, width * height * 2, &length);
    if(ret == LJ92_ERROR_NONE)
    {
        *output_buffer_size = (size_t)length;
#ifndef STDOUT_SILENT
        size_t input_buffer_size = width * height * 2;
        printf("LJ92 encoder: "FMT_SIZE" -> "FMT_SIZE" (%2.2f%% ratio)\n", *output_buffer_size, input_buffer_size, ((float)*output_buffer_size * 100.0f) / (float)input_buffer_size);
#endif
    }
    else
    {
        *output_buffer_size = width * height * sizeof(uint16_t);
        memset(output_buffer, 0, *output_buffer_size);
#ifndef STDOUT_SILENT
        printf("LJ92 encoder: failed with error code (%d)\n", ret);
#endif
    }

    return ret;
}

/* changes endianness of the 16 bit buffer values
   DNG spec: 10/12/14bit raw should be big endian, 8/16/32bit raw can be little endian
   input_buffer - pointer to the buffer
   buf_size - the size of the buffer in bytes
*/
static void dng_reverse_byte_order(uint16_t * input_buffer, size_t buf_size)
{
    uint32_t index_max = buf_size / 2;

    #pragma omp parallel for
    for (uint32_t index = 0; index < index_max; index++)
    {
        input_buffer[index] = ROL16(input_buffer[index], 8);
    }
}

/* build whole DNG frame (header + image), process image if needed and put to the dng struct ready to save */
static int dng_get_frame(mlvObject_t *mlv_data, dngObject_t *dng_data, uint32_t frame_index, const char *prop_filename)
{
    if (!dng_data || frame_index >= mlv_data->frames || isMlvJpeg2000(mlv_data)) return -1;
    const frame_index_t *frame = &mlv_data->video_index[frame_index];
    if (frame->chunk_num >= mlv_data->filenum) return -1;
    const int width = mlv_data->RAWI.xRes;
    const int height = mlv_data->RAWI.yRes;
    const int depth = mlv_data->RAWI.raw_info.bits_per_pixel;
    const int mcraw = isMcrawLoaded(mlv_data);
    const int compressed = dng_data->raw_input_state == COMPRESSED_RAW;
    const int output = dng_data->raw_output_state;
    const size_t packed_size = ((uint64_t)width * height * depth + 7) / 8;
    size_t stored_size = compressed ? frame->frame_size : packed_size;
    uint64_t offset = frame->frame_offset;
    if (mcraw)
    {
        mr_item_t item = {0};
        if (!dng_read_at(mlv_data, frame->chunk_num, frame->block_offset, &item, sizeof(item)) ||
            item.type != BUFFER || !item.size || offset > mlv_data->mcraw_data_end ||
            item.size > mlv_data->mcraw_data_end - offset) return -1;
        stored_size = item.size;
    }
    else if (stored_size > frame->frame_size) return -1;

    if (stored_size > dng_data->image_capacity)
    {
        void *buffer = realloc(dng_data->image_buf, stored_size);
        if (!buffer) return -1;
        dng_data->image_buf = buffer;
        dng_data->image_capacity = stored_size;
    }
    if (!dng_read_at(mlv_data, frame->chunk_num, offset, dng_data->image_buf, stored_size)) return -1;
    if (!mcraw && (output == COMPRESSED_ORIG || output == UNCOMPRESSED_ORIG))
    {
        if (output == UNCOMPRESSED_ORIG) dng_reverse_byte_order(dng_data->image_buf, stored_size);
        dng_data->image_size = stored_size;
    }
    else
    {
        uint16_t *unpacked = dng_data->image_buf_unpacked;
        if (mcraw)
        {
            if (mr_decode_video_frame((uint8_t *)unpacked, (uint8_t *)dng_data->image_buf, stored_size,
                                      width, height, mlv_data->compression_type) != (size_t)width * height) return -1;
        }
        else if (compressed)
        {
            int result = dng_decompress_image(unpacked, dng_data->image_buf, stored_size, width, height, depth);
            if (result != LJ92_ERROR_NONE) return result;
        }
        else dng_unpack_image_bits(unpacked, dng_data->image_buf, width, height, depth);

        applyLLRawProcObject(mlv_data, unpacked, dng_data->image_size_unpacked);
        const int dual_iso = !mcraw && llrpHQDualIso(mlv_data);
        if (output == COMPRESSED_RAW || output == COMPRESSED_ORIG)
        {
            if (height % 2 || dng_data->image_capacity > INT_MAX) return -1;
            int length = 0;
            int result = lj92_encode_into(unpacked, width * 2, height / 2, dual_iso ? 16 : depth,
                                          width * height, 0, NULL, 0, (uint8_t *)dng_data->image_buf,
                                          (int)dng_data->image_capacity, &length);
            if (result != LJ92_ERROR_NONE || length <= 0) return -1;
            dng_data->image_size = (size_t)length;
        }
        else if (dual_iso)
        {
            dng_data->image_size = dng_data->image_size_unpacked;
            memcpy(dng_data->image_buf, unpacked, dng_data->image_size);
        }
        else
        {
            dng_data->image_size = mcraw ? dng_data->image_size_unpacked : packed_size;
            dng_pack_image_bits(dng_data->image_buf, unpacked, width, height, depth, 1);
            if (mcraw) memset((uint8_t *)dng_data->image_buf + packed_size, 0, dng_data->image_size - packed_size);
        }
    }
    dng_fill_header(mlv_data, dng_data, frame_index, prop_filename);
    return 0;
}

/* init DNG data struct */
dngObject_t * initDngObject(mlvObject_t * mlv_data, int raw_state, double fps, int32_t par[4])
{
    size_t pixels = (size_t)mlv_data->RAWI.xRes * mlv_data->RAWI.yRes;
    if (!pixels || pixels > INT_MAX / 2 || getMlvBitdepth(mlv_data) <= 0 || getMlvBitdepth(mlv_data) > 16 ||
        isMlvJpeg2000(mlv_data)) return NULL;
    dngObject_t * dng_data = calloc(1, sizeof(dngObject_t));
    if (!dng_data) return NULL;

    dng_data->fps_float = fps;
    memcpy(dng_data->par, par, sizeof(int32_t) * 4);

    dng_data->raw_input_state = (mlv_data->MLVI.videoClass & MLV_VIDEO_CLASS_FLAG_LJ92) ? COMPRESSED_RAW : UNCOMPRESSED_RAW;
    dng_data->raw_output_state = (dng_data->raw_input_state && (raw_state == 2)) ? COMPRESSED_ORIG : raw_state;

    dng_data->header_size = HEADER_SIZE;
    dng_data->header_buf = malloc(dng_data->header_size);

    dng_data->image_size = pixels * sizeof(uint16_t);
    dng_data->image_capacity = raw_state == COMPRESSED_RAW ? pixels * 3 + 200 : dng_data->image_size;
    dng_data->image_buf = malloc(dng_data->image_capacity);
    dng_data->image_size_unpacked = dng_data->image_size;
    int unpack = raw_state < UNCOMPRESSED_ORIG || (isMcrawLoaded(mlv_data));
    if (unpack) dng_data->image_buf_unpacked = malloc(dng_data->image_size_unpacked);
    if (!dng_data->header_buf || !dng_data->image_buf || (unpack && !dng_data->image_buf_unpacked))
    {
        freeDngObject(dng_data);
        return NULL;
    }

    return dng_data;
}

/* save DNG file */
int saveDngFrame(mlvObject_t * mlv_data, dngObject_t * dng_data, uint32_t frame_index, char * dng_filename, const char *prop_filename)
{
    if (dng_path_is_input(mlv_data, dng_filename)) return 1;
    if (dng_get_frame(mlv_data, dng_data, frame_index, prop_filename)) return 1;
    output_part_t parts[] = {
        { dng_data->header_buf, dng_data->header_size },
        { dng_data->image_buf, dng_data->image_size }
    };
    if (write_atomic_output(dng_filename, parts, 2)) return 1;
#ifndef STDOUT_SILENT
    if (!frame_index)
    {
        switch (dng_data->raw_output_state)
        {
            case UNCOMPRESSED_RAW:
                printf("\nWriting uncompressed frames...\n");
                break;
            case COMPRESSED_RAW:
                printf("\nWriting losless frames...\n");
                break;
            case UNCOMPRESSED_ORIG:
                printf("\nPassing through original uncompressed raw...\n");
                break;
            case COMPRESSED_ORIG:
                printf("\nPassing through original lossless raw...\n");
                break;
        }
    }
    printf("Current frame '%s' (frames saved: %u)\n", dng_filename, frame_index + 1);
#endif
    return 0;
}

/* free all buffers used for DNG creation */
void freeDngObject(dngObject_t * dng_data)
{
    if (!dng_data) return;
    if(dng_data->header_buf) free(dng_data->header_buf);
    if(dng_data->image_buf) free(dng_data->image_buf);
    if(dng_data->image_buf_unpacked) free(dng_data->image_buf_unpacked);
    free(dng_data);
}
