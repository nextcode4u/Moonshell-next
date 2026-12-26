#include "../source/tracker.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int16_t pcm[1538];
int main(void)
{
    const char *files[] = {"blank.mod", "blank.xm", "blank.s3m", "blank.it"};
    for (unsigned i = 0; i < 4; i++) {
        FILE *f = fopen(files[i], "rb");
        assert(f);
        printf("Opening %s\n", files[i]);
        fflush(stdout);
        assert(tracker_open(f, false));
        assert(tracker_length() >= 7 && tracker_length() <= 9);
        bool error = false;
        for (unsigned j = 0; j < 3; j++) {
            memset(pcm, 0x7f, sizeof(pcm));
            assert(tracker_read(pcm, 769, &error) == 769 && !error);
            for (int k = 0; k < 1538; k++)
                assert(pcm[k] == 0);
        }
        assert(tracker_seek(5));
        unsigned frames = 0, n;
        while ((n = tracker_read(pcm, 769, &error)) != 0) {
            frames += n;
            assert(frames < 4 * TRACKER_RATE);
        }
        assert(!error && frames > 2 * TRACKER_RATE);
        assert(tracker_seek(0));
        assert(tracker_read(pcm, 769, &error) == 769);
        tracker_close();
        assert(!fseek(f, 0, SEEK_SET));
        fclose(f);
    }
    FILE *bad = tmpfile();
    assert(bad && !tracker_open(bad, false));
    fclose(bad);
    puts("PASS MOD, XM, IT, S3M silent playback, seek, loop boundary and rejection");
}
