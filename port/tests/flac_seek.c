#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_SIMD
#define DR_FLAC_NO_OGG
#include "../dr_libs/dr_flac.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    drflac *f = drflac_open_file(argv[1], NULL);
    assert(f && f->channels == 1 && f->totalPCMFrameCount == 192000);
    static drflac_int16 expected[192000], result[100];
    assert(drflac_read_pcm_frames_s16(f, 192000, expected) == 192000);
    const unsigned positions[] = {111111, 9999, 191900, 0, 8193, 90210};
    for (int mode = 0; mode <= 1; mode++) {
        f->_noSeekTableSeek = mode;
        for (unsigned i = 0; i < sizeof positions / sizeof *positions; i++) {
            assert(drflac_seek_to_pcm_frame(f, positions[i]));
            assert(drflac_read_pcm_frames_s16(f, 100, result) == 100);
            assert(!memcmp(result, expected + positions[i], sizeof result));
        }
    }
    drflac_close(f);
    puts("PASS FLAC random-access PCM matches sequential decode in both seek modes");
}
