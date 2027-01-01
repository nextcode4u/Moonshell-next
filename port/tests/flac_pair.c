#include "../source/flac_pair.h"
#include <assert.h>
#include <string.h>

int main(int argc, char **argv)
{
    assert(argc == 4);
    static int16_t actual[2 * 2000], expected[2 * 2000];
    for (unsigned precise = 0; precise <= 1; precise++) {
        unsigned rate, len, pos = 0;
        int changed = 0;
        FILE *f = fopen(argv[1], "rb");
        assert(f && flac_begin(f, precise, &rate, &len) && len == 192000 && rate == 24000);
        assert(!flac_stage(argv[3], 42));
        assert(flac_stage(argv[2], 42));
        pos = len - 1001;
        assert(flac_jump(pos));
        assert(flac_continue(&f, &pos, &len, &changed, actual, 2000) == 2000);
        assert(changed == 43 && pos == 999 && len == 48000);
        flac_end();
        fclose(f);
        changed = 0;
        f = fopen(argv[1], "rb");
        assert(f && flac_begin(f, precise, &rate, &len));
        pos = len - 1001;
        assert(flac_jump(pos));
        assert(flac_continue(&f, &pos, &len, &changed, expected, 1001) == 1001);
        assert(!changed);
        flac_end();
        fclose(f);
        f = fopen(argv[2], "rb");
        assert(f && flac_begin(f, precise, &rate, &len));
        pos = 0;
        assert(flac_continue(&f, &pos, &len, &changed, expected + 2002, 999) == 999);
        assert(!memcmp(actual, expected, sizeof actual));
        assert(flac_stage(argv[1], 0));
        assert(!flac_stage(NULL, -1));
        flac_end();
        fclose(f);
    }
    puts("PASS continuous FLAC, mono/stereo transition, rate mismatch, cancellation, both seek "
         "modes");
}
