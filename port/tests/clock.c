#include "../source/dpg_clock.h"
#include <assert.h>
#include "../source/calendar.h"
#include <stdio.h>
int main(void)
{
    for (unsigned lag = 0; lag < 100; lag++) {
        unsigned shown = 0;
        for (unsigned frame = 0; frame < 120; frame++)
            shown += dpg_show(frame, lag);
        assert(shown == (lag == 0 ? 120 : lag <= 2 ? 60 : 30));
    }
    for (unsigned h = 0; h < 24; h++) {
        assert(clock_hour(h, false) == h);
        assert(clock_hour(h, true) == (h % 12 ? h % 12 : 12));
    }
    unsigned rates[] = {32000, 44100, 48000}, fps[] = {2560, 6144, 6400, 7672};
    for (unsigned r = 0; r < 3; r++) {
        unsigned rate = rates[r];
        for (unsigned buffer = 4096; buffer <= 8192; buffer *= 2) {
            unsigned delay = buffer * (rate > 32768 ? 2 : 1);
            for (unsigned j = 0; j < 4; j++) {
                unsigned prev = 0;
                for (unsigned t = 0; t <= 1800000; t += 10) {
                    unsigned samples = (uint64_t)t * rate / 1000;
                    unsigned ms = dpg_elapsed(samples + delay, rate, buffer, 0, 0);
                    unsigned frame = dpg_frame(ms, fps[j]);
                    assert(ms == t && frame >= prev &&
                           frame == (uint64_t)samples * fps[j] / (256 * rate));
                    prev = frame;
                }
            }
            assert(dpg_elapsed(10 * rate, rate, buffer, buffer, 0) == 10000);
            assert(dpg_elapsed(10 * rate, rate, buffer, 0, 10 * rate) == 10000);
        }
        unsigned skip;
        for (unsigned i = 0; i < 1800; i++) {
            unsigned offset = dpg_mp2_offset(i * rate, rate, 96000, &skip);
            if (rate == 44100)
                assert(!skip && offset == i * 12000);
            else {
                unsigned frame = 144 * 96000 / rate;
                assert(!(offset % frame) && (offset / frame) * 1152 + skip == i * rate &&
                       skip < 2304);
            }
        }
    }
    puts("PASS 30-minute DPG clocks, 24 rate and buffer combinations, buffer drain and MP2 seek "
         "offsets");
}
