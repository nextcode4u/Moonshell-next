#include "../source/aac.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int16_t out[1024];
int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        assert(f);
        unsigned rate = 0;
        printf("Testing %s\n", argv[i]);
        fflush(stdout);
        if (strstr(argv[i], "reject")) {
            assert(!aac_open(f, &rate));
            aac_close();
            fclose(f);
            continue;
        }
        assert(aac_open(f, &rate));
        assert(rate == 32000 || rate == 44100);
        assert(aac_length() == 3);
        JpegSample jpg;
        if (strstr(argv[i], "motion")) {
            assert(aac_picture(1000, &jpg) && jpg.number == 10 && jpg.width == 160 &&
                   jpg.height == 120);
            assert(aac_picture(0, &jpg) && !jpg.number);
        } else
            assert(!aac_picture(0, &jpg));
        TrackInfo info;
        aac_metadata(&info);
        if (strstr(argv[i], "tag")) {
            assert(!strcmp(info.title, "Test title") && !strcmp(info.artist, "Audio test"));
            assert(info.offset > 0 && info.bytes);
        }
        bool err = false;
        unsigned long frames = 0;
        unsigned got;
        while ((got = aac_read(out, 511, &err)) > 0) {
            frames += got;
            assert(frames < rate * 30);
            if (strstr(argv[i], "mono"))
                for (unsigned k = 0; k < got; k++)
                    assert(out[2 * k] == out[2 * k + 1]);
        }
        assert(!err && frames >= rate * 3 - 2048);
        assert(aac_seek(1) && aac_read(out, 256, &err) == 256);
        assert(aac_seek(0) && aac_read(out, 511, &err) == 511);
        assert(!aac_seek(aac_length()));
        aac_close();
        fclose(f);
    }
    puts("PASS AAC-LC, metadata, cover location, mono, stereo, seek and invalid container");
}
