#include "../source/planar.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static int level(int n) { return n < 0 ? 0 : n >= 65536 ? 31 : n >> 11; }
static unsigned ref(int y, int u, int v)
{
    int l = 298 * (y - 16) + 128;
    return 0x8000 | level(l + 409 * v) | (level(l - 100 * u - 208 * v) << 5) |
           (level(l + 516 * u) << 10);
}
int main(void)
{
    for (int u = -128; u < 128; u++)
        for (int v = -128; v < 128; v++)
            for (int y = 0; y < 256; y++)
                assert(video_pixel(y, 409 * v, -100 * u - 208 * v, 516 * u) == ref(y, u, v));
    static uint8_t y[272 * 192], u[136 * 96], v[136 * 96];
    static uint16_t dst[256 * 192];
    for (unsigned j = 0; j < sizeof y; j++)
        y[j] = j * 7;
    for (unsigned j = 0; j < sizeof u; j++) {
        u[j] = j * 29;
        v[j] = j * 13;
    }
    for (unsigned w = 1; w <= 256; w++) {
        unsigned h = 1 + (w * 73 - 1) % 192, ox = (256 - w) / 2, oy = (192 - h) / 2;
        memset(dst, 0, sizeof dst);
        planar420(y, u, v, 272, 136, dst, w, h);
        for (unsigned r = 0; r < 192; r++)
            for (unsigned x = 0; x < 256; x++) {
                unsigned i = x - ox, k = r - oy;
                unsigned wanted = 0;
                if (i < w && k < h) {
                    unsigned c = k / 2 * 136 + i / 2;
                    wanted = ref(y[k * 272 + i], u[c] - 128, v[c] - 128);
                }
                assert(dst[r * 256 + x] == wanted);
            }
    }
    puts("PASS all 16777216 YUV values and 256 centered movie sizes with padded rows");
}
