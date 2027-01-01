#include "wave.h"
#include <string.h>
#include <strings.h>
#include <limits.h>

static unsigned le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

static uint32_t le32(const uint8_t *p) { return le16(p) | ((uint32_t)le16(p + 2) << 16); }

static unsigned be16(const uint8_t *p) { return p[0] * 256 + p[1]; }
static uint32_t be32(const uint8_t *p) { return be16(p) * 65536u + be16(p + 2); }
static bool pcm_valid(Wave *w)
{
    if (!w->rate || w->rate < 8000 || w->rate > 48000 || !w->bytes ||
        (w->channels != 1 && w->channels != 2) ||
        (w->bits != 8 && w->bits != 16 && w->bits != 24 && w->bits != 32))
        return false;
    w->stride = w->channels * w->bits / 8;
    return !(w->bytes % w->stride);
}

static bool sun_pcm(FILE *file, Wave *out, unsigned size)
{
    uint8_t b[24];
    if (fseek(file, 0, SEEK_SET) || fread(b, 1, sizeof b, file) != sizeof b)
        return false;
    unsigned encoding = be32(b + 12);
    if (encoding < 2 || encoding > 5)
        return false;
    Wave w = {.rate = be32(b + 16),
              .channels = be32(b + 20),
              .bits = (encoding - 1) * 8,
              .start = be32(b + 4),
              .bytes = be32(b + 8),
              .big = true,
              .signed_byte = true};
    if (w.start < 24 || w.start >= size)
        return false;
    if (w.bytes == UINT32_MAX)
        w.bytes = size - w.start;
    if (w.bytes > size - w.start || !pcm_valid(&w) || fseek(file, w.start, SEEK_SET))
        return false;
    *out = w;
    return true;
}

static bool aiff_pcm(FILE *file, Wave *out, unsigned size, const uint8_t *header)
{
    bool compressed = !memcmp(header + 8, "AIFC", 4);
    if (!compressed && memcmp(header + 8, "AIFF", 4))
        return false;
    unsigned limit = be32(header + 4);
    if (limit < 4 || limit > size - 8)
        return false;
    limit += 8;
    Wave w = {.big = true, .signed_byte = true};
    unsigned frames = 0;
    uint8_t b[22];
    for (unsigned at = 12; at <= limit && limit - at >= 8;) {
        if (fseek(file, at, SEEK_SET) || fread(b, 1, 8, file) != 8)
            return false;
        unsigned len = be32(b + 4);
        at += 8;
        if (len > limit - at)
            return false;
        if (!memcmp(b, "COMM", 4)) {
            size_t n = compressed ? 22 : 18;
            if (frames || len < n || fread(b, 1, n, file) != n)
                return false;
            w.channels = be16(b);
            frames = be32(b + 2);
            w.bits = be16(b + 6);
            // Only integer rates in the player's native range are supported.
            unsigned exponent = be16(b + 8);
            if (exponent < 16383 + 12 || exponent > 16383 + 15 || !(b[10] & 128) || be32(b + 14))
                return false;
            unsigned shift = 16383 + 31 - exponent;
            if (be32(b + 10) & ((1u << shift) - 1))
                return false;
            w.rate = be32(b + 10) >> shift;
            if (compressed) {
                if (!memcmp(b + 18, "sowt", 4))
                    w.big = false;
                else if (memcmp(b + 18, "NONE", 4) && memcmp(b + 18, "twos", 4))
                    return false;
            }
        } else if (!memcmp(b, "SSND", 4)) {
            if (w.start || len < 8 || fread(b, 1, 8, file) != 8 || be32(b) > len - 8)
                return false;
            w.start = at + 8 + be32(b);
            w.bytes = len - 8 - be32(b);
        }
        if (frames && w.start) {
            if (!pcm_valid(&w) || frames > w.bytes / w.stride || fseek(file, w.start, SEEK_SET))
                return false;
            w.bytes = frames * w.stride;
            *out = w;
            return true;
        }
        at += len + (len & 1);
    }
    return false;
}

bool pcm_extension(const char *ext)
{
    return ext &&
           (!strcasecmp(ext, ".wav") || !strcasecmp(ext, ".wave") || !strcasecmp(ext, ".aiff") ||
            !strcasecmp(ext, ".aif") || !strcasecmp(ext, ".aifc") || !strcasecmp(ext, ".au") ||
            !strcasecmp(ext, ".snd"));
}
bool wave_open(FILE *file, Wave *out)
{
    uint8_t b[12];
    if (fseek(file, 0, SEEK_END))
        return false;
    long n = ftell(file);
    if (n < 12 || n > INT32_MAX || fseek(file, 0, SEEK_SET) || fread(b, 1, 12, file) != 12)
        return false;
    if (!memcmp(b, "FORM", 4))
        return aiff_pcm(file, out, n, b);
    if (!memcmp(b, ".snd", 4))
        return sun_pcm(file, out, n);
    return wave_open_range(file, out, 0, UINT32_MAX);
}
bool wave_open_range(FILE *file, Wave *out, unsigned base, unsigned bound)
{
    uint8_t h[16];
    Wave w = {0};
    if (fseek(file, 0, SEEK_END))
        return false;
    long size = ftell(file);
    if (size < 12 || base > (unsigned long)size - 12 || bound < 12 || fseek(file, base, SEEK_SET) ||
        fread(h, 1, 12, file) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4))
        return false;
    uint32_t riff = le32(h + 4);
    if (riff < 4 || riff > size - base - 8 || riff > bound - 8 || riff > UINT32_MAX - base - 8)
        return false;
    uint32_t end = base + riff + 8;
    for (uint32_t pos = base + 12; end - pos >= 8;) {
        if (fseek(file, pos, SEEK_SET) || fread(h, 1, 8, file) != 8)
            return false;
        uint32_t len = le32(h + 4);
        pos += 8;
        if (len > end - pos)
            return false;
        if (!memcmp(h, "fmt ", 4)) {
            if (len < 16 || fread(h, 1, 16, file) != 16)
                return false;
            unsigned codec = le16(h);
            if (codec == 0xfffe) {
                uint8_t ext[24];
                static const uint8_t pcm[] = {1,   0, 0, 0,   0, 0,  16,  0,
                                              128, 0, 0, 170, 0, 56, 155, 113};
                if (len < 40 || fread(ext, 1, 24, file) != 24 || le16(ext) < 22 ||
                    le16(ext) > len - 18 || le16(ext + 2) > le16(h + 14) ||
                    memcmp(ext + 10, pcm + 2, 14))
                    return false;
                codec = le16(ext + 8);
                if (codec == 3 && le16(ext + 2) != 32)
                    return false;
            }
            w.floating = codec == 3;
            if (w.floating ? le16(h + 14) != 32 : codec != 1)
                return false;
            w.channels = le16(h + 2);
            w.rate = le32(h + 4);
            w.stride = le16(h + 12);
            w.bits = le16(h + 14);
            if ((w.channels != 1 && w.channels != 2) ||
                (w.bits != 8 && w.bits != 16 && w.bits != 24 && w.bits != 32) || w.rate < 8000 ||
                w.rate > 48000 || w.stride != w.channels * w.bits / 8 ||
                le32(h + 8) != w.rate * w.stride)
                return false;
        } else if (!memcmp(h, "data", 4)) {
            if (!w.stride || !len || len % w.stride)
                return false;
            w.start = pos;
            w.bytes = len;
            *out = w;
            return true;
        }
        pos += len;
        if (pos == end)
            break;
        pos += len & 1;
    }
    return false;
}

// Convert normalized IEEE float samples without software floating point on ARM9.
// Silence invalid samples and saturate over-range values.
static int16_t sample(const uint8_t *p, unsigned step, const Wave *w)
{
    if (step == 1 && w->signed_byte)
        return (int8_t)p[0] * 256;
    if (step > 1 && w->big)
        return (int16_t)be16(p);
    if (!w->floating)
        return step == 1 ? (p[0] - 128) * 256 : (int16_t)le16(p + step - 2);
    uint32_t word = le32(p);
    unsigned exponent = word >> 23 & 255;
    if (exponent == 255 || exponent < 112)
        return 0;
    if (exponent >= 127)
        return word >> 31 ? -32768 : 32767;
    int value = ((word & 0x7fffff) | 0x800000) >> (135 - exponent);
    return word >> 31 ? -value : value;
}

unsigned wave_read(FILE *file, const Wave *w, uint32_t frame, int16_t *dst, unsigned count)
{
    static uint8_t raw[2048];
    unsigned total = w->bytes / w->stride;
    if (frame >= total)
        return 0;
    if (count > total - frame)
        count = total - frame;
    unsigned done = 0;
    while (done < count) {
        unsigned n = count - done;
        if (n > sizeof(raw) / w->stride)
            n = sizeof(raw) / w->stride;
        unsigned got = fread(raw, w->stride, n, file);
        for (unsigned i = 0; i < got; i++) {
            const uint8_t *p = raw + i * w->stride;
            // Extensible PCM stores the significant bits left aligned.
            unsigned step = w->bits / 8;
            int16_t left = sample(p, step, w);
            *dst++ = left;
            *dst++ = w->channels == 1 ? left : sample(p + step, step, w);
        }
        done += got;
        if (got < n)
            break;
    }
    return done;
}

void wave_cancel(WaveChain *chain)
{
    if (chain->stream)
        fclose(chain->stream);
    *chain = (WaveChain){0};
}

bool wave_prepare(WaveChain *chain, const char *path, unsigned rate, int id)
{
    wave_cancel(chain);
    if (id < 0 || !path)
        return false;
    chain->stream = fopen(path, "rb");
    if (!chain->stream || !wave_open(chain->stream, &chain->next) || chain->next.rate != rate) {
        wave_cancel(chain);
        return false;
    }
    chain->id = id;
    return true;
}

unsigned wave_continue(WaveChain *chain, FILE **file, Wave *wave, unsigned *position, int16_t *dst,
                       unsigned count)
{
    unsigned got = wave_read(*file, wave, *position, dst, count);
    *position += got;
    if (got == count || !chain->stream || ferror(*file) || *position != wave->bytes / wave->stride)
        return got;
    fclose(*file);
    *file = chain->stream;
    chain->stream = NULL;
    *wave = chain->next;
    chain->changed = chain->id + 1;
    *position = wave_read(*file, wave, 0, dst + got * 2, count - got);
    return got + *position;
}
