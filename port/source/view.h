#pragma once
#include <stdbool.h>
bool picture_expanded(void);
bool picture_open(const char *path, unsigned zoom);
void picture_close(void);
void picture_draw(unsigned zoom, int dx, int dy);

#include <stdint.h>
extern bool photo_preview;
bool picture_preview(const char *path, uint16_t *screen);

extern unsigned picture_count, picture_index;
bool picture_move(int step);
bool picture_wallpaper(unsigned layout, unsigned pastel);
void picture_overview(uint16_t *dst);
bool picture_locate(unsigned zoom, int x, int y, bool start);
void picture_controls(void);
void picture_reposition(unsigned zoom);
unsigned picture_percent(void);
int picture_width(void);
int picture_height(void);
