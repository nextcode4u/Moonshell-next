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

// Physical bottom screen. A corner action requires a matching release.
enum PhotoAction { PHOTO_NONE, PHOTO_PREV, PHOTO_NEXT, PHOTO_ZOOM, PHOTO_SETTINGS };
enum PhotoAction photo_corner(int x, int y);
unsigned photo_next_zoom(unsigned zoom);
PhotoRect photo_fit(int w, int h);
int photo_start(unsigned corner, int horizontal, int size, int visible);
