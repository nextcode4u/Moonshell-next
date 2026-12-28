#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "ipk.h"
uint8_t *gallery_open_page(FILE *file, unsigned page, int *width, int *height, IpkBody **body);
uint8_t *gallery_find(FILE *f, unsigned count, unsigned *index, int step, int *width, int *height,
                      IpkBody **body);
unsigned gallery_count(FILE *file);
uint8_t *gallery_page(FILE *file, unsigned page, int *width, int *height);
uint8_t *bmp_preview(FILE *file, int *width, int *height);
bool gallery_movie(FILE *f, uint16_t *small);
uint8_t *gallery_cover(FILE *file, int *width, int *height);
