#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
bool id3_cover(FILE *f, long *start, unsigned *length);
bool art_show(const char *path, uint16_t *dst);
