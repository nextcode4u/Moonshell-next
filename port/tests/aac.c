#include "../source/media_info.h"
#include "../source/aac.h"
#include "../source/avc.h"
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
        MediaInfo media;
        assert(media_probe(argv[i], &media) && media.audio);
        if (strstr(argv[i], "baseline"))
            assert(media.video && !strcmp(media.video, "H.264 Baseline") && media.width == 160 &&
                   media.height == 112 && media.fps10 == 100);
        if (strstr(argv[i], "lossless"))
            assert(!strcmp(media.audio, "Apple Lossless"));
        if (strstr(argv[i], "high.mp4") || strstr(argv[i], "main.mp4"))
            assert(media.advice && !strcmp(media.advice, "H.264 needs Baseline"));
        assert(aac_open(f, &rate));
        assert(rate == 32000 || rate == 44100);
        assert(aac_length() == 3);
        if (strstr(argv[i], "lossless")) {
            FILE *ref = fopen("raw.pcm", "rb");
            assert(ref);
            unsigned at[] = {0, 2, 1, 0};
            for (unsigned j = 0; j < 4; j++) {
                assert(aac_seek(at[j]) && !fseek(ref, at[j] * rate * 4, SEEK_SET));
                unsigned n, frames = 0;
                bool error = false;
                int16_t expected[1024];
                while ((n = aac_read(out, 511, &error))) {
                    assert(fread(expected, 4, n, ref) == n && !memcmp(out, expected, n * 4));
                    frames += n;
                }
                assert(!error && frames == (3 - at[j]) * rate);
            }
            fclose(ref);
            assert(aac_seek(0));
        }
        MovieSample jpg;
        if (strstr(argv[i], "fast30")) {
            assert(media.advice && !strcmp(media.advice, "Auto frame skip"));
            assert(aac_picture(1000, &jpg) && jpg.high_rate && jpg.number == 30);
            FILE *v = fopen(argv[i], "rb");
            static uint16_t screen[49152];
            unsigned shown = 0, skipped = 0;
            assert(v);
            for (unsigned ms = 0; ms < 3000; ms += 67) {
                assert(aac_picture(ms, &jpg) && jpg.avc);
                assert(avc_draw(v, &jpg, screen, &shown, &skipped));
            }
            assert(shown - skipped == 45 && skipped);
            avc_close();
            fclose(v);
        } else if (strstr(argv[i], "baseline")) {
            static uint16_t screen[49152];
            unsigned shown = 0, skipped = 0;
            FILE *v = fopen(argv[i], "rb");
            assert(v);
            for (int ms = 0; ms < 3000; ms += 100) {
                assert(aac_picture(ms, &jpg) && jpg.avc && jpg.number == (unsigned)ms / 100);
                assert(avc_draw(v, &jpg, screen, &shown, &skipped));
            }
            assert(shown == 30 && !skipped && screen[96 * 256 + 128]);
            assert(aac_picture(300, &jpg) && avc_draw(v, &jpg, screen, &shown, &skipped));
            assert(aac_picture(2700, &jpg) && avc_draw(v, &jpg, screen, &shown, &skipped));
            avc_close();
            fclose(v);
            puts("PASS Baseline H264, 30 pictures and backward and forward keyframe seeks");
        } else if (strstr(argv[i], "motion")) {
            assert(aac_picture(1000, &jpg) && jpg.number == 10 && jpg.width == 160 &&
                   jpg.height == 120);
            assert(aac_picture(0, &jpg) && !jpg.number);
        } else
            assert(!aac_picture(0, &jpg));
        TrackInfo info;
        aac_metadata(&info);
        if (strstr(argv[i], "tag")) {
            assert(!strcmp(info.title, "Test title") && !strcmp(info.artist, "Audio test"));
            assert(info.year == 1997 && !strcmp(info.album_artist, "Various"));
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
