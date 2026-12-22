#import "Cocoa/Cocoa.h"
#import <AVFoundation/AVFoundation.h>

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>

#include "avencoder.h"
#include "avf_lib.h"

/* Encode a video using AVFoundation */
AVEncoder_t * initAVEncoder(int width, int height, int codec, int colourSpace, double fps)
{
    if (width <= 0 || height <= 0 || !isfinite(fps) || fps <= 0.0 || fps > INT32_MAX / 10000.0)
        return NULL;

    const size_t pixels = (size_t)width * (size_t)height;
    if (pixels > (SIZE_MAX - 1) / 4 || pixels * 4 + 1 > SIZE_MAX / sizeof(uint16_t))
        return NULL;

    AVEncoder_t * encoder = (AVEncoder_t *)calloc( sizeof(AVEncoder_t), 1 );
    if (encoder == NULL)
        return NULL;

    encoder->fps = fps;
    encoder->width = width;
    encoder->height = height;
    encoder->size = CGSizeMake(width, height);
    encoder->encode_buffer = calloc(pixels * 4 + 1, sizeof(uint16_t)); /* RGBA64 */
    if (encoder->encode_buffer == NULL) {
        free(encoder);
        return NULL;
    }

    switch (codec)
    {
#if MAC_OS_X_VERSION_MIN_REQUIRED < 101300
        case AVF_CODEC_PRORES_422:
            encoder->codec = AVVideoCodecAppleProRes422;
            break;
        case AVF_CODEC_PRORES_4444:
            encoder->codec = AVVideoCodecAppleProRes4444;
            break;
        case AVF_CODEC_H264:
            encoder->codec = AVVideoCodecH264;
            break;
/*#if MAC_OS_X_VERSION_MIN_REQUIRED >= 101300
        case AVF_CODEC_HEVC:
            encoder->codec = AVVideoCodecHEVC;
            break;
#endif*/
        default:
            encoder->codec = AVVideoCodecAppleProRes422;
            break;
#else
        case AVF_CODEC_PRORES_422:
            encoder->codec = AVVideoCodecTypeAppleProRes422;
            break;
        case AVF_CODEC_PRORES_422_PROXY:
            encoder->codec = AVVideoCodecTypeAppleProRes422Proxy;
            break;
        case AVF_CODEC_PRORES_422_LT:
            encoder->codec = AVVideoCodecTypeAppleProRes422LT;
            break;
        case AVF_CODEC_PRORES_422_HQ:
            encoder->codec = AVVideoCodecTypeAppleProRes422HQ;
            break;
        case AVF_CODEC_PRORES_4444:
            encoder->codec = AVVideoCodecTypeAppleProRes4444;
            break;
        case AVF_CODEC_H264:
            encoder->codec = AVVideoCodecTypeH264;
            break;
        case AVF_CODEC_HEVC:
            encoder->codec = AVVideoCodecHEVC;
            break;
        default:
            encoder->codec = AVVideoCodecTypeAppleProRes422;
            break;
#endif
    }

    CFStringRef colour_space_name;
    switch (colourSpace)
    {
        case AVF_COLOURSPACE_SRGB:
            colour_space_name = kCGColorSpaceSRGB;
            break;
        case AVF_COLOURSPACE_ADOBE_RGB:
            colour_space_name = kCGColorSpaceAdobeRGB1998;
            break;
#if MAC_OS_X_VERSION_MIN_REQUIRED >= 101100
        case AVF_COLOURSPACE_DCIP3:
            colour_space_name = kCGColorSpaceDCIP3;
            break;
        case AVF_COLOURSPACE_REC_709:
            colour_space_name = kCGColorSpaceITUR_709;
            break;
        case AVF_COLOURSPACE_REC_2020:
            colour_space_name = kCGColorSpaceITUR_2020;
            break;
#endif
        default:
            colour_space_name = kCGColorSpaceSRGB;
            break;
    }
    encoder->colour_space = CGColorSpaceCreateWithName(colour_space_name);
    if (encoder->colour_space != NULL)
        encoder->colour_profile_data = CGColorSpaceCopyICCProfile(encoder->colour_space);

    return encoder;
}

int freeAVEncoder(AVEncoder_t * encoder)
{
    if (encoder == NULL)
        return 0;

    // Wait for encoding completed
    while(encoder->video_writer != nil && encoder->video_writer.status == AVAssetWriterStatusWriting){
      [NSThread sleepForTimeInterval:0.1];
    }

    const int completed = encoder->video_writer != nil && encoder->video_writer.status == AVAssetWriterStatusCompleted;
    [encoder->adaptor release];
    [encoder->video_writer_input release];
    [encoder->video_writer release];
    if (encoder->colour_space != NULL)
        CGColorSpaceRelease(encoder->colour_space);
    if (encoder->colour_profile_data != NULL)
        CFRelease(encoder->colour_profile_data);
    free(encoder->encode_buffer);
    free(encoder);
    return completed;
}

int beginWritingVideoFile(AVEncoder_t * encoder, const char * path)
{
    if (encoder == NULL || encoder->currently_writing || path == NULL || path[0] == '\0')
        return 0;

    NSError *error = nil;
    NSString *pathString = [NSString stringWithUTF8String:path];
    if (pathString == nil)
        return 0;

    NSURL * outURL = [NSURL fileURLWithPath:pathString];
    if (outURL == nil)
        return 0;

#ifndef STDOUT_SILENT
    NSLog(@"%@", outURL.path);
#endif

    CGSize imageSize = CGSizeMake(encoder->width, encoder->height);
    
    AVAssetWriter *videoWriter = [ [AVAssetWriter alloc] initWithURL: outURL
                                             fileType:AVFileTypeQuickTimeMovie
                                               error:&error ];
    if (videoWriter == nil) {
        if (error != nil) NSLog(@"Could not create AVAssetWriter: %@", error);
        return 0;
    }
    
    NSDictionary * videoSettings = [ NSDictionary dictionaryWithObjectsAndKeys:
                                     encoder->codec, AVVideoCodecKey,
                                     [NSNumber numberWithInt:imageSize.width], AVVideoWidthKey,
                                     [NSNumber numberWithInt:imageSize.height], AVVideoHeightKey,
                                     nil ];
    
    AVAssetWriterInput *videoWriterInput = [ AVAssetWriterInput
                                             assetWriterInputWithMediaType:AVMediaTypeVideo
                                             outputSettings:videoSettings];
    if (videoWriterInput == nil || ![videoWriter canAddInput:videoWriterInput]) {
        [videoWriter release];
        return 0;
    }

    AVAssetWriterInputPixelBufferAdaptor *adaptor = [ AVAssetWriterInputPixelBufferAdaptor
                                                      assetWriterInputPixelBufferAdaptorWithAssetWriterInput:videoWriterInput
                                                      sourcePixelBufferAttributes:nil];
    if (adaptor == nil) {
        [videoWriter release];
        return 0;
    }

    videoWriterInput.expectsMediaDataInRealTime = NO;
    [videoWriter addInput:videoWriterInput];

    if (![videoWriter startWriting]) {
        if (videoWriter.error != nil) NSLog(@"Could not start AVAssetWriter: %@", videoWriter.error);
        [videoWriter release];
        return 0;
    }
    [videoWriter startSessionAtSourceTime:kCMTimeZero];

    encoder->video_writer = videoWriter;
    encoder->video_writer_input = [videoWriterInput retain];
    encoder->adaptor = [adaptor retain];
    encoder->currently_writing = 1;
    return 1;
}

/* Append a frame in 16 bit */
int addFrameToVideoFile(AVEncoder_t * encoder, uint16_t * frame)
{
    if (encoder == NULL || frame == NULL || !encoder->currently_writing || encoder->adaptor == nil ||
        encoder->video_writer == nil || encoder->video_writer.status != AVAssetWriterStatusWriting ||
        encoder->frames_encoded == INT_MAX)
        return 0;

    CVPixelBufferRef buffer = NULL;

    /* Copy it to 'encode' buffer in ARGB64 format */
    uint8_t * original = (uint8_t *)frame;
    uint8_t * newframe = (uint8_t *)encoder->encode_buffer;
    int pixels = encoder->width * encoder->height;

    for (int i = 0; i < pixels; ++i, newframe+=8, original+=6)
    { /* Byteswap needed too!!!! WTF */
        /* Red */
        newframe[0] = original[1];
        newframe[1] = original[0];
        /* Green */
        newframe[2] = original[3];
        newframe[3] = original[2];
        /* Blue */
        newframe[4] = original[5];
        newframe[5] = original[4];
        /* Alpha */
        newframe[6] = (uint8_t)0xFF;
        newframe[7] = (uint8_t)0xFF;
    }

    /* Now arrange it as argb64 */
    CVReturn success = CVPixelBufferCreateWithBytes( kCFAllocatorDefault,
                                                     encoder->width,
                                                     encoder->height,
                                                     kCVPixelFormatType_64ARGB,
                                                     encoder->encode_buffer,
                                                     sizeof(uint16_t) * encoder->width * 4,
                                                     NULL,
                                                     NULL,
                                                     NULL,
                                                     &buffer );

    if (success != kCVReturnSuccess || buffer == NULL) {
        NSLog(@"Failed to create pixel buffer.");
        return 0;
    }
    if (encoder->colour_profile_data != NULL) {
        NSDictionary * colour_attachment = @{(id)kCVImageBufferICCProfileKey : (id)encoder->colour_profile_data};
        CVBufferSetAttachments(buffer, (CFDictionaryRef)colour_attachment, kCVAttachmentMode_ShouldPropagate);
    }
    
    BOOL append_ok = NO;
    int j = 0;
    while (!append_ok && j < 500) {
        if (encoder->adaptor.assetWriterInput.readyForMoreMediaData)  {
#ifndef STDOUT_SILENT
            NSLog(@"Processing video frame %d",encoder->frames_encoded);
#endif

            CMTime frameTime = CMTimeMake((int64_t)encoder->frames_encoded * 10000,
                                          (int32_t)(encoder->fps * 10000.0));
            append_ok = [encoder->adaptor appendPixelBuffer:buffer withPresentationTime:frameTime];
            if(!append_ok){
                NSError * error = encoder->video_writer.error;
                if(error!=nil) {
                    NSLog(@"Unresolved error %@,%@.", error, [error userInfo]);
                }
                if (encoder->video_writer.status == AVAssetWriterStatusFailed ||
                    encoder->video_writer.status == AVAssetWriterStatusCancelled) {
                    break;
                }
                [NSThread sleepForTimeInterval:0.01];
            }
        }
        else {
            [NSThread sleepForTimeInterval:0.02];
        }
        j++;
    }
    if (!append_ok) {
        printf("error appending image %d times %d\n, with error.", encoder->frames_encoded, j);
    }
    CVBufferRelease(buffer);
    if (append_ok)
        encoder->frames_encoded++;
    return append_ok ? 1 : 0;
}

/* Append a frame in 8 bit */
int addFrameToVideoFile8bit(AVEncoder_t * encoder, uint8_t * frame)
{
    if (encoder == NULL || frame == NULL || !encoder->currently_writing || encoder->adaptor == nil ||
        encoder->video_writer == nil || encoder->video_writer.status != AVAssetWriterStatusWriting ||
        encoder->frames_encoded == INT_MAX)
        return 0;

    CVPixelBufferRef buffer = NULL;

    CVReturn success = CVPixelBufferCreateWithBytes( kCFAllocatorDefault,
                                                     encoder->width,
                                                     encoder->height,
                                                     kCVPixelFormatType_24RGB,
                                                     frame,
                                                     sizeof(uint8_t) * encoder->width * 3,
                                                     NULL,
                                                     NULL,
                                                     NULL,
                                                     &buffer );
    if (success != kCVReturnSuccess || buffer == NULL) {
        NSLog(@"Failed to create pixel buffer.");
        return 0;
    }
    if (encoder->colour_profile_data != NULL) {
        NSDictionary * colour_attachment = @{(id)kCVImageBufferICCProfileKey : (id)encoder->colour_profile_data};
        CVBufferSetAttachments(buffer, (CFDictionaryRef)colour_attachment, kCVAttachmentMode_ShouldPropagate);
    }

    BOOL append_ok = NO;
    int j = 0;
    while (!append_ok && j < 500) {
        if (encoder->adaptor.assetWriterInput.readyForMoreMediaData)  {
#ifndef STDOUT_SILENT
            NSLog(@"Processing video frame %d",encoder->frames_encoded);
#endif

            CMTime frameTime = CMTimeMake((int64_t)encoder->frames_encoded * 10000,
                                          (int32_t)(encoder->fps * 10000.0));
            append_ok = [encoder->adaptor appendPixelBuffer:buffer withPresentationTime:frameTime];
            if(!append_ok){
                NSError * error = encoder->video_writer.error;
                if(error!=nil) {
                    NSLog(@"Unresolved error %@,%@.", error, [error userInfo]);
                }
                if (encoder->video_writer.status == AVAssetWriterStatusFailed ||
                    encoder->video_writer.status == AVAssetWriterStatusCancelled) {
                    break;
                }
            }
        }
        else {
            [NSThread sleepForTimeInterval:0.02];
        }
        j++;
    }
    if (!append_ok) {
        printf("error appending image %d times %d\n, with error.", encoder->frames_encoded, j);
    }
    CVBufferRelease(buffer);
    if (append_ok)
        encoder->frames_encoded++;
    return append_ok ? 1 : 0;
}

void endWritingVideoFile(AVEncoder_t * encoder)
{
    if (encoder == NULL || !encoder->currently_writing || encoder->video_writer == nil ||
        encoder->video_writer_input == nil)
        return;

    [encoder->video_writer_input markAsFinished];
    [encoder->video_writer finishWritingWithCompletionHandler:^(){
#ifndef STDOUT_SILENT
        NSLog(@"Write Ended");
#endif
    }];

    encoder->currently_writing = 0;
}

void endWritingVideoFileWithAudio(AVEncoder_t * encoder, uint16_t * audioData, uint64_t audioDataSize)
{
    (void)audioData; //hide warning
    (void)audioDataSize; //hide warning
    endWritingVideoFile(encoder);
}
