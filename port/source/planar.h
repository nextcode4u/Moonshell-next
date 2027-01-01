#pragma once
#include <stdint.h>
static inline unsigned component(int n) { return n <= 0 ? 0 : n >= 65536 ? 31 : (unsigned)n >> 11; }
static inline void planar420(const uint8_t *y, const uint8_t *cb, const uint8_t *cr, unsigned pitch,
                             unsigned stride, uint16_t *out, unsigned width, unsigned height)
{
    out += ((192 - height) / 2) * 256 + (256 - width) / 2;
    for (unsigned r = 0; r < height; r++) {
        for (unsigned x = 0; x < width; x += 2) {
            unsigned index = (r / 2) * stride + x / 2;
            int u = cb[index] - 128, v = cr[index] - 128;
            int red = 409 * v + 128, green = 128 - 100 * u - 208 * v, blue = 516 * u + 128;
            for (unsigned j = x; j < x + 2; j++) {
                int luma = 298 * (y[j] - 16);
                out[j] = 0x8000 | component(luma + red) | (component(luma + green) << 5) |
                         (component(luma + blue) << 10);
            }
        }
        y += pitch;
        out += 256;
    }
}
