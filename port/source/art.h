#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
typedef struct {
    char title[128], artist[128], album[128], genre[128], album_artist[128];
    unsigned short year;
    long offset;
    unsigned bytes;
    unsigned gain[2];
    unsigned short disc, number;
} TrackInfo;
void id3_scan(FILE *f, TrackInfo *info, bool read_cover);
bool art_show(const char *path, uint16_t *dst, TrackInfo *info, bool show_cover);
bool art_path(const char *track, const char *leaf, char *out, size_t capacity);

unsigned char *tags_read(const char *path, TrackInfo *info, bool cover);

static inline unsigned tag_number(const unsigned char *s, unsigned n)
{
    unsigned v = 0;
    while (n-- && *s >= '0' && *s <= '9') {
        v = v * 10 + *s++ - '0';
        if (v > 65535)
            return 0;
    }
    return v;
}

bool art_tile(const char *path, uint16_t *dst, unsigned x, unsigned y);

enum { ALBUM_LABEL = 288 };
void album_label(const TrackInfo *tags, char out[ALBUM_LABEL]);
