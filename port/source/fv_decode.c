// Portable FVDS bitstream reader. Words are little-endian, bits MSB first.
// See port/DEPENDENCIES.md for the encoder revision used as format reference.
#include "fv.h"
#include <string.h>
typedef struct {
    const uint8_t *src;
    unsigned left, acc, n;
    bool bad;
} Bits;
static inline unsigned peek(Bits *b, unsigned n)
{
    if (b->n < n && b->left >= 2) {
        b->acc |= (unsigned)(b->src[0] + 256 * b->src[1]) << (16 - b->n);
        b->left -= 2;
        b->src += 2;
        b->n += 16;
    }
    return b->acc >> (32 - n);
}
static inline unsigned get(Bits *b, unsigned n)
{
    unsigned value = peek(b, n);
    if (b->n < n) {
        b->bad = true;
        return 0;
    }
    b->n -= n;
    b->acc <<= n;
    return value;
}
static int delta(Bits *b)
{
    unsigned n = 0;
    while (!get(b, 1)) {
        if (++n > 11 || b->bad) {
            b->bad = true;
            return 0;
        }
    }
    int v = (1 << n) + (n ? get(b, n) : 0);
    return v & 1 ? -(v >> 1) : v >> 1;
}
static uint16_t vlc[4096];
static uint8_t levels[128], runs[128];
static void prepare(void)
{
    static const uint16_t codes[][2] = {
#include "fv_codes.inc"
    };
    for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        unsigned key = codes[i][0], v = codes[i][1], count = 1u << (13 - (v & 15));
        unsigned end = (v >> 15) * 64, run = v >> 9 & 63, level = v >> 4 & 31;
        for (unsigned j = 0; j < count; j++)
            vlc[key + j] = v;
        if (level > levels[end + run])
            levels[end + run] = level;
        if (run + 1 > runs[end + level])
            runs[end + level] = run + 1;
    }
}
static bool coefficients(Bits *b, int *out)
{
    memset(out, 0, 64 * sizeof(int));
    unsigned at = 0;
    for (;;) {
        unsigned run, last;
        int value;
        unsigned escape = 0;
        if (peek(b, 7) == 3) {
            get(b, 7);
            escape = get(b, 1) ? 2 + get(b, 1) : 1;
        }
        if (escape == 3) {
            last = get(b, 1);
            run = get(b, 6);
            value = get(b, 12);
            if (value >= 2048)
                value -= 4096;
        } else {
            unsigned v = vlc[peek(b, 12)];
            if (!v)
                return false;
            unsigned sign = get(b, v & 15) & 1;
            last = v >> 15;
            run = v >> 9 & 63;
            value = v >> 4 & 31;
            if (escape == 1)
                value += levels[last * 64 + run];
            if (escape == 2)
                run += runs[last * 64 + value];
            if (sign)
                value = -value;
        }
        at += run;
        if (at >= 64 || b->bad)
            return false;
        out[at++] = value;
        if (last)
            return true;
    }
}
static int median(int a, int b, int c)
{
    if (a > b) {
        int t = a;
        a = b;
        b = t;
    }
    return c < a ? a : c > b ? b : c;
}
static int predict(const int16_t *v, int x, int y)
{
    if (!y)
        return x ? v[-1] : 0;
    if (!x)
        return v[-32] > v[-31] ? v[-32] : v[-31];
    if (x == 31)
        return v[-32] > v[-1] ? v[-32] : v[-1];
    return median(v[-1], v[-32], v[-31]);
}
static unsigned clamp(int a) { return a < 0 ? 0 : a > 31 ? 31 : a; }
static unsigned limit(int a, int n) { return a < 0 ? 0 : a >= n ? n - 1 : a; }
static uint16_t avg(uint16_t a, uint16_t b)
{
    // The FV half-pixel predictor rounds up only for two nonzero components.
    unsigned result = 0;
    for (int shift = 0; shift <= 10; shift += 5) {
        unsigned u = (a >> shift) & 31, v = (b >> shift) & 31;
        result |= ((u + v + (u && v)) >> 1) << shift;
    }
    return result;
}
static void motion(uint16_t *block, const uint16_t *prev, int x, int y, int h)
{
    int dx = x & 1, dy = y & 1;
    x >>= 1;
    y >>= 1;
    if (!dx && !dy && x >= 0 && x <= 248 && y >= 0 && y <= h - 8) {
        for (int i = 0; i < 8; i++)
            memcpy(block + 8 * i, prev + (y + i) * 256 + x, 16);
        return;
    }
    for (int j = 0; j < 8; j++) {
        const uint16_t *a = prev + 256 * limit(y + j, h), *b = prev + 256 * limit(y + j + dy, h);
        for (int i = 0; i < 8; i++) {
            unsigned l = limit(x + i, 256), r = limit(x + i + dx, 256);
            // A diagonal vector blends opposite corners, not four neighbors.
            block[j * 8 + i] = (dx || dy) ? avg(a[l], b[r]) : a[l];
        }
    }
}
static void apply(uint16_t *block, int *d, unsigned shift, bool intra)
{
    static const int off[] = {0, 2, 16, 18};
    for (int i = 0; i < 16; i++) {
        int xy = (i & 1) + (i & 2) * 4 + (i & 4) + (i & 8) * 4;
        int prior = xy - (i & 1 ? 1 : i & 2 ? 8 : i & 4 ? 4 : 32);
        int a = 16 + d[i] * 32, b = d[i + 16] * 23, c = d[i + 32] * 23, e = d[i + 48] * 64;
        int diff[] = {a + b + c + e, a + b - c - e, a - b + c - e, a - b - c + e};
        for (int j = 0; j < 4; j++) {
            int k = xy + off[j];
            int base = !intra       ? block[k] >> shift
                       : i          ? block[prior + off[j]] >> shift
                       : shift == 5 ? 0
                                    : block[k] >> 5;
            unsigned color = clamp((base & 31) + (diff[j] >> 5));
            block[k] = (block[k] & ~(31u << shift)) | (color << shift);
        }
    }
}
bool fv_decode(const uint8_t *data, unsigned size, unsigned h, uint16_t *dst, const uint16_t *prev)
{
    if (!data || !dst || !size || (size & 1) || size > 65532 || !h || h > 192 || (h & 7))
        return false;
    if (!vlc[2048])
        prepare();
    Bits b = {.src = data, .left = size};
    bool p = get(&b, 1);
    int16_t vec[2][768];
    if (!p)
        get(&b, 6);
    else {
        if (!prev)
            return false;
        for (int i = 0; i < (int)h * 4; i++) {
            bool same = get(&b, 1);
            for (unsigned k = 0; k < 2; k++) {
                int v = predict(&vec[k][i], i % 32, i / 32) + (same ? 0 : delta(&b));
                if (b.bad || v < -512 || v > 512)
                    return false;
                vec[k][i] = v;
            }
        }
        b.n = b.acc = 0;
    }
    int dc = 0;
    for (unsigned y = 0; y < h; y += 8)
        for (unsigned x = 0; x < 256; x += 8) {
            unsigned idx = y * 4 + x / 8;
            bool intra = !p || get(&b, 1);
            // An unchanged block needs neither residual planes nor interpolation.
            if (!intra && !vec[0][idx] && !vec[1][idx] && !peek(&b, 3)) {
                get(&b, 3);
                if (b.bad)
                    return false;
                for (unsigned j = 0; j < 8; j++) {
                    unsigned at = 256 * (y + j) + x;
                    memcpy(dst + at, prev + at, 16);
                }
                continue;
            }
            uint16_t block[64];
            if (intra)
                memset(block, 0, sizeof block);
            else
                motion(block, prev, 2 * (int)x + vec[0][idx], 2 * (int)y + vec[1][idx], h);
            for (int k = 0; k < 3; k++) {
                if (!intra && !get(&b, 1))
                    continue;
                int d[64];
                if (!coefficients(&b, d))
                    return false;
                if (!p && !k) {
                    dc += d[0];
                    if (dc < -2048 || dc > 2047)
                        return false;
                    d[0] = dc;
                }
                apply(block, d, k == 0 ? 5 : k == 1 ? 0 : 10, intra);
            }
            if (b.bad)
                return false;
            for (unsigned j = 0; j < 8; j++)
                for (unsigned i = 0; i < 8; i++)
                    dst[256 * (y + j) + x + i] = block[j * 8 + i] | 0x8000;
        }
    return b.left <= 2;
}
