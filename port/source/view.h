#pragma once
#include <stdbool.h>
bool picture_expanded(void);
bool picture_open(const char *path);
void picture_close(void);
const unsigned short *picture_frame(void);
void picture_draw(unsigned zoom, int dx, int dy);

#include <stdint.h>
extern bool photo_preview;
bool picture_preview(const char *path, uint16_t *screen);

extern unsigned picture_count, picture_index;
bool picture_move(int step);
