#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t start, bytes, rate;
    unsigned channels, bits, stride;
    bool floating;
} Wave;

bool wave_open(FILE *file, Wave *out);
unsigned wave_read(FILE *file, const Wave *w, uint32_t frame, int16_t *dst, unsigned count);
bool wave_open_range(FILE *file, Wave *out, unsigned base, unsigned bound);
