#pragma once
#include <stdint.h>
#include <stdio.h>
typedef struct {
    unsigned orientation, offset, bytes;
} Photo;
Photo photo_info(FILE *f);
unsigned photo_index(unsigned orientation, unsigned w, unsigned h, unsigned x, unsigned y);

// Lower-screen overview and the visible rectangle inside it, in screen pixels.
typedef struct {
    int x, y, w, h;
} PhotoRect;
PhotoRect photo_map(int w, int h);
PhotoRect photo_window(PhotoRect map, int w, int h, int left, int top);
int photo_offset(int point, int span, int size, int visible);

typedef struct {
    int x, y, left, top;
} PhotoGrip;
void photo_grab(PhotoGrip *grip, PhotoRect window, int x, int y, int left, int top);
int photo_drag_offset(int point, int origin, int initial, int span, int size, int visible);
