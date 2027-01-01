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
    unsigned hits[5] = {0};
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++)
            hits[photo_corner(x, y)]++;
    for (unsigned i=1;i<5;i++)
        assert(hits[i]==1024);
    assert(!photo_corner(-1,1) && !photo_corner(256,191));
    assert(photo_corner(0,31)==PHOTO_PREV && photo_corner(224,0)==PHOTO_NEXT);
    assert(photo_corner(31,160)==PHOTO_ZOOM && photo_corner(255,191)==PHOTO_SETTINGS);
    assert(photo_next_zoom(0)==100 && photo_next_zoom(100)==200 &&
           photo_next_zoom(200)==50 && photo_next_zoom(50)==100);
    for (unsigned k=1;k<=4;k++) {
        assert(photo_start(k,1,600,256)==(k%2==0?344:0));
        assert(photo_start(k,0,800,192)==(k>2?608:0));
        assert(photo_start(k,0,103,192)==0);
    }
    assert(photo_start(0,1,600,256)==172);
    puts("PASS four image controls, complete touch surface, zoom cycle and five start positions");
    int sizes[] = {1, 2, 191, 192, 193, 255, 256, 257, 1024, 16384, 131070};
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        for (unsigned j = 0; j < sizeof sizes / sizeof *sizes; j++) {
            int w = sizes[i], h = sizes[j];
            PhotoRect fit = photo_fit(w,h);
            assert(fit.w && fit.h && fit.w<=w && fit.h<=h);
            assert(fit.x >= 0 && fit.y >= 0 && fit.x + fit.w <= 256 && fit.y + fit.h <= 192);
            PhotoRect m = photo_map(w, h);
            if (w <= 256 && h <= 192) {
                assert(!m.w && !m.h);
                continue;
            }
            assert(m.x >= 0 && m.x + m.w <= 256 && m.y >= 132 && m.y + m.h <= 188);
            int x = 0, y = 0;
            for (int t = -1; t <= 161; t++) {
                int nx = photo_offset(t, m.w, w, 256);
                int ny = photo_offset(t, m.h, h, 192);
                assert(nx >= x && ny >= y);
                x = nx;
                y = ny;
                PhotoRect r = photo_window(m, w, h, x, y);
                assert(r.w && r.h && r.x >= m.x && r.y >= m.y);
                assert(r.x + r.w <= m.x + m.w && r.y + r.h <= m.y + m.h);
            }
            assert(x == (w > 256 ? w - 256 : 0));
            assert(y == (h > 192 ? h - 192 : 0));
        }
    }
    PhotoRect window = {113, 149, 30, 23};
    for (int x = 112; x <= 143; x++) {
        for (int y = 148; y <= 172; y++) {
            PhotoGrip grip;
            photo_grab(&grip, window, x, y, 192, 144);
            int inside = x >= 113 && x < 143 && y >= 149 && y < 172;
            assert(grip.x == x && grip.y == y);
            assert(grip.left == (inside ? 192 : -1));
            assert(grip.top == (inside ? 144 : -1));
            int dest = photo_drag_offset(x - 91, grip.x - 91, grip.left, 74, 640, 256);
            assert(dest == (inside ? 192 : photo_offset(x - 91, 74, 640, 256)));
        }
    }
    assert(photo_drag_offset(34, 24, 192, 74, 640, 256) == 278);
    assert(photo_drag_offset(14, 24, 192, 74, 640, 256) == 106);
    assert(photo_drag_offset(-20, 24, 192, 74, 640, 256) == 0);
    assert(photo_drag_offset(90, 24, 192, 74, 640, 256) == 384);
    assert(photo_drag_offset(90, 24, 0, 74, 120, 256) == 0);
    puts("PASS overview grab, outside jump, symmetric motion and edge clamping");
    puts("PASS zoom overview geometry and drag limits for 121 image sizes");
    puts("PASS EXIF thumbnail bounds, truncation and all eight orientations");
}
