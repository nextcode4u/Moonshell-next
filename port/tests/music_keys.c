#include "../source/music_keys.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    for (int side = -1; side <= 1; side += 2) {
        int step = 0;
        MusicKeys keys = {0};
        for (int taps = 1; taps <= 3; taps++) {
            for (int i = 0; i < taps; i++) {
                assert(music_keys(&keys, i * 200, side, side, false, &step) == MUSIC_NONE);
                enum MusicAction expected = i < 2      ? MUSIC_NONE
                                            : side < 0 ? MUSIC_PAUSE
                                                       : MUSIC_BLANK;
                assert(music_keys(&keys, i * 200 + 80, 0, 0, false, &step) == expected);
                assert(step == side);
            }
            assert(music_keys(&keys, taps * 200 + 129, 0, 0, false, &step) == MUSIC_NONE);
            enum MusicAction expected = taps == 1   ? MUSIC_PAGE
                                        : taps == 2 ? MUSIC_TRACK
                                                    : MUSIC_NONE;
            assert(music_keys(&keys, taps * 200 + 130, 0, 0, false, &step) == expected);
            assert(taps == 3 || step == side);
        }
        assert(music_keys(&keys, 10, side, side, false, &step) == MUSIC_NONE);
        assert(music_keys(&keys, 409, 0, side, false, &step) == MUSIC_NONE);
        assert(music_keys(&keys, 410, 0, side, false, &step) == MUSIC_SEEK);
        assert(music_keys(&keys, 4000, 0, side, false, &step) == MUSIC_SEEK);
        assert(music_keys(&keys, 4001, 0, side, false, &step) == MUSIC_NONE);
        assert(music_keys(&keys, 4002, 0, 0, false, &step) == MUSIC_NONE);
        assert(music_keys(&keys, 5000, 0, 0, false, &step) == MUSIC_NONE);
        music_keys(&keys, 6000, side, side, false, &step);
        music_keys(&keys, 6010, 0, 0, false, &step);
        assert(music_keys(&keys, 6020, 0, 0, true, &step) == MUSIC_NONE);
        assert(music_keys(&keys, 6500, 0, 0, false, &step) == MUSIC_NONE);
    }
    puts("PASS shoulder taps, triple actions, seek throttling and cancellation");
}
