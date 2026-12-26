#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
bool wma_open(FILE *f, unsigned *rate, unsigned *frames);
unsigned wma_read(int16_t *dst, unsigned frames);
bool wma_seek(unsigned sample);
bool wma_error(void);
void wma_close(void);
