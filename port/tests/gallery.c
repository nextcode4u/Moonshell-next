#include "../source/gallery.h"
#include "../source/expansion.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"
static void check_zoom(void)
{
    static uint16_t screen[256 * 192];
    FILE *f = fopen("ramp.ipk", "rb");
    IpkBody *p;
    int w, h;
    assert(f && gallery_count(f) == 1);
    uint8_t *preview = gallery_open_page(f, 0, &w, &h, &p);
    assert(preview && p);
    free(preview);
    for (unsigned zoom = 50; zoom <= 200; zoom *= 2) {
        unsigned width = 301 * zoom / 100, height = 221 * zoom / 100;
        unsigned dx = width < 256 ? (256 - width) / 2 : 0;
        unsigned dy = height < 192 ? (192 - height) / 2 : 0;
        for (unsigned k = 0; k <= 17; k++) {
            unsigned left = width > 256 ? (width - 256) * k / 17 : 0;
            unsigned top = height > 192 ? (height - 192) * k / 17 : 0;
            memset(screen, 0, sizeof screen);
            assert(ipk_draw(p, screen, zoom, left, top));
            for (unsigned y = 0; y < 192; y++)
                for (unsigned x = 0; x < 256; x++) {
                    uint16_t expected = 0;
                    if (x >= dx && x < dx + width && y >= dy && y < dy + height) {
                        unsigned sx = (x - dx + left) * 100 / zoom;
                        unsigned sy = (y - dy + top) * 100 / zoom;
                        expected = 0x8000 | ((sy * 307 + sx) & 32767);
                    }
                    assert(screen[y * 256 + x] == expected);
                }
        }
    }
    ipk_close(p);
    fclose(f);
    puts("PASS 54 full IPK frames at three zoom levels with odd sizes and unaligned pans");
}

static void check_411(void)
{
    static uint16_t screen[256 * 192];
    FILE *f = fopen("signed.ipk", "rb");
    assert(f && gallery_count(f) == 6);
    IpkBody *body = NULL;
    int w, h;
    uint8_t *preview = gallery_open_page(f, 0, &w, &h, &body);
    assert(preview && body);
    free(preview);
    for (unsigned scale = 1; scale <= 4; scale *= 2) {
        assert(ipk_draw(body, screen, scale * 50, 0, 0));
        for (unsigned y = 0; y < scale * 32; y++)
            for (unsigned x = 0; x < scale * 32; x++) {
                unsigned sx = x * 2 / scale, sy = y * 2 / scale;
                unsigned value = sy / 16 * 4 + sx / 16 + 4 * ((sy / 8 % 2) * 2 + sx / 8 % 2);
                assert(screen[(96 - scale * 16 + y) * 256 + 128 - scale * 16 + x] ==
                       (0x8000 | value * 1057));
            }
    }
    ipk_close(body);
    for (int i = 1; i < 6; i++) {
        body = NULL;
        assert(!gallery_open_page(f, i, &w, &h, &body) && !body);
    }
    fclose(f);
    f = fopen("gradient.ipk", "rb");
    assert(f);
    preview = gallery_open_page(f, 0, &w, &h, &body);
    assert(preview && body && ipk_draw(body, screen, 100, 0, 0));
    uint32_t signature = 2166136261u;
    for (int y = 64; y < 128; y++)
        for (int x = 96; x < 160; x++)
            signature = (signature ^ screen[y * 256 + x]) * 16777619u;
    assert(signature == 0x34624f85);
    free(preview);
    ipk_close(body);
    fclose(f);
    puts("PASS YUV411 signed levels, quadrant order, three zoom levels and malformed runs");
}

static void check_body(void)
{
    static uint16_t screen[256 * 192];
    for (int mask = 0; mask < 8; mask++)
        assert(expansion_allowed(mask & 1, mask & 2, mask & 4) == (mask == 2));
    void *pool = malloc(ipk_pool_size());
    assert(pool);
    FILE *f = fopen("tiles.ipk", "rb");
    assert(f && gallery_count(f) == 5);
    for (int page = 0; page < 5; page++) {
        IpkBody *p;
        int w, h;
        uint8_t *preview = gallery_open_page(f, page, &w, &h, &p);
        assert(preview && w == 2 && h == 1 && p);
        free(preview);
        if (page == 4) {
            assert(!ipk_set_pool(p, pool, ipk_pool_size() - 1));
            assert(ipk_set_pool(p, pool, ipk_pool_size()));
            assert(!ipk_set_pool(p, pool, ipk_pool_size()));
        }
        if (page == 1) {
            assert(ipk_width(p) == 64 && ipk_height(p) == 64);
            assert(ipk_draw(p, screen, 100, 0, 0));
            uint16_t *row = &screen[64 * 256 + 96];
            assert(row[0] > row[7] && row[8] == 0xc210);
        } else if (page == 2) {
            assert(!ipk_draw(p, screen, 100, 0, 0));
        } else if (page == 3) {
            // The missing byte must never be taken from the following page.
            assert(!ipk_draw(p, screen, 100, 44, 28));
        } else {
            assert(ipk_width(p) == 300 && ipk_height(p) == 220);
            assert(ipk_draw(p, screen, 100, 44, 28));
            assert(screen[0] == 0x8000 && screen[49151] == 0x8013);
            assert(ipk_draw(p, screen, 200, 344, 248) && screen[49151] == 0x8013);
            assert(ipk_draw(p, screen, 50, 0, 0) && screen[41 * 256 + 53] == 0x8000);
            assert(!ipk_draw(p, screen, 100, 45, 28));
            assert(!ipk_draw(p, screen, 0, 0, 0));
        }
        ipk_close(p);
    }
    fclose(f);
    IpkBody *body;
    int w, h;
    f = fopen("fit.ipk", "rb");
    assert(f);
    uint8_t *fit = gallery_open_page(f, 0, &w, &h, &body);
    assert(fit && w == 67 && h == 64 && fit[1] == 248 && fit[67 * 64 * 3 - 1] == 248);
    assert(ipk_set_pool(body, pool, ipk_pool_size()));
    assert(ipk_draw(body, screen, 100, 0, 0));
    assert(screen[64 * 256 + 94] == 0x83e0 && screen[127 * 256 + 160] == 0xfc00);
    ipk_close(body);
    free(fit);
    fclose(f);
    f = fopen("bad-index.ipk", "rb");
    assert(f && !gallery_open_page(f, 0, &w, &h, &body) && !body);
    fclose(f);
    f = fopen("recover.ipk", "rb");
    assert(f && gallery_count(f) == 9);
    unsigned index = 0;
    uint8_t *rgb = gallery_find(f, 9, &index, 1, &w, &h, &body);
    assert(rgb && index == 1 && !body && w == 2 && h == 1 && rgb[0] == 248);
    free(rgb);
    index = 2;
    rgb = gallery_find(f, 9, &index, 1, &w, &h, &body);
    assert(rgb && index == 3 && !body);
    free(rgb);
    index = 2;
    rgb = gallery_find(f, 9, &index, -1, &w, &h, &body);
    assert(rgb && index == 1 && !body);
    free(rgb);
    index = 4;
    assert(!gallery_find(f, 9, &index, 1, &w, &h, &body) && index == 4 && !body);
    index = 0;
    assert(!gallery_find(f, 9, &index, -1, &w, &h, &body) && index == 0);
    fclose(f);
    free(pool);
    puts("PASS native IPK tiles, DCT coefficients, panning, zoom, corruption and page bounds");
}

int main(void)
{
    check_411();
    check_body();
    check_zoom();
    int w, h;
    for (int i = 0; i < 3; i++) {
        FILE *book = fopen(i == 0 ? "cover.ipk" : i == 1 ? "bad-cover.ipk" : "fit.ipk", "rb");
        assert(book);
        uint8_t *cover = gallery_cover(book, &w, &h);
        if (!i)
            assert(cover && w == 1 && h == 1 && cover[2] == 248);
        if (i == 1)
            assert(cover && w == 2 && h == 1 && cover[0] == 248);
        if (i == 2)
            assert(!cover);
        free(cover);
        uint8_t *first = gallery_page(book, 0, &w, &h);
        assert(first && w == (i == 2 ? 67 : 2));
        free(first);
        fclose(book);
    }
    FILE *f = fopen("sample.ipk", "rb");
    assert(f && gallery_count(f) == 2);
    unsigned char data[1024];
    rewind(f);
    size_t bytes = fread(data, 1, sizeof data, f);
    assert(bytes > 520 && bytes < sizeof data);
    FILE *bad = tmpfile();
    assert(bad);
    for (size_t i = 0; i < bytes; i++) {
        if (i)
            assert(fputc(data[i - 1], bad) != EOF);
        fflush(bad);
        assert(!gallery_page(bad, 1, &w, &h));
        fseek(bad, 0, SEEK_END);
    }
    fclose(bad);
    for (int i = 0; i < 2; i++) {
        uint8_t *p = gallery_page(f, i, &w, &h);
        assert(p && w == 2 && h == 1 && p[0] == 248 && p[4] == 248);
        free(p);
    }
    assert(!gallery_page(f, 2, &w, &h));
    fclose(f);
    f = fopen("bad.ipk", "rb");
    assert(f && !gallery_page(f, 0, &w, &h));
    fclose(f);
    f = fopen("huge.bmp", "rb");
    assert(f);
    uint8_t *p = bmp_preview(f, &w, &h);
    assert(p && w == 512 && h == 256 && p[0] == 255 && p[(h - 1) * w * 3 + 2] == 255);
    free(p);
    fclose(f);
    static uint16_t small[64 * 48], row[256];
    for (unsigned v = 0; v <= 4; v++) {
        f = tmpfile();
        unsigned header[13] = {0x30475044 + (v << 24)};
        unsigned len = v == 0 ? 40 : v == 1 ? 44 : 52;
        header[5] = len + 98304;
        header[len / 4 - 1] = 0x304d4854;
        assert(f && fwrite(header, 1, len, f) == len);
        rewind(f);
        assert(!gallery_movie(f, small));
        fseek(f, 0, SEEK_END);
        for (int i = 0; i < 192; i++) {
            row[2] = i;
            assert(fwrite(row, 1, 512, f) == 512);
        }
        rewind(f);
        assert(gallery_movie(f, small));
        assert(small[0] == 0x8002 && small[47 * 64] == (0x8000 | 190));
        fclose(f);
    }
    puts("PASS DPG0 through DPG4 thumbnail offsets, truncation and downsampling");
    puts("PASS IPK direct and indexed color previews, bad offsets and large BMP sampling");
}
