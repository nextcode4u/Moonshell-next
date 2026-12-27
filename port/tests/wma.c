#include "stream.h"
#include <assert.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    assert(argc == 4);
    FILE *f = fopen(argv[1], "rb");
    unsigned rate, count;
    if (atoi(argv[2]) == 0) {
        assert(f && !wma_open(f, &rate, &count));
        fclose(f);
        return 0;
    }
    assert(f && wma_open(f, &rate, &count));
    if (!atoi(argv[3])) {
        assert(!wma_read(NULL, 512) && wma_error());
        wma_close();
        fclose(f);
        return 0;
    }
    assert(rate == (unsigned)atoi(argv[2]) && count >= rate * 6);
    int16_t out[1024];
    unsigned n, total = 0;
    unsigned crossings = 0;
    int last = 0;
    while ((n = wma_read(out, 512))) {
        for (unsigned i = 0; i < n; i++) {
            if (last < 0 && out[2 * i] >= 0)
                crossings++;
            last = out[2 * i];
            if (atoi(argv[3]) == 1)
                assert(last == out[2 * i + 1]);
        }
        total += n;
    }
    fprintf(stderr, "WMA %u Hz, %u samples, %u crossings, err %d\n", rate, total, crossings,
            wma_error());
    assert(!wma_error() && total >= rate * 6 && total < rate * 8 && crossings > 3700 &&
           crossings < 4700);
    assert(wma_seek(rate * 5) && wma_read(out, 512) == 512);
    assert(wma_seek(rate) && wma_read(out, 512) == 512);
    assert(wma_seek(0) && wma_read(out, 512) == 512);
    wma_close();
    FILE *tmp = tmpfile();
    rewind(f);
    for (unsigned i = 0; i < 120; i++)
        fputc(fgetc(f), tmp);
    assert(!wma_open(tmp, &rate, &count));
    fclose(tmp);
    fclose(f);
}
