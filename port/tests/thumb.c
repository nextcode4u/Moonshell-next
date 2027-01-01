#include "../source/thumb.h"
#include <assert.h>
#include <string.h>
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"

static struct {
    unsigned first;
    uint16_t pixels[256 * 192];
    unsigned last;
} screen;

static void put(const char *name, unsigned char *data, size_t size)
{
    FILE *f = fopen(name, "wb");
    assert(f && fwrite(data, 1, size, f) == size && !fclose(f));
}

int main(void)
{
    uint16_t *s = screen.pixels;
    screen.first = screen.last = 0x55aaaa55;
    unsigned char nds[1024 + 0x240] = {0};
    nds[0x69] = 4;
    nds[1024] = 1;
    nds[1056] = 0x21;
    nds[1056 + 32] = 1;
    nds[1056 + 128] = 2;
    nds[1024 + 0x222] = 31;
    nds[1024 + 0x225] = 124;
    put("ok.nds", nds, sizeof nds);
    assert(thumb_prepare(0, "ok.nds"));
    assert(!thumb_prepare(0, "ok.nds"));
    thumb_row(s, 0, true, 0);
    assert(s[258] == 0x801f && s[259] == 0xfc00 && s[260] == 0xffff);
    assert(s[266] == 0x801f && s[258 + 8 * 256] == 0xfc00);
    for (int i = -34; i < 193; i++) {
        thumb_row(s, i, true, 0);
        thumb_row(s, i, false, 0);
    }
    put("bad.nds", nds, sizeof nds - 1);
    assert(thumb_prepare(12, "bad.nds"));
    memset(s, 0, sizeof screen.pixels);
    thumb_row(s, 0, true, 0);
    thumb_row(s, 0, true, 12);
    assert(!s[258] && !thumb_prepare(12, "bad.nds"));
    thumb_reset();
    assert(thumb_prepare(12, "ok.nds"));
    thumb_row(s, 0, false, 12);
    assert(s[258] == 0x801f && s[258 + 4 * 256] == 0xfc00 && !s[258 + 16]);

    unsigned char bmp[62] = {'B',      'M',      62,        [10] = 54,  [14] = 40, [18] = 2,
                             [22] = 1, [26] = 1, [28] = 24, [56] = 255, [57] = 255};
    put("small.bmp", bmp, sizeof bmp);
    assert(picture_preview("small.bmp", s, true, 13));
    assert(s[0] == 0x8000 && s[32 * 256] == 0x801f && s[32 * 256 + 255] == 0xfc00);
    thumb_row(s, 0, true, 13);
    assert(s[258] == 0x8000 && s[258 + 8 * 256] == 0x801f && s[258 + 8 * 256 + 31] == 0xfc00);
    assert(picture_preview("small.bmp", s, false, 14));
    assert(s[70 * 256 + 184] == 0x801f && s[70 * 256 + 247] == 0xfc00);
    bmp[19] = 7;
    put("too-wide.bmp", bmp, sizeof bmp);
    assert(!picture_preview("too-wide.bmp", s, true, 14));
    assert(!picture_preview("bad.ipk", s, true, 15));
    assert(picture_preview("sample.ipk", s, true, 16));
    assert(screen.first == 0x55aaaa55 && screen.last == 0x55aaaa55);
    thumb_reset();
    puts("PASS banner palette and tile order, clipped single/double thumbnails, cache misses, BMP "
         "and IPK");
}
