// Bounded 16-bit ALAC subset. One single-channel or channel-pair element per sample.
// Format reference: Apple's ALAC codec, c38887c (ag_dec, dp_dec and matrix_dec).
#include "alac.h"
#include <stdlib.h>
#include <string.h>
typedef struct {
    const uint8_t *buf;
    unsigned pos, bits;
    bool bad;
} Bits;
static uint32_t take(Bits *b, unsigned n)
{
    if (n > b->bits - b->pos) {
        b->bad = true;
        return 0;
    }
    uint32_t v = 0;
    while (n) {
        unsigned left = 8 - (b->pos & 7), k = n > left ? left : n;
        v = (v << k) | ((b->buf[b->pos >> 3] >> (left - k)) & ((1u << k) - 1));
        n -= k;
        b->pos += k;
    }
    return v;
}
Alac *alac_new(const uint8_t *cookie)
{
    Bits b = {cookie, 0, 192, false};
    unsigned frames = take(&b, 32);
    if (!frames || frames > 4096 || take(&b, 8) || take(&b, 8) != 16 || take(&b, 24) != 0x280a0e)
        return NULL;
    unsigned channels = take(&b, 8);
    b.pos = 160;
    unsigned rate = take(&b, 32);
    if (!channels || channels > 2 || rate < 8000 || rate > 48000)
        return NULL;
    Alac *s = calloc(1, sizeof *s);
    if (s) {
        s->frames = frames;
        s->channels = channels;
        s->rate = rate;
    }
    return s;
}
static unsigned rice(Bits *b, unsigned k, unsigned width)
{
    unsigned prefix = 0;
    while (prefix < 9 && take(b, 1))
        prefix++;
    if (prefix == 9)
        return take(b, width);
    if (k == 1)
        return prefix;
    unsigned suffix = take(b, k);
    if (suffix < 2 && !b->bad)
        b->pos--;
    return prefix * ((1u << k) - 1) + (suffix >= 2 ? suffix - 1 : 0);
}
static int32_t narrow(uint32_t value, unsigned width)
{
    unsigned shift = 32 - width;
    return (int32_t)(value << shift) >> shift;
}
typedef struct {
    int16_t tap[32];
    unsigned order, shift, adapt;
} Predictor;
static bool channel(Bits *b, Predictor *p, int32_t *x, unsigned n, unsigned width)
{
    unsigned history = 10, bias = 0;
    for (unsigned i = 0; i < n;) {
        unsigned k = 31 - __builtin_clz((history >> 9) + 3);
        unsigned code = rice(b, k > 14 ? 14 : k, width);
        if (b->bad)
            return false;
        unsigned u = code + bias;
        x[i++] = (int32_t)((u >> 1) ^ -(u & 1));
        history = code > 65535 ? 65535 : history + p->adapt * u - ((history * p->adapt) >> 9);
        bias = 0;
        if (history < 128 && i < n) {
            unsigned run =
                rice(b, (history ? __builtin_clz(history) : 32) - 24 + ((history + 16) >> 6), 16);
            if (b->bad || run > n - i)
                return false;
            memset(x + i, 0, run * sizeof *x);
            i += run;
            history = 0;
            bias = 1;
        }
    }
    unsigned order = p->order;
    if (!order)
        return true;
    for (unsigned i = 1; i < n; i++) {
        if (order == 31 || i <= order) {
            x[i] = narrow(x[i] + (unsigned)x[i - 1], width);
            continue;
        }
        int base = x[i - order - 1], residual = x[i];
        uint32_t prediction = 1u << (p->shift - 1);
        for (unsigned j = 0; j < order; j++)
            prediction += (unsigned)p->tap[j] * (x[i - 1 - j] - base);
        x[i] = narrow((unsigned)base + residual + ((int32_t)prediction >> p->shift), width);
        int sign = (residual > 0) - (residual < 0);
        for (unsigned j = order; j && residual * sign > 0; j--) {
            int diff = base - x[i - j], step = sign * ((diff > 0) - (diff < 0));
            p->tap[j - 1] -= step;
            residual -= ((step * diff) >> p->shift) * (int)(order - j + 1);
        }
    }
    return true;
}
unsigned alac_decode(Alac *s, unsigned size)
{
    if (size > sizeof s->packet)
        return 0;
    Bits b = {s->packet, 0, size * 8, false};
    unsigned ch = s->channels;
    if (take(&b, 3) != ch - 1)
        return 0;
    take(&b, 4);
    if (take(&b, 12))
        return 0;
    unsigned partial = take(&b, 1);
    if (take(&b, 2))
        return 0;
    unsigned raw = take(&b, 1);
    unsigned n = partial ? take(&b, 32) : s->frames;
    if (!n || n > s->frames)
        return 0;
    if (raw) {
        for (unsigned j = 0; j < n * ch; j++)
            s->pcm[j] = take(&b, 16);
    } else {
        unsigned shift = take(&b, 8);
        int weight = (int8_t)take(&b, 8);
        if (shift > 31)
            return 0;
        Predictor ps[2];
        for (unsigned c = 0; c < ch; c++) {
            Predictor *p = ps + c;
            if (take(&b, 4))
                return 0;
            p->shift = take(&b, 4);
            p->adapt = 10 * take(&b, 3);
            p->order = take(&b, 5);
            if (p->order && p->order != 31 && !p->shift)
                return 0;
            for (unsigned j = 0; j < p->order; j++)
                p->tap[j] = take(&b, 16);
        }
        for (unsigned c = 0; c < ch; c++)
            if (!channel(&b, ps + c, s->plane[c], n, 15 + ch))
                return 0;
        for (unsigned i = 0; i < n; i++) {
            int left = s->plane[0][i], right = s->plane[1][i];
            if (ch == 2 && weight) {
                left += right - ((weight * right) >> shift);
                right = left - right;
            }
            s->pcm[ch * i] = left;
            if (ch == 2)
                s->pcm[ch * i + 1] = right;
        }
    }
    return take(&b, 3) == 7 && !b.bad ? n : 0;
}
