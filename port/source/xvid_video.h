#pragma once
#include "launch.h"
bool xv_open(unsigned height);
void xv_close(void);
bool xv_frame(FILE *f, unsigned offset, unsigned n, uint16_t *screen);
