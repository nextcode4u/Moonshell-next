#include "../source/spectrum.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void)
{
    Spectrum s = {0};
    int16_t data[SPECTRUM_WINDOW * 2];
    for (int j = 0; j < SPECTRUM_WINDOW; j++)
        data[2 * j] = data[2 * j + 1] = (int16_t)(1200 * sin(j * 6.283185307 * 8 / SPECTRUM_WINDOW));
    spectrum_push(&s, data, 128);
    spectrum_update(&s, false);
    assert(!s.heights[6]);
    s.active = true;
    spectrum_push(&s, data, 128);
    spectrum_update(&s, false);
    assert(s.heights[6] > s.heights[5] && s.heights[6] > s.heights[7]);
    for (int j = 0; j < 80; j++)
        spectrum_update(&s, true);
    assert(!s.heights[6] && !s.peaks[6]);
    puts("PASS spectrum bin, opt-in sampling and paused peak decay");
}
