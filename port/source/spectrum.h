#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { BANDS = 16, SPECTRUM_WINDOW = 128 };
typedef struct {
    int16_t samples[SPECTRUM_WINDOW];
    uint8_t heights[BANDS], peaks[BANDS];
    unsigned write;
    bool active;
} Spectrum;
static inline void spectrum_push(Spectrum *s, const int16_t *pcm, unsigned frames)
{
    if (!s->active)
        return;
    if (frames > SPECTRUM_WINDOW) {
        pcm += 2 * (frames - SPECTRUM_WINDOW);
        frames = SPECTRUM_WINDOW;
    }
    while (frames--) {
        s->samples[s->write] = (pcm[0] + pcm[1]) / 1024;
        pcm += 2;
        s->write = (s->write + 1) % SPECTRUM_WINDOW;
    }
}
void spectrum_update(Spectrum *s, bool paused);
