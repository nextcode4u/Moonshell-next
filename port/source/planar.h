#pragma once
#include <stdint.h>

// The smallest and largest possible 8-bit YUV results after the shift are
// -35 and 66. Saturate with one small lookup per component.
static inline uint16_t video_pixel(unsigned y, int red, int green, int blue)
{
    static const uint8_t levels[102] = {
        [35] = 0, 1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16,
        17,       18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 31, 31,
        31,       31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31,
        31,       31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31};
    // Reuse the exact fixed-point luma term across all three channels.
#define Y(n) (298 * ((n) - 16) + 128 + (35 << 11))
#define Y4(n) Y(n), Y(n+1), Y(n+2), Y(n+3)
#define Y16(n) Y4(n), Y4(n+4), Y4(n+8), Y4(n+12)
#define Y64(n) Y16(n), Y16(n+16), Y16(n+32), Y16(n+48)
    static const int scaled[256] = {Y64(0), Y64(64), Y64(128), Y64(192)};
#undef Y64
#undef Y16
#undef Y4
#undef Y
    int luma = scaled[y];
    return 0x8000 | levels[(luma + red) >> 11] | (levels[(luma + green) >> 11] << 5) |
           (levels[(luma + blue) >> 11] << 10);
}

// Four neighbouring pixels share their Cb/Cr values. Keep the odd edges
// separate so padded MPEG pictures never write outside their visible bounds.
static inline void planar420(const uint8_t *y, const uint8_t *cb, const uint8_t *cr, unsigned pitch,
                             unsigned stride, uint16_t *out, unsigned width, unsigned height)
{
    out += ((192 - height) / 2) * 256 + (256 - width) / 2;
    for (unsigned r = 0; r < height; r += 2) {
        unsigned x = 0;
        if (r + 1 < height) {
            for (; x + 1 < width; x += 2) {
                int u = cb[x / 2] - 128, v = cr[x / 2] - 128;
                int red = 409 * v, green = -100 * u - 208 * v, blue = 516 * u;
                out[x] = video_pixel(y[x], red, green, blue);
                out[x + 1] = video_pixel(y[x + 1], red, green, blue);
                out[x + 256] = video_pixel(y[x + pitch], red, green, blue);
                out[x + 257] = video_pixel(y[x + pitch + 1], red, green, blue);
            }
        }
        for (; x < width; x++) {
            int u = cb[x / 2] - 128, v = cr[x / 2] - 128;
            int red = 409 * v, green = -100 * u - 208 * v, blue = 516 * u;
            out[x] = video_pixel(y[x], red, green, blue);
            if (r + 1 < height)
                out[x + 256] = video_pixel(y[x + pitch], red, green, blue);
        }
        if (r + 2 < height) {
            y += pitch * 2;
            cb += stride;
            cr += stride;
            out += 512;
        }
    }
}
