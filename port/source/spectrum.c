#include "spectrum.h"
// Goertzel bins 1,2,3,4,5,6,8,10,12,15,18,22,27,33,41,51 of 128.
// Q14 coefficients and bounded input keep the recurrence in signed 32 bits.
void spectrum_update(Spectrum *s, bool paused)
{
    static const int16_t coeff[BANDS] = {32729, 32610, 32413, 32138, 31786, 31357, 30274,  28899,
                                         27246, 24279, 20788, 15447, 7962,  -1608, -14010, -26320};
    for (unsigned i = 0; i < BANDS; i++) {
        int x = 0, y = 0;
        if (!paused)
            for (unsigned j = 0; j < SPECTRUM_WINDOW; j++) {
                int input = s->samples[(s->write + j) % SPECTRUM_WINDOW];
                int v = input + (int)(((int64_t)coeff[i] * x) >> 14) - y;
                y = x;
                x = v;
            }
        int64_t energy = (int64_t)x * x + (int64_t)y * y - (((int64_t)coeff[i] * x * y) >> 14);
        unsigned h = 0;
        while (energy > 24 && h < 60) {
            h += 4;
            energy >>= 1;
        }
        if (s->heights[i] > h + 3)
            h = s->heights[i] - 3;
        s->heights[i] = h;
        if (s->peaks[i] < h)
            s->peaks[i] = h;
        else if (s->peaks[i])
            s->peaks[i]--;
    }
}
