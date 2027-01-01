#include "../source/wave.h"
#include <assert.h>
#include <string.h>

static void put(const char *name, unsigned first)
{
    FILE *file = fopen(name, "wb");
    unsigned char header[44] = {'R', 'I',  'F', 'F', 46, 0, 0,  0, 'W', 'A', 'V',  'E',  'f', 'm',
                                't', ' ',  16,  0,   0,  0, 1,  0, 1,   0,   0x80, 0x3e, 0,   0,
                                0,   0x7d, 0,   0,   2,  0, 16, 0, 'd', 'a', 't',  'a',  10};
    assert(file && fwrite(header, 1, 44, file) == 44);
    for (unsigned i = first; i < first + 5; i++) {
        fputc(i, file);
        fputc(0, file);
    }
    fclose(file);
}
int main(void)
{
    put("first.wav", 1);
    put("next.wav", 6);
    for (unsigned n = 1; n <= 11; n++) {
        WaveChain chain = {0};
        Wave wave;
        FILE *file = fopen("first.wav", "rb");
        assert(file && wave_open(file, &wave));
        assert(!wave_prepare(&chain, "next.wav", 32000, 2));
        assert(wave_prepare(&chain, "next.wav", wave.rate, 2));
        int16_t data[24];
        unsigned pos = 0, got;
        int done = 0;
        while ((got = wave_continue(&chain, &file, &wave, &pos, data, n))) {
            for (unsigned i = 0; i < got; i++) {
                ++done;
                assert(data[i * 2] == done && data[i * 2 + 1] == done);
            }
        }
        assert(done == 10 && chain.changed == 3 && pos == 5);
        fclose(file);
        wave_cancel(&chain);
    }
    puts("PASS gapless WAV boundaries across 11 callback sizes and mismatched-rate fallback");
}
