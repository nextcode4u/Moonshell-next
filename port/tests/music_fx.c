#include "../source/music_fx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned pos;
static unsigned stream(int16_t *dst, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        dst[i * 2] = (int16_t)pos;
        dst[i * 2 + 1] = (int16_t)~pos++;
    }
    return n;
}
int main(void)
{
    static Ahead r;
    unsigned sent = 0;
    int16_t buf[2048];
    for (unsigned i = 0; i < 1000; i++) {
        ahead_fill(&r, stream);
        unsigned got = ahead_read(&r, buf, i % 3 ? 997 : 417);
        for (unsigned j = 0; j < got; j++, sent++) {
            assert(buf[j * 2] == (int16_t)sent && buf[2 * j + 1] == (int16_t)~sent);
        }
        assert(pos - sent == r.used && r.used <= AHEAD_FRAMES);
    }
    for (unsigned p = 0; p <= 3; p++) {
        MusicFX fx = {0};
        for (unsigned i = 0; i < 1024; i++) {
            buf[2 * i] = i % 2 ? -32768 : 32767;
            buf[2 * i + 1] = 0;
        }
        music_process(&fx, buf, 1024, p, true, 8000);
        music_process(&fx, buf, 1024, 0, 2, 24000);
        for (unsigned j = 0; j < 116; j++) {
            assert(fx.trace[0][j] >= -5 && fx.trace[0][j] <= 5 && !fx.trace[1][j]);
        }
        assert(fx.peak[0] && !fx.peak[1]);
        if (!p)
            assert(buf[0] == 32767 && buf[2] == -32768);
        for (unsigned i = 0; i < 1024; i++)
            assert(!buf[2 * i + 1]);
    }
    LiveMix mix = {0};
    int16_t stereo[] = {-32768, 32767, 512, -1024};
    mix_pcm(&mix, stereo, 2, 8000);
    assert(stereo[0] == -32768 && stereo[1] == 32767);
    mix.mono = true;
    mix_pcm(&mix, stereo, 2, 8000);
    assert(stereo[2] == -256 && stereo[3] == -256);
    mix.mono = false;
    mix.balance = 8;
    mix_pcm(&mix, stereo, 2, 8000);
    assert(!stereo[2] && stereo[3] == -256);
    mix = (LiveMix){.band = {8, 8, 8}, .meter = true};
    stereo[0] = -32768;
    stereo[1] = 32767;
    mix_pcm(&mix, stereo, 1, 8000);
    assert(stereo[0] == -32768 && stereo[1] == 32767 && mix.peak[0]);
    mix = (LiveMix){.gain = 512};
    mix_pcm(&mix, stereo, 1, 32000);
    assert(stereo[0] == -16384 && stereo[1] == 16383);
    puts("PASS read-ahead wraparound, sample order, flat bypass, peaks and EQ channel isolation");
}
