#include "../source/opus_stream.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    assert(argc == 3);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        unsigned rate, n;
        assert(f && opus_identify(f) && opus_track_open(f, &rate, &n) && rate == 24000 &&
               n == 120000);
        int16_t buf[2 * 997];
        // Capture a cold seek and compare again after indexing later pages.
        int16_t cold[2 * 997];
        assert(opus_track_seek(4 * rate + 37) && opus_track_read(cold, 997) == 997);
        assert(opus_track_seek(0));
        unsigned total = 0, got, peak = 0;
        while ((got = opus_track_read(buf, 997))) {
            for (unsigned k = 0; k < 2 * got; k++)
                if (abs(buf[k]) > peak)
                    peak = abs(buf[k]);
            total += got;
        }
        assert(!opus_track_error() && total == n && peak > 500);
        for (unsigned j = 0; j < 5; j++) {
            unsigned at = ((3 * j) % 5) * rate + 37;
            assert(opus_track_seek(at));
            unsigned remain = 0;
            while ((got = opus_track_read(buf, 997)))
                remain += got;
            assert(!opus_track_error() && remain == n - at);
        }
        assert(opus_track_seek(4 * rate + 37) && opus_track_read(buf, 997) == 997);
        assert(!memcmp(cold, buf, sizeof cold));
        assert(!opus_track_seek(n));
        opus_track_close();
        rewind(f);
        FILE *bad = tmpfile();
        assert(bad);
        for (int j = 0; j < 512; j++)
            fputc(fgetc(f), bad);
        assert(!opus_track_open(bad, &rate, &n));
        fclose(bad);
        fclose(f);
    }
    puts("PASS mono and stereo Opus, preskip, end padding, seeks and truncation");
}
