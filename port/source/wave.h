#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t start, bytes, rate;
    unsigned channels, bits, stride;
    bool floating, big, signed_byte;
} Wave;

bool pcm_extension(const char *ext);
bool wave_open(FILE *file, Wave *out);
unsigned wave_read(FILE *file, const Wave *w, uint32_t frame, int16_t *dst, unsigned count);
bool wave_open_range(FILE *file, Wave *out, unsigned base, unsigned bound);

typedef struct {
    Wave next;
    FILE *stream;
    int id, changed;
} WaveChain;
void wave_cancel(WaveChain *chain);
bool wave_prepare(WaveChain *chain, const char *path, unsigned rate, int id);
unsigned wave_continue(WaveChain *chain, FILE **file, Wave *wave, unsigned *position, int16_t *dst,
                       unsigned count);
