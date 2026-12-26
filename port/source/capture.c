// Composite the two browser layers without taking a third VRAM bank.
#include "capture.h"
static unsigned pixel(const CaptureLayer *l, int x, int y)
{
    unsigned cell = l->map[(y / 8) * 32 + x / 8];
    unsigned u = (x & 7) ^ ((cell & 1024) ? 7 : 0);
    unsigned v = (y & 7) ^ ((cell & 2048) ? 7 : 0);
    unsigned tile = cell & 1023;
    if (tile < 768) {
        unsigned bits = l->tiles[tile * 16 + 2 * v + u / 4];
        unsigned color = (bits >> (4 * (u & 3))) & 15;
        if (color)
            return l->palette[((cell >> 12) * 16) + color];
    }
    return l->bitmap[y * 256 + x];
}
bool capture_write(FILE *out, const CaptureLayer layers[2])
{
    // Little-endian BMP with a DWORD-aligned, bottom-up 24-bit pixel array.
    const uint8_t header[54] = {'B', 'M', 54, 128, 4, 0, 0, 0, 0, 0,   54, 0, 0,
                                0,   40,  0,  0,   0, 0, 1, 0, 0, 128, 1,  0, 0,
                                1,   0,   24, 0,   0, 0, 0, 0, 0, 128, 4,  0};
    if (fwrite(header, 1, sizeof header, out) != sizeof header)
        return false;
    uint8_t row[256 * 3];
    for (int y = 383; y >= 0; y--) {
        for (int x = 0; x < 256; x++) {
            unsigned c = pixel(&layers[y / 192], x, y % 192);
            for (int i = 2; i >= 0; i--, c >>= 5)
                row[3 * x + i] = ((c & 31) << 3) | ((c & 31) >> 2);
        }
        if (fwrite(row, 1, sizeof row, out) != sizeof row)
            return false;
    }
    return !ferror(out);
}
