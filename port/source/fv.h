#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
enum { FV_RATE = 47605 };
bool fv_open(FILE *f);
void fv_close(void);
unsigned fv_length(void);
unsigned fv_audio(FILE *f, int16_t *dst, unsigned frames);
bool fv_draw(FILE *f, unsigned ms, uint16_t *screen, unsigned *pictures, unsigned *dropped);
bool fv_seek(FILE *f, unsigned second, unsigned *base);
bool fv_decode(const uint8_t *data, unsigned size, unsigned height, uint16_t *dst,
               const uint16_t *prev);
