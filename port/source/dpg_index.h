#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
typedef struct {
    uint32_t frame, offset;
} DpgPoint;
typedef struct {
    uint32_t start, size, table, entries;
    DpgPoint recent[64];
    unsigned slot;
} DpgIndex;
bool dpg_find(FILE *file, DpgIndex *idx, uint32_t target, DpgPoint *out);
