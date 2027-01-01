#include "../source/fv.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>

static uint16_t words[2048], screen[49152];
static unsigned pos;
static void bits(unsigned v, unsigned n)
{
    while (n--) {
        if (v & (1u << n))
            words[pos / 16] |= 1u << (15 - pos % 16);
        pos++;
    }
}
static void plane(int level)
{
    bits(3, 7);
    bits(7, 3);
    bits(0, 6);
    bits(level, 12);
}
static void put(FILE *f, const void *data, size_t size)
{
    assert(fwrite(data, 1, size, f) == size);
}
static void record(FILE *f, int color)
{
    pos = 0;
    memset(words, 0, sizeof words);
    if (color < 0) {
        bits(1, 1);
        for (int i = 0; i < 32; i++)
            bits(1, 1);
        pos = (pos + 15) & ~15;
        for (int i = 0; i < 32; i++)
            bits(0, 4);
    } else {
        bits(0, 7);
        for (int i = 0; i < 32; i++) {
            plane(0);
            plane(color);
            plane(0);
        }
    }
    unsigned len = ((pos + 15) / 16) * 2, record = len | (1u << 17);
    unsigned char stereo[264] = {0};
    stereo[0] = 20;
    stereo[132] = 80;
    put(f, &record, 4);
    put(f, words, len);
    put(f, stereo, 264);
}
int main(int argc, char **argv)
{
    FILE *f = tmpfile();
    assert(f);
    uint32_t h[] = {0x53445646, 256 + 8 * 65536, 1, 1, FV_RATE + 131072, 3, 2, 0, 44, 2, 0};
    put(f, h, sizeof h);
    record(f, 31);
    record(f, -1);
    h[10] = ftell(f);
    record(f, 6);
    rewind(f);
    put(f, h, sizeof h);
    assert(fv_open(f) && fv_length() == FV_RATE * 3);
    unsigned frames = 0, drop = 0, base = 0;
    for (int i = 0; i < 3; i++) {
        assert(fv_draw(f, i * 1000, screen, &frames, &drop));
        for (int j = 0; j < 2048; j++)
            assert(screen[92 * 256 + j] == (0x8000 | (i == 2 ? 6 : 31)));
    }
    assert(fv_seek(f, 2, &base) && base == 2 * FV_RATE);
    int16_t pcm[512];
    assert(fv_audio(f, pcm, 256) == 256 && pcm[0] == 20 && pcm[511] == 80);
    fv_close();
    for (int i = 0; i < 40; i++) {
        FILE *bad = tmpfile();
        assert(bad);
        put(bad, h, i);
        assert(!fv_open(bad));
        fclose(bad);
    }
    rewind(f);
    h[10] = 0;
    put(f, h, sizeof h);
    assert(!fv_open(f));
    fclose(f);
    for (unsigned i = 0; i < 2000; i++) {
        for (unsigned j = 0; j < 256; j++)
            words[j] = rand();
        fv_decode((uint8_t *)words, (i % 256) * 2, 8, screen, screen + 4096);
    }
    puts("PASS FVDS intra, prediction, stereo ADPCM, keyframe seek, truncation and malformed "
         "inputs");
    if (argc > 1) {
        f = fopen(argv[1], "rb");
        FILE *a = fopen(argv[1], "rb");
        assert(f && a && fv_open(f));
        unsigned n = 0, pics = 0;
        for (unsigned i = 0; i < 1800; i++) {
            assert(fv_draw(f, (i * 1000 + 29) / 30, screen, &pics, &drop));
            while (n < (uint64_t)FV_RATE * i / 30)
                n += fv_audio(a, pcm, 256);
        }
        assert(pics == 1800);
        while (fv_audio(a, pcm, 256))
            n += 256;
        printf("PASS %u frames %u samples\n", pics, n);
        fv_close();
        fclose(a);
        fclose(f);
    }
}
