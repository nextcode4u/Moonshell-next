#pragma once

#include "photo.h"
#include <stdbool.h>

// The browser owns a small, fixed set of row images. A miss is also cached.
enum { THUMB_SIDE = 32, THUMB_SLOTS = 12 };
typedef struct {
    int item;
    bool ready;
    uint16_t pixels[THUMB_SIDE * THUMB_SIDE];
} RowThumb;

void thumb_reset(void);
bool thumb_prepare(int index, const char *path);
void thumb_row(uint16_t *dst, int y, bool large, int index);
bool picture_preview(const char *path, uint16_t *screen, bool classic, int index);
unsigned char *photo_embedded(FILE *f, Photo info, int *w, int *h);
