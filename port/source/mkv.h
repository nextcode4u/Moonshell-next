#pragma once
#include <stdbool.h>
extern bool mkv_cancelled;
#include "launch.h"
bool mkv_open(FILE *f);
void mkv_close(void);
unsigned mkv_rate(void);
unsigned mkv_length(void);
unsigned mkv_read(FILE *f, int16_t *dst, unsigned frames);
bool mkv_seek(unsigned frame);
bool mkv_draw(FILE *f, unsigned ms, uint16_t *screen, unsigned *pictures, unsigned *skipped);
