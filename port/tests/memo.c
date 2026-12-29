#include "../source/memo.h"
#include <assert.h>
#include <string.h>
#include <unistd.h>

static MemoPage a, b;
static uint16_t screen[192 * 256];
int main(void)
{
    memo_blank(&a);
    char path[MEMO_NAME];
    const char *stamp = "2026-12-28_10-11-12";
    assert(!memo_save(&a, stamp, path) && access(path, F_OK));
    assert(!memo_save(&a, "../bad", path));
    memo_stroke(&a, screen, -1, 0, 200, 5, 0x801f, 1);
    assert(!a.dirty && memo_empty(&a));
    memo_stroke(&a, screen, 255, 191, 0, 0, 0x801f, 0);
    for (int x = 0; x < 256; x++) {
        int y = (x * 191 + 127) / 255;
        assert(a.pixels[y][x] == 0x801f);
        assert(screen[256 * y + x] == 0x801f);
    }
    memo_stroke(&a, screen, 255, 0, 255, 0, 0xfc00, 2);
    memo_stroke(&a, screen, 0, 191, 0, 191, 0x83e0, 2);
    assert(a.dirty && !memo_empty(&a) && memo_save(&a, stamp, path));
    assert(!strcmp(path, "MoonMemo_2026-12-28_10-11-12.bmp"));
    FILE *in = fopen(path, "rb");
    assert(in && memo_read(&b, in) && !b.dirty);
    assert(!memcmp(a.pixels, b.pixels, sizeof a.pixels));
    fclose(in);
    memo_blank(&a);
    memo_stroke(&a, screen, 100, 95, 100, 95, 0x8000, 0);
    assert(memo_save(&a, stamp, path) && strstr(path, "_001.bmp"));
    in = fopen(path, "rb");
    assert(in && memo_read(&b, in) && b.pixels[95][127] == 0x8000);
    assert(ftell(in) == 54 + 16 * 5);
    fclose(in);
    assert(!truncate(path, 60));
    in = fopen(path, "rb");
    assert(in && !memo_read(&b, in));
    fclose(in);
    memo_stroke(&a, screen, 100, 95, 100, 95, 0xffff, 5);
    assert(!memo_save(&a, stamp, path));
    static MemoBrush brush;
    assert(sizeof brush <= 24600);
    memo_blank(&b);
    memo_blank(&a);
    memo_begin(&brush, 0x801f, false);
    memo_drag(&brush, &b, &a, screen, 10, 10, 10, 10);
    assert(a.pixels[10][10] == 0x9cff && a.pixels[9][9] == 0x9cff);
    memo_drag(&brush, &b, &a, screen, 10, 10, 10, 10);
    assert(a.pixels[10][10] == 0x9cff);
    memo_drag(&brush, &b, &a, screen, 10, 10, 200, 10);
    assert(a.pixels[10][50] == 0x801f);
    b = a;
    memo_begin(&brush, 0xffff, false);
    memo_drag(&brush, &b, &a, screen, 50, 10, 50, 10);
    assert(a.pixels[10][50] == 0xffff && a.pixels[10][60] == 0x801f);
    memo_blank(&a);
    memo_blank(&b);
    memo_begin(&brush, 0x8000, true);
    memo_drag(&brush, &b, &a, screen, 0, 0, 255, 191);
    assert(a.pixels[0][0] == 0x9ce7 && a.pixels[191][255] != 0xffff);
    memo_drag(&brush, &b, &a, screen, 0, 191, 255, 0);
    assert(a.pixels[191][0] != 0xffff && a.pixels[0][255] != 0xffff);
    puts("PASS subpixel coverage, stroke joins, clipped corners, thick ink and erasing");
    puts("PASS memo edge clipping, interpolation, crop, row padding, colors, collisions and "
         "truncation");
}
