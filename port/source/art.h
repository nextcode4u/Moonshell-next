#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
typedef struct {
    char title[128], artist[128], album[128], genre[128];
    long offset;
    unsigned bytes;
    unsigned gain[2];
} TrackInfo;
void id3_scan(FILE *f, TrackInfo *info, bool read_cover);
bool art_show(const char *path, uint16_t *dst, TrackInfo *info, bool show_cover);
bool art_path(const char *track, const char *leaf, char *out, size_t capacity);

unsigned char *tags_read(const char *path, TrackInfo *info, bool cover);
