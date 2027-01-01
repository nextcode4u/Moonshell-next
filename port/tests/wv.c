#include "../source/wv.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
    assert(argc == 3);
    FILE *f = fopen(argv[2], "rb");
    assert(f);
    unsigned hz, n;
    assert(wv_open(argv[1], &hz, &n) && hz == 32000 && n == 96000);
    unsigned indexes[] = {0, 64001, 145, 95991, 0};
    bool error = false;
    int16_t pcm[1022], expected[1022];
    for (int i = 0; i < 5; i++) {
        unsigned at = indexes[i];
        assert(wv_seek(at) && !fseek(f, at * 4, SEEK_SET));
        while (at < n) {
            unsigned frames = wv_read(pcm, 511, &error);
            assert(frames && !error && fread(expected, 4, frames, f) == frames &&
                   !memcmp(pcm, expected, frames * 4));
            at += frames;
            if (i)
                break;
        }
    }
    assert(!wv_seek(n));
    wv_close();
    fclose(f);
    assert(!wv_open(argv[2], &hz, &n));
    puts("PASS WavPack signed PCM, seek, EOF and invalid input");
}
