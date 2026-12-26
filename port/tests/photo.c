#include "../source/photo.h"
#include <assert.h>
static Photo check(unsigned char *b, size_t len)
{
    FILE *f = tmpfile();
    assert(f && fwrite(b, 1, len, f) == len);
    rewind(f);
    Photo out = photo_info(f);
    fclose(f);
    return out;
}
int main(void)
{
    unsigned char jpeg[] = {255, 216, 255, 225, 0,  68, 'E', 'x', 'i', 'f', 0,   0,  'I', 'I', 42,
                            0,   8,   0,   0,   0,  1,  0,   18,  1,   3,   0,   1,  0,   0,   0,
                            6,   0,   0,   0,   26, 0,  0,   0,   2,   0,   1,   2,  4,   0,   1,
                            0,   0,   0,   56,  0,  0,  0,   2,   2,   4,   0,   1,  0,   0,   0,
                            4,   0,   0,   0,   0,  0,  0,   0,   255, 216, 255, 217};
    Photo p = check(jpeg, sizeof jpeg);
    assert(p.orientation == 6 && p.offset == 68 && p.bytes == 4);
    for (unsigned n = 0; n < sizeof jpeg; n++)
        assert(!check(jpeg, n).bytes);
    jpeg[51] = 255;
    assert(!check(jpeg, sizeof jpeg).bytes);
    unsigned first[] = {0, 0, 2, 5, 3, 0, 3, 5, 2};
    for (unsigned o = 1; o <= 8; o++) {
        unsigned mask = 0;
        assert(photo_index(o, 3, 2, 0, 0) == first[o]);
        for (unsigned y = 0; y < (o >= 5 ? 3 : 2); y++)
            for (unsigned x = 0; x < (o >= 5 ? 2 : 3); x++)
                mask |= 1u << photo_index(o, 3, 2, x, y);
        assert(mask == 63);
    }
    puts("PASS EXIF thumbnail bounds, truncation and all eight orientations");
}
