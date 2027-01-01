// Classic single-RIFF AVI. One MJPEG stream and optional interleaved signed PCM.
// Separate cursors let audio prefetch run without moving the video decoder.
#include "avi.h"
#include <stdlib.h>
#include <string.h>
#include "../stb/stb_image.h"
typedef struct {
    unsigned next, number, left;
} Cursor;
static struct {
    unsigned width, height, scale, fps, frames, hz, channels, start, end, samples, streams;
    Cursor audio, video;
    bool failed;
} a;
static unsigned u16(const uint8_t *p) { return p[0] + 256 * p[1]; }
static unsigned u32(const uint8_t *p) { return u16(p) + 65536u * u16(p + 2); }
static bool read_at(FILE *f, unsigned at, void *buf, unsigned size)
{
    return !fseek(f, at, SEEK_SET) && fread(buf, 1, size, f) == size;
}
typedef struct {
    uint8_t tag[4];
    unsigned pos, size;
} Chunk;
static bool chunk(FILE *f, unsigned *next, unsigned end, Chunk *c)
{
    uint8_t h[8];
    if (*next > end || end - *next < 8 || !read_at(f, *next, h, 8))
        return false;
    memcpy(c->tag, h, 4);
    c->pos = *next + 8;
    c->size = u32(h + 4);
    if (c->size > end - c->pos)
        return false;
    *next = c->pos + c->size + (c->size & 1);
    return *next <= end;
}
static bool streams(FILE *f, unsigned at, unsigned end)
{
    Chunk c;
    uint8_t b[48];
    while (at < end) {
        if (!chunk(f, &at, end, &c))
            return false;
        if (memcmp(c.tag, "LIST", 4))
            continue;
        if (c.size < 4 || !read_at(f, c.pos, b, 4))
            return false;
        if (memcmp(b, "strl", 4))
            continue;
        if (a.streams >= 2)
            return false;
        bool audio = a.streams++, header = false, format = false;
        unsigned sub = c.pos + 4, limit = c.pos + c.size;
        while (sub < limit) {
            Chunk s;
            if (!chunk(f, &sub, limit, &s))
                return false;
            if (!memcmp(s.tag, "strh", 4)) {
                if (header || s.size < 48 || !read_at(f, s.pos, b, 48) ||
                    memcmp(b, audio ? "auds" : "vids", 4) || u32(b + 28))
                    return false;
                header = true;
                if (!audio) {
                    a.scale = u32(b + 20);
                    a.fps = u32(b + 24);
                    a.frames = u32(b + 32);
                    if (!a.scale || a.scale > 1000000 || a.fps < a.scale || a.fps > 15 * a.scale ||
                        !a.frames || a.frames > 1000000)
                        return false;
                }
            } else if (!memcmp(s.tag, "strf", 4)) {
                unsigned need = audio ? 16 : 40;
                if (format || s.size < need || !read_at(f, s.pos, b, need))
                    return false;
                format = true;
                if (audio) {
                    a.hz = u32(b + 4);
                    a.channels = u16(b + 2);
                    if (u16(b) != 1 || u16(b + 14) != 16 || !a.channels || a.channels > 2 ||
                        u16(b + 12) != 2 * a.channels || a.hz < 8000 || a.hz > 48000)
                        return false;
                } else {
                    a.width = u32(b + 4);
                    a.height = u32(b + 8);
                    if (memcmp(b + 16, "MJPG", 4) || !a.width || !a.height || a.width > 256 ||
                        a.height > 192)
                        return false;
                }
            }
        }
        if (!header || !format)
            return false;
    }
    return a.streams != 0;
}
void avi_close(void) { memset(&a, 0, sizeof a); }
unsigned avi_rate(void) { return a.hz; }
unsigned avi_length(void) { return a.samples; }
bool avi_open(FILE *f)
{
    avi_close();
    if (fseek(f, 0, SEEK_END))
        return false;
    long bytes = ftell(f);
    uint8_t h[12];
    if (bytes < 12 || bytes > INT32_MAX || !read_at(f, 0, h, 12) || memcmp(h, "RIFF", 4) ||
        memcmp(h + 8, "AVI ", 4) || u32(h + 4) != bytes - 8)
        return false;
    unsigned at = 12;
    while (at < (unsigned)bytes) {
        Chunk c;
        if (!chunk(f, &at, bytes, &c))
            return false;
        if (memcmp(c.tag, "LIST", 4))
            continue;
        if (c.size < 4 || !read_at(f, c.pos, h, 4))
            return false;
        if (!memcmp(h, "hdrl", 4)) {
            if (a.streams || !streams(f, c.pos + 4, c.pos + c.size))
                return false;
        } else if (!memcmp(h, "movi", 4)) {
            if (a.start || !a.streams)
                return false;
            a.audio.next = a.video.next = a.start = c.pos + 4;
            a.end = c.pos + c.size;
        }
    }
    if (!a.start || a.end - a.start < 8)
        return false;
    if (!a.channels)
        a.hz = 16000;
    uint64_t n = (uint64_t)a.frames * a.scale * a.hz / a.fps;
    if (!n || n > UINT32_MAX)
        return false;
    a.samples = n;
    return true;
}
static bool next_packet(FILE *f, Cursor *cur, bool audio)
{
    Chunk c;
    while (cur->next < a.end) {
        if (!chunk(f, &cur->next, a.end, &c) || !memcmp(c.tag, "LIST", 4))
            return false;
        if (!c.size || memcmp(c.tag, audio ? "01wb" : "00dc", 4))
            continue;
        if (audio && (c.size % (2 * a.channels)))
            return false;
        cur->left = c.size;
        return true;
    }
    return false;
}
static bool advance_audio(FILE *f, int16_t *dst, unsigned count)
{
    while (count) {
        if (!a.audio.left && !next_packet(f, &a.audio, true))
            return false;
        unsigned stride = 2 * a.channels, n = a.audio.left / stride;
        if (n > count)
            n = count;
        if (dst) {
            if (!read_at(f, a.audio.next - a.audio.left, dst, n * stride))
                return false;
            if (a.channels == 1)
                for (unsigned i = n; i > 0; i--) {
                    int16_t x = dst[i - 1];
                    dst[2 * i - 2] = dst[2 * i - 1] = x;
                }
            dst += 2 * n;
        }
        a.audio.left -= n * stride;
        a.audio.number += n;
        count -= n;
    }
    return true;
}
unsigned avi_read(FILE *f, int16_t *dst, unsigned count)
{
    if (a.failed)
        return 0;
    if (count > a.samples - a.audio.number)
        count = a.samples - a.audio.number;
    if (!a.channels) {
        memset(dst, 0, count * 4);
        a.audio.number += count;
    } else if (!advance_audio(f, dst, count)) {
        a.failed = true;
        return 0;
    }
    return count;
}
bool avi_seek(FILE *f, unsigned sample)
{
    if (sample >= a.samples)
        return false;
    if (sample < a.audio.number)
        a.audio = (Cursor){.next = a.start};
    a.video = (Cursor){.next = a.start};
    if (!a.channels) {
        a.audio.number = sample;
        return true;
    }
    return advance_audio(f, NULL, sample - a.audio.number);
}
bool avi_draw(FILE *f, unsigned ms, uint16_t *dst, unsigned *pictures, unsigned *dropped)
{
    if (a.failed)
        return false;
    unsigned target = (uint64_t)ms * a.fps / (1000 * a.scale);
    if (target >= a.frames)
        target = a.frames - 1;
    if (target < a.video.number)
        return true;
    while (a.video.number <= target) {
        if (!next_packet(f, &a.video, false))
            return false;
        if (a.video.number++ < target)
            (*dropped)++;
    }
    unsigned n = a.video.left;
    return mjpeg_draw(f, a.video.next - n - (n & 1), n, a.width, a.height, dst, pictures);
}
bool mjpeg_draw(FILE *f, unsigned offset, unsigned n, unsigned width, unsigned height,
                uint16_t *dst, unsigned *pictures)
{
    if (!width || !height || width > 256 || height > 192)
        return false;
    if (n < 4 || n > 98304)
        return false;
    uint8_t *src = malloc(n), *rgb = NULL;
    int w, h, ch;
    if (src && read_at(f, offset, src, n) && src[0] == 255 && src[1] == 216 &&
        stbi_info_from_memory(src, n, &w, &h, &ch) && w == (int)width && h == (int)height)
        rgb = stbi_load_from_memory(src, n, &w, &h, &ch, 3);
    free(src);
    if (!rgb)
        return false;
    const uint8_t *p = rgb;
    dst += ((192 - h) / 2) * 256 + (256 - w) / 2;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++, p += 3)
            dst[x] = 0x8000 | (p[0] >> 3) | ((p[1] >> 3) << 5) | ((p[2] >> 3) << 10);
        dst += 256;
    }
    stbi_image_free(rgb);
    (*pictures)++;
    return true;
}
