// SPDX-License-Identifier: LGPL-2.1-or-later
// TTA1 streaming decoder for MoonShell. Predictor and Rice decoding adapted
// from FFmpeg n7.1 libavcodec/tta.c and ttadsp.c.
// Copyright (c) 2006 Alex Beregszaszi
// Distributed without warranty. See port/tta-LICENSE.txt.
#include "tta.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

typedef struct {
    uint32_t history[8], adjust[8], coeff[8], sum[2], prev;
    int32_t error;
    unsigned k[2];
} Channel;
typedef struct {
    FILE *f;
    uint32_t *offsets, total, span, pos, end, crc, packed, unread;
    unsigned depth, channels, bits, index, available;
    uint8_t input[4096];
    Channel c[2];
    bool failed;
} Decoder;
static Decoder *s;
static uint32_t table[256];
static uint32_t le(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint32_t crc32_byte(uint32_t crc, unsigned byte)
{
    return (crc >> 8) ^ table[(crc ^ byte) & 255];
}
static bool checksum(FILE *f, uint32_t crc)
{
    uint8_t buf[4];
    return fread(buf, 1, 4, f) == 4 && le(buf) == ~crc;
}
void tta_close(void)
{
    if (s)
        free(s->offsets);
    free(s);
    s = NULL;
}
bool tta_open(FILE *f, unsigned *rate, unsigned *frames)
{
    tta_close();
    for (unsigned i = 0; i < 256; i++) {
        uint32_t v = i;
        for (int j = 0; j < 8; j++)
            v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
        table[i] = v;
    }
    uint8_t h[18];
    if (fseek(f, 0, SEEK_END))
        return false;
    long size = ftell(f);
    if (size < 30 || size > INT_MAX)
        return false;
    rewind(f);
    if (fread(h, 1, 10, f) != 10)
        return false;
    unsigned base = 0;
    if (!memcmp(h, "ID3", 3)) {
        for (int i = 6; i < 10; i++) {
            if (h[i] & 128)
                return false;
            base = 128 * base + h[i];
        }
        base += 10;
    }
    if (fseek(f, base, SEEK_SET) || fread(h, 1, 18, f) != 18 || memcmp(h, "TTA1", 4) || h[4] != 1 ||
        h[5] || !h[6] || h[6] > 2 || h[7] || (h[8] != 8 && h[8] != 16 && h[8] != 24) || h[9])
        return false;
    unsigned hz = le(h + 10), total = le(h + 14), crc = ~0u;
    if (hz < 8000 || hz > 48000 || !total)
        return false;
    for (int i = 0; i < 18; i++)
        crc = crc32_byte(crc, h[i]);
    if (!checksum(f, crc))
        return false;
    unsigned span = hz * 256 / 245, blocks = 1 + (total - 1) / span;
    if (blocks > 32768)
        return false;
    s = calloc(1, sizeof *s);
    if (!s)
        return false;
    s->offsets = malloc((blocks + 1) * sizeof(uint32_t));
    if (!s->offsets)
        goto fail;
    unsigned offset = base + 26 + 4 * blocks;
    crc = ~0u;
    for (unsigned i = 0; i < blocks; i++) {
        uint8_t buf[4];
        if (fread(buf, 1, 4, f) != 4)
            goto fail;
        unsigned length = le(buf);
        if (length < 5 || length > 1024 * 1024 || offset > (unsigned)size ||
            length > (unsigned)size - offset)
            goto fail;
        for (int j = 0; j < 4; j++)
            crc = crc32_byte(crc, buf[j]);
        s->offsets[i] = offset;
        offset += length;
    }
    if (!checksum(f, crc))
        goto fail;
    s->offsets[blocks] = offset;
    s->span = span;
    s->total = total;
    s->channels = h[6];
    s->depth = h[8];
    s->f = f;
    *rate = hz;
    *frames = total;
    return true;
fail:
    tta_close();
    return false;
}
static bool begin(void)
{
    unsigned i = s->pos / s->span, offset = s->offsets[i];
    if (fseek(s->f, offset, SEEK_SET))
        return false;
    s->unread = s->offsets[i + 1] - offset - 4;
    s->end = s->total - s->pos < s->span ? s->total : s->pos + s->span;
    s->bits = s->packed = s->index = s->available = 0;
    s->crc = ~0u;
    memset(s->c, 0, sizeof s->c);
    for (int j = 0; j < 2; j++)
        for (int t = 0; t < 2; t++) {
            s->c[j].sum[t] = 16384;
            s->c[j].k[t] = 10;
        }
    return true;
}
static inline bool refill(void)
{
    if (s->index == s->available) {
        unsigned n = s->unread > sizeof s->input ? sizeof s->input : s->unread;
        if (!n || fread(s->input, 1, n, s->f) != n)
            return false;
        s->index = 0;
        s->available = n;
        s->unread -= n;
    }
    unsigned b = s->input[s->index++];
    s->crc = crc32_byte(s->crc, b);
    s->packed |= b << s->bits;
    s->bits += 8;
    return true;
}
static inline void adapt(Channel *c, int i, uint32_t n)
{
    unsigned k = c->k[i];
    uint32_t mean = c->sum[i] - (c->sum[i] >> 4) + n;
    c->sum[i] = mean;
    if (k && mean < (1u << (k + 4)))
        c->k[i]--;
    else if (k < 24 && mean > (1u << (k + 5)))
        c->k[i]++;
}
static inline bool sample(Channel *c, int32_t *out)
{
    unsigned u = 0;
    while (true) {
        if (!s->bits && !refill())
            return false;
        unsigned ones = __builtin_ctz(~s->packed);
        s->packed >>= ones;
        s->bits -= ones;
        u += ones;
        if (u > 65536)
            return false;
        if (s->bits)
            break;
    }
    s->bits--;
    s->packed >>= 1;
    unsigned k = c->k[u != 0];
    while (s->bits < k)
        if (!refill())
            return false;
    unsigned code = s->packed & ((1u << k) - 1);
    s->packed >>= k;
    s->bits -= k;
    if (u) {
        if ((u - 1) > (UINT_MAX >> k))
            return false;
        code |= (u - 1) << k;
        adapt(c, 1, code);
        code += 1u << c->k[0];
    }
    adapt(c, 0, code);
    uint32_t residual = (code & 1) ? (code >> 1) + 1 : 0u - (code >> 1);
    unsigned shift = s->depth == 16 ? 9 : 10;
    uint32_t dot = 1u << (shift - 1);
    for (int i = 0; i < 8; i++) {
        if (c->error)
            c->coeff[i] += c->error < 0 ? 0u - c->adjust[i] : c->adjust[i];
        dot += c->coeff[i] * c->history[i];
    }
    c->error = (int32_t)residual;
    uint32_t filtered = residual + ((int32_t)dot >> shift);
    for (int i = 0; i < 4; i++) {
        c->history[i] = c->history[i + 1];
        c->adjust[i] = c->adjust[i + 1];
    }
    for (int i = 4; i < 8; i++) {
        unsigned step = i == 4 ? 1 : i == 7 ? 4 : 2;
        c->adjust[i] = (int32_t)c->history[i] < 0 ? 0u - step : step;
    }
    uint32_t delta = filtered - c->history[7];
    c->history[4] = delta - c->history[6] - c->history[5];
    c->history[5] = delta - c->history[6];
    c->history[6] = delta;
    c->history[7] = filtered;
    unsigned order = s->depth == 8 ? 4 : 5;
    c->prev = filtered + c->prev - ((int32_t)c->prev >> order) - !!(c->prev & ((1u << order) - 1));
    *out = (int32_t)c->prev;
    return true;
}
unsigned tta_read(int16_t *dst, unsigned frames)
{
    if (!s || s->failed)
        return 0;
    unsigned n = 0;
    while (n < frames && s->pos < s->total) {
        int32_t a, b;
        if ((s->pos == s->end && !begin()) || !sample(&s->c[0], &a))
            goto error;
        if (s->channels == 2) {
            if (!sample(&s->c[1], &b))
                goto error;
            b = (uint32_t)b + a / 2;
            a = (uint32_t)b - a;
        } else
            b = a;
        if (++s->pos == s->end &&
            (s->unread || s->index != s->available || !checksum(s->f, s->crc)))
            goto error;
        if (dst) {
            if (s->depth == 8) {
                a = (int8_t)a * 256;
                b = (int8_t)b * 256;
            }
            if (s->depth == 24) {
                a >>= 8;
                b >>= 8;
            }
            *dst++ = a;
            *dst++ = b;
        }
        n++;
    }
    return n;
error:
    s->failed = true;
    return n;
}
bool tta_seek(unsigned position)
{
    if (!s || position >= s->total)
        return false;
    unsigned skip = position % s->span;
    s->failed = false;
    s->pos = s->end = position - skip;
    return tta_read(NULL, skip) == skip;
}
