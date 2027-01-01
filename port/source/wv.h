#pragma once
#include <stdbool.h>
#include <stdint.h>
bool wv_open(const char *path, unsigned *hz, unsigned *frames);
unsigned wv_read(int16_t *dst, unsigned count, bool *error);
bool wv_seek(unsigned sample);
void wv_close(void);
