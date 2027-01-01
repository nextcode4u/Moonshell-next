#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    unsigned channels, frames, rate;
    int32_t plane[2][4096];
    int16_t pcm[8192];
    uint8_t packet[20000];
} Alac;
Alac *alac_new(const uint8_t *cookie);
unsigned alac_decode(Alac *s, unsigned size);
