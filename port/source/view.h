#pragma once
#include <stdbool.h>
bool picture_open(const char *path);
void picture_close(void);
void picture_draw(bool zoom, int dx, int dy);

#include <stdint.h>
extern bool photo_preview;
bool picture_preview(const char *path, uint16_t *screen);
