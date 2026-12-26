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
    uint32_t rolling_code, observed_frame, observed_offset;
    bool (*poll)(void);
} DpgIndex;
bool dpg_find(FILE *file, DpgIndex *idx, uint32_t target, DpgPoint *out);
void dpg_observe(DpgIndex *idx, const unsigned char *data, unsigned bytes, uint32_t offset,
                 uint32_t frame);
