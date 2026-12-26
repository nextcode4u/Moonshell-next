#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
unsigned gallery_count(FILE *file);
uint8_t *gallery_page(FILE *file, unsigned page, int *width, int *height);
uint8_t *bmp_preview(FILE *file, int *width, int *height);
bool gallery_movie(FILE *f, uint16_t *small);
