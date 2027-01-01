#pragma once
#include "aac.h"
void avc_close(void);
bool avc_draw(FILE *file, const MovieSample *sample, uint16_t *screen, unsigned *pictures,
              unsigned *skipped);
