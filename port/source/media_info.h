#pragma once
#include "art.h"
typedef struct {
    const char *container, *video, *audio, *advice;
    unsigned width, height, fps10, hz, channels;
    long bytes;
} MediaInfo;
bool media_probe(const char *path, MediaInfo *info);
bool mp4_probe(const char *path, MediaInfo *info, TrackInfo *tags);
