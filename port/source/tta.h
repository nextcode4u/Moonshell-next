#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
bool tta_open(FILE *f, unsigned *rate, unsigned *frames);
unsigned tta_read(int16_t *dst, unsigned frames);
bool tta_seek(unsigned sample);
void tta_close(void);
