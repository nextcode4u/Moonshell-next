#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
typedef struct {
    char title[128], artist[128];
    long offset;
    unsigned bytes;
} TrackInfo;
void id3_scan(FILE *f, TrackInfo *info, bool read_cover);
bool art_show(const char *path, uint16_t *dst, TrackInfo *info, bool show_cover);
