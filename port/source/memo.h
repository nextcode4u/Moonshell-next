#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum { MEMO_W = 256, MEMO_H = 192, MEMO_NAME = 48 };
typedef struct {
    uint16_t pixels[MEMO_H][MEMO_W];
    bool dirty;
} MemoPage;

void memo_blank(MemoPage *page);
bool memo_read(MemoPage *page, FILE *file);
bool memo_empty(const MemoPage *page);
bool memo_write(const MemoPage *page, FILE *file);
bool memo_save(const MemoPage *page, const char *timestamp, char name[MEMO_NAME]);
void memo_stroke(MemoPage *page, uint16_t *screen, int x, int y, int end_x, int end_y,
                 uint16_t color, int radius);

// Four subpixels per pixel, packed two pixels to a byte for one pen-down gesture.
typedef struct {
    uint8_t coverage[MEMO_W * MEMO_H / 2];
    uint16_t ink;
    bool thick;
} MemoBrush;
void memo_begin(MemoBrush *brush, uint16_t ink, bool thick);
void memo_drag(MemoBrush *brush, const MemoPage *base, MemoPage *page, uint16_t *screen, int x,
               int y, int end_x, int end_y);
