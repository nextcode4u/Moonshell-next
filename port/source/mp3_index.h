#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint32_t samples, bytes;
    bool has_toc;
    uint8_t toc[100];
} Mp3Index;

bool mpeg_start(FILE *file, unsigned end, unsigned *start);
Mp3Index mp3_index(const uint8_t *frame, unsigned size, unsigned available);
unsigned mp3_offset(const Mp3Index *index, unsigned samples);
