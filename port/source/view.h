#pragma once
#include <stdbool.h>
bool picture_open(const char *path);
void picture_close(void);
void picture_draw(bool zoom, int dx, int dy);
