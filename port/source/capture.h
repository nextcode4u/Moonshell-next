#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
typedef struct {
    const uint16_t *bitmap, *map, *tiles, *palette;
} CaptureLayer;
bool capture_write(FILE *out, const CaptureLayer layers[2]);
