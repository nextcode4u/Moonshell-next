#include "../source/wallpaper.h"
#include <assert.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>

enum { N = 256 * 192 };
static uint16_t pixels[2 * N];

static void original(unsigned type)
{
    FILE *f = fopen("walls/bgbmp.dat", "wb");
    assert(f && fwrite(&type, 4, 1, f) == 1);
    if (type == 1)
        for (uint16_t c = 0; c < 256; c++)
            assert(fwrite(&c, 2, 1, f) == 1);
    for (int y = 0; y < 384; y++)
        for (int x = 0; x < 512; x++) {
            uint16_t value = (x >= 256 ? 20 : 0) + (y >= 192 ? 3 : 1);
            assert(fwrite(&value, type, 1, f) == 1);
        }
    assert(!fclose(f));
    assert(wallpaper_import("walls/bgbmp.dat", pixels));
    for (int i = 0; i < N; i++)
        assert(pixels[i] == 0x8001 && pixels[i + N] == 0x8003);
    assert(!truncate("walls/bgbmp.dat", 1024));
    assert(!wallpaper_import("walls/bgbmp.dat", pixels));
}
static unsigned last;
static void check_progress(unsigned pixels)
{
    assert(pixels > last && pixels <= 256);
    last = pixels;
}
int main(void)
{
    assert(!mkdir("walls", 0777));
    original(1);
    original(2);
    wallpaper_load();
    assert(!wallpaper_get());
    for (int i = 0; i < N; i++)
        pixels[i] = i;
    wallpaper_progress(check_progress);
    assert(wallpaper_set(pixels));
    assert(last == 256);
    wallpaper_progress(NULL);
    wallpaper_load();
    const uint16_t *current = wallpaper_get();
    assert(current && current[1] == 0x8001 && current[N + 1] == 0x8001);
    FILE *foreign = fopen("walls/wallpaper1.msw", "wb");
    assert(foreign && fwrite("safe", 1, 4, foreign) == 4 && !fclose(foreign));
    assert(!wallpaper_set(NULL) && wallpaper_get() == current);
    foreign = fopen("walls/wallpaper1.msw", "rb");
    char data[4];
    assert(foreign && fread(data, 1, 4, foreign) == 4 && !memcmp("safe", data, 4));
    assert(!fclose(foreign) && !remove("walls/wallpaper1.msw"));
    pixels[1] = 4;
    assert(wallpaper_set(pixels));
    assert(wallpaper_get()[1] == 0x8004);
    assert(!truncate("walls/wallpaper1.msw", 1024));
    wallpaper_load();
    assert(wallpaper_get() && wallpaper_get()[1] == 0x8001);
    assert(wallpaper_set(NULL));
    wallpaper_load();
    assert(!wallpaper_get());
    static unsigned char rgb[456][256][3];
    for (int i = 0; i < 456; i++)
        for (int j = 0; j < 256; j++)
            rgb[i][j][i < 192 ? 0 : i < 264 ? 1 : 2] = 255;
    assert(!wallpaper_span(NULL, 256, 456, 1, true, 0));
    assert(!wallpaper_span(&rgb[0][0][0], 256, 456, 0, true, 0));
    assert(wallpaper_span(&rgb[0][0][0], 256, 456, 1, true, 0));
    wallpaper_load();
    current = wallpaper_get();
    assert(current[0] == 0x801f && current[N - 1] == 0x801f && current[N] == 0xfc00);
    assert(wallpaper_span(&rgb[0][0][0], 256, 456, 1, false, 0));
    wallpaper_load();
    assert(wallpaper_get()[N] == 0x83e0);
    assert(wallpaper_span(&rgb[0][0][0], 256, 456, 3, true, 0));
    wallpaper_load();
    assert(wallpaper_get()[0] == 0xfc00 && wallpaper_get()[N] == 0x801f);
    for (int i = 0; i < 32768; i++) {
        unsigned top = 0x8000, bot = 0x8000;
        for (int b = 0; b <= 10; b += 5) {
            unsigned c = (i >> b) & 31;
            top |= (16 + c / 2) << b;
            bot |= (20 + c * 12 / 32) << b;
        }
        assert(wallpaper_pastel(i, false) == top && wallpaper_pastel(i, true) == bot);
    }
    for (int f = 0; f < 4; f++) {
        pixels[0] = 0;
        assert(wallpaper_apply(pixels, false, f));
        wallpaper_load();
        assert(wallpaper_get()[0] == ((f & 1) ? 0xc210 : 0x8000));
        assert(wallpaper_get()[N] == ((f & 2) ? 0xd294 : 0x8000));
    }
    assert(wallpaper_set(NULL));
    puts("PASS 32768 pastel colors per screen, mirrored and split snapshots, rotation and hinge "
         "gap");
    puts("PASS indexed and direct wallpapers, split screens, interrupted writes, restore and "
         "collisions");
}
