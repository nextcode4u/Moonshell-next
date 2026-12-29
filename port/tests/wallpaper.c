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
int main(void)
{
    assert(!mkdir("walls", 0777));
    original(1);
    original(2);
    wallpaper_load();
    assert(!wallpaper_get());
    for (int i = 0; i < N; i++)
        pixels[i] = i;
    assert(wallpaper_set(pixels));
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
    puts("PASS indexed and direct wallpapers, split screens, interrupted writes, restore and "
         "collisions");
}
