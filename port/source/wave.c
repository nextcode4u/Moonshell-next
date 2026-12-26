#include "wave.h"
#include <string.h>
#include <limits.h>

static unsigned le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

static uint32_t le32(const uint8_t *p) { return le16(p) | ((uint32_t)le16(p + 2) << 16); }

bool wave_open(FILE *file, Wave *out) { return wave_open_range(file, out, 0, UINT32_MAX); }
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
            if (le16(h) == 0xfffe) {
                uint8_t ext[24];
                static const uint8_t pcm[] = {1,   0, 0, 0,   0, 0,  16,  0,
                                              128, 0, 0, 170, 0, 56, 155, 113};
                if (len < 40 || fread(ext, 1, 24, file) != 24 || le16(ext) < 22 ||
                    le16(ext) > len - 18 || le16(ext + 2) > le16(h + 14) ||
                    memcmp(ext + 8, pcm, 16))
                    return false;
            } else if (le16(h) != 1)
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
            int16_t left = step == 1 ? (p[0] - 128) * 256 : (int16_t)le16(p + step - 2);
            *dst++ = left;
            *dst++ = w->channels == 1 ? left
                     : step == 1      ? (p[1] - 128) * 256
                                      : (int16_t)le16(p + 2 * step - 2);
        }
        done += got;
        if (got < n)
            break;
    }
    return done;
}
