#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// The caller owns the current file. The pair owns only the staged file.
bool flac_begin(FILE *file, bool accurate, unsigned *rate, unsigned *frames);
bool flac_stage(const char *path, int id);
bool flac_jump(unsigned frame);
unsigned flac_continue(FILE **file, unsigned *position, unsigned *length, int *changed,
                       int16_t *dst, unsigned count);
void flac_end(void);
