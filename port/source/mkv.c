// Small seekable Matroska segments, MJPEG + 16-bit PCM, no lacing.
// Element IDs and SimpleBlock layout from https://www.matroska.org/technical/elements.html
#include "mkv.h"
#ifdef MOONSHELL_NEXT
#include <nds.h>
#endif
#include "avi.h"
#include <stdlib.h>
#include <string.h>
typedef struct {
    unsigned id, start, end;
} Element;
typedef struct {
    unsigned offset, size, at;
} Packet;
typedef struct {
    unsigned number, count;
    Packet *packets;
} Track;
static struct {
    Track video, audio;
    unsigned width, height, rate, channels, frames, pos, last;
} m;
static bool vint(FILE *f, unsigned end, bool id, uint64_t *out)
{
    long pos = ftell(f);
    if (pos < 0 || (unsigned long)pos >= end)
        return false;
    int c = fgetc(f);
    if (c <= 0)
        return false;
    unsigned mask = 128, n = 1;
    while (!(mask & c)) {
        mask >>= 1;
        n++;
    }
    if ((id && n > 4) || n > end - (unsigned)pos)
        return false;
    uint64_t x = id ? (unsigned)c : ((unsigned)c & (mask - 1));
    while (--n) {
        c = fgetc(f);
        if (c < 0)
            return false;
        x = x * 256 + c;
    }
    *out = x;
    return true;
}
static bool element(FILE *f, unsigned *at, unsigned end, Element *e)
{
#ifdef MOONSHELL_NEXT
    if (!(REG_KEYINPUT & KEY_B))
        return false;
#endif
    uint64_t id, n;
    if (fseek(f, *at, SEEK_SET) || !vint(f, end, true, &id) || !vint(f, end, false, &n))
        return false;
    long start = ftell(f);
    if (start < 0 || (unsigned long)start > end || n > end - (unsigned)start)
        return false;
    *at = (unsigned)start + n;
    *e = (Element){id, (unsigned)start, *at};
    return true;
}
static bool number(FILE *f, Element e, unsigned *out)
{
    unsigned n = e.end - e.start;
    if (!n || n > 8)
        return false;
    uint64_t v = 0;
    for (unsigned i = 0; i < n; i++) {
        int b = fgetc(f);
        if (b < 0)
            return false;
        v = v * 256 + b;
    }
    if (e.id == 0xb5) {
        double d = 0;
        if (n == 8)
            memcpy(&d, &v, 8);
        else if (n == 4) {
            uint32_t small = v;
            float s;
            memcpy(&s, &small, 4);
            d = s;
        }
        if (!(d >= 8000 && d <= 48000) || d != (unsigned)d)
            return false;
        v = d;
    }
    if (v > UINT32_MAX)
        return false;
    *out = v;
    return true;
}
static bool track(FILE *f, Element t)
{
    unsigned at = t.start, id = 0, type = 0, w = 0, h = 0, hz = 0, ch = 1, bits = 0;
    char codec[20] = {0};
    while (at < t.end) {
        Element e;
        if (!element(f, &at, t.end, &e))
            return false;
        if (e.id == 0xd7) {
            if (!number(f, e, &id))
                return false;
        } else if (e.id == 0x83) {
            if (!number(f, e, &type))
                return false;
        } else if (e.id == 0x86) {
            unsigned len = e.end - e.start;
            if (!len || len >= sizeof codec || fread(codec, 1, len, f) != len ||
                memchr(codec, 0, len))
                return false;
            codec[len] = 0;
        } else if (e.id == 0x6d80)
            return false;
        else if (e.id == 0xe0 || e.id == 0xe1) {
            unsigned sub = e.start;
            while (sub < e.end) {
                Element a;
                if (!element(f, &sub, e.end, &a))
                    return false;
                unsigned *v = a.id == 0xb0     ? &w
                              : a.id == 0xba   ? &h
                              : a.id == 0xb5   ? &hz
                              : a.id == 0x9f   ? &ch
                              : a.id == 0x6264 ? &bits
                                               : NULL;
                if (v && !number(f, a, v))
                    return false;
            }
        }
    }
    if (!id || id > 126 || id == m.video.number || id == m.audio.number)
        return false;
    if (type == 1 && !strcmp(codec, "V_MJPEG") && !m.video.number && w && h && w <= 256 &&
        h <= 192) {
        m.video.number = id;
        m.width = w;
        m.height = h;
        return true;
    }
    if (type == 2 && !strcmp(codec, "A_PCM/INT/LIT") && !m.audio.number && bits == 16 && hz && ch &&
        ch <= 2) {
        m.audio.number = id;
        m.channels = ch;
        m.rate = hz;
        return true;
    }
    return false;
}
static bool append(Track *t, Packet p)
{
    if (!(t->count % 256)) {
        if (t->count >= 16384)
            return false;
        Packet *q = realloc(t->packets, (t->count + 256) * sizeof *q);
        if (!q)
            return false;
        t->packets = q;
    }
    t->packets[t->count++] = p;
    return true;
}
static bool cluster(FILE *f, Element c)
{
    unsigned at = c.start, base = 0;
    bool timed = false;
    while (at < c.end) {
        Element e;
        if (!element(f, &at, c.end, &e) || e.id == 0xa0)
            return false;
        if (e.id == 0xe7) {
            if (!number(f, e, &base))
                return false;
            timed = true;
            continue;
        }
        if (e.id != 0xa3)
            continue;
        uint8_t b[4];
        if (!timed || e.end - e.start <= 4 || fread(b, 1, 4, f) != 4 || !(b[0] & 128) || (b[3] & 6))
            return false;
        unsigned id = b[0] & 127;
        int64_t ms = (int64_t)base + (int16_t)(b[1] * 256 + b[2]);
        if (ms < 0 || ms > 21600000)
            return false;
        Packet p = {e.start + 4, e.end - e.start - 4, (unsigned)ms};
        if (id && id == m.video.number) {
            if (p.size > 98304 || (!m.video.count && ms > 1) ||
                (m.video.count && ms < m.video.packets[m.video.count - 1].at + 66) ||
                !append(&m.video, p))
                return false;
        } else if (id && id == m.audio.number) {
            int64_t skew = (int64_t)m.frames * 1000 / m.rate - ms;
            if (skew < -2 || skew > 2 || p.size % (2 * m.channels))
                return false;
            p.at = m.frames;
            if (!append(&m.audio, p))
                return false;
            m.frames += p.size / (2 * m.channels);
        } else
            return false;
    }
    return true;
}
static bool parse(FILE *f, unsigned end)
{
    unsigned at = 0;
    Element e;
    if (!element(f, &at, end, &e) || e.id != 0x1a45dfa3 || !element(f, &at, end, &e) ||
        e.id != 0x18538067)
        return false;
    at = e.start;
    end = e.end;
    while (at < end) {
        if (!element(f, &at, end, &e))
            return false;
        if (e.id == 0x1654ae6b || e.id == 0x1549a966) {
            unsigned sub = e.start;
            while (sub < e.end) {
                Element s;
                if (!element(f, &sub, e.end, &s))
                    return false;
                unsigned scale;
                if (s.id == 0x2ad7b1 && (!number(f, s, &scale) || scale != 1000000))
                    return false;
                if (s.id == 0xae && !track(f, s))
                    return false;
            }
        } else if (e.id == 0x1f43b675 && !cluster(f, e))
            return false;
    }
    return m.video.count && m.audio.count && m.frames;
}
void mkv_close(void)
{
    free(m.video.packets);
    free(m.audio.packets);
    memset(&m, 0, sizeof m);
}
bool mkv_open(FILE *f)
{
    mkv_close();
    if (fseek(f, 0, SEEK_END))
        return false;
    long bytes = ftell(f);
    if (bytes < 24 || bytes > INT32_MAX || !parse(f, bytes)) {
        mkv_close();
        return false;
    }
    return true;
}
unsigned mkv_length(void) { return m.frames; }
unsigned mkv_rate(void) { return m.rate; }
static unsigned locate(const Track *t, unsigned pos)
{
    unsigned lo = 0, hi = t->count;
    while (lo + 1 < hi) {
        unsigned mid = (lo + hi) / 2;
        if (t->packets[mid].at <= pos)
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}
bool mkv_seek(unsigned frame)
{
    if (frame >= m.frames)
        return false;
    m.pos = frame;
    m.last = 0;
    return true;
}
unsigned mkv_read(FILE *f, int16_t *dst, unsigned frames)
{
    unsigned got = 0;
    while (got < frames && m.pos < m.frames) {
        Packet p = m.audio.packets[locate(&m.audio, m.pos)];
        unsigned stride = 2 * m.channels, skip = m.pos - p.at, n = p.size / stride - skip;
        if (n > frames - got)
            n = frames - got;
        if (!n || fseek(f, p.offset + skip * stride, SEEK_SET) || fread(dst, stride, n, f) != n)
            break;
        if (m.channels == 1)
            for (unsigned i = n; i; i--) {
                int16_t x = dst[i - 1];
                dst[i * 2 - 2] = dst[i * 2 - 1] = x;
            }
        got += n;
        dst += 2 * n;
        m.pos += n;
    }
    return got;
}
bool mkv_draw(FILE *f, unsigned ms, uint16_t *dst, unsigned *pictures, unsigned *skipped)
{
    unsigned i = locate(&m.video, ms);
    if (i + 1 == m.last)
        return true;
    if (i > m.last)
        *skipped += i - m.last;
    m.last = i + 1;
    Packet p = m.video.packets[i];
    return mjpeg_draw(f, p.offset, p.size, m.width, m.height, dst, pictures);
}
