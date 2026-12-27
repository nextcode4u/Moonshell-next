#pragma once
#include <stdint.h>

// Match the two legacy GME smoothing strengths. The previous left and
// right values are local to each decoded buffer, as in plug_gme.cpp.
static inline void game_filter(int16_t *samples, unsigned frames, unsigned mode)
{
    if (!frames || (mode != 1 && mode != 2))
        return;
    int l = samples[0], r = samples[1];
    for (unsigned i = 0; i < frames; i++) {
        if (mode == 1) {
            l = (l + 3 * samples[0]) / 4;
            r = (r + 3 * samples[1]) / 4;
        } else {
            l = (l + samples[0]) / 2;
            r = (r + samples[1]) / 2;
        }
        *samples++ = l;
        *samples++ = r;
    }
}
