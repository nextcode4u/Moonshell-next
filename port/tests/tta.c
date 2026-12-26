#include "../source/tta.h"
#include <assert.h>
#include <string.h>
int main(int argc, char **argv)
{
    assert(argc == 3);
    FILE *f = fopen(argv[1], "r+b"), *ref = fopen(argv[2], "rb");
    unsigned rate, frames;
    assert(f && ref && tta_open(f, &rate, &frames));
    int16_t got[2 * 509], want[2 * 509];
    for (unsigned i = 0; i < frames; i += 509) {
        unsigned n = frames - i < 509 ? frames - i : 509;
        assert(tta_read(got, 509) == n && fread(want, 4, n, ref) == n && !memcmp(got, want, 4 * n));
    }
    assert(!tta_read(got, 1) && fgetc(ref) == EOF);
    for (unsigned i = 0; i < 10; i++) {
        unsigned pos = (i * 7919) % (frames - 20);
        assert(tta_seek(pos) && tta_read(got, 20) == 20 && !fseek(ref, pos * 4, SEEK_SET) &&
               fread(want, 4, 20, ref) == 20 && !memcmp(got, want, 80));
    }
    assert(!tta_seek(frames));
    tta_close();
    assert(!fseek(f, 30, SEEK_SET));
    int byte = fgetc(f);
    assert(!fseek(f, 30, SEEK_SET) && fputc(byte ^ 1, f) != EOF);
    assert(!tta_open(f, &rate, &frames));
    fclose(f);
    fclose(ref);
}
