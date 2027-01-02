// Classic single-RIFF AVI. MJPEG or Xvid with optional PCM or constant-rate MP3.
// Separate cursors let audio prefetch run without moving the video decoder.
#include "avi.h"
#include "avi_tags.h"
#include "video_rate.h"
#include "video_service.h"
#ifdef MOONSHELL_NEXT
#include "xvid_video.h"
#include <nds.h>
#endif
#include <stdlib.h>
#include <string.h>
#include "../stb/stb_image.h"
typedef struct {
    unsigned next, number, left;
} Cursor;
enum { AVI_PAGE = 16384 };
typedef struct {
    unsigned start, size;
    uint8_t data[AVI_PAGE];
} AviPage;
static struct {
    AviPage *pages;
    unsigned recent;
    unsigned width, height, scale, fps, frames, hz, channels, start, end, samples, streams;
    Cursor audio, video;
    bool failed, xvid, mp3;
    unsigned bps, pad;
} a;
static unsigned le16(const uint8_t *p) { return p[0] + 256 * p[1]; }
static unsigned le32(const uint8_t *p) { return le16(p) + 65536u * le16(p + 2); }
static bool read_at(FILE *f, unsigned at, void *buf, unsigned size)
{
    return !fseek(f, at, SEEK_SET) && fread(buf, 1, size, f) == size;
}
// The two FILE handles refer to the same AVI. Keep the current and
// previous interleaved pages so audio refills don't evict the next picture.
bool avi_read_at(FILE *f, unsigned at, void *buf, unsigned size)
{
    if (!a.pages || at < a.start || at >= a.end || size > a.end - at)
        return read_at(f, at, buf, size);
    uint8_t *out = buf;
    while (size) {
        unsigned base = at & ~(AVI_PAGE - 1u);
        unsigned index = a.recent;
        AviPage *page = &a.pages[index];
        if (!page->size || page->start != base) {
            index ^= 1;
            page = &a.pages[index];
            if (!page->size || page->start != base) {
                unsigned n = a.end - base;
                if (n > AVI_PAGE)
                    n = AVI_PAGE;
                page->size = 0;
                if (!read_at(f, base, page->data, n))
                    return read_at(f, at, out, size);
                page->start = base;
                page->size = n;
            }
        }
        a.recent = index;
        unsigned n = page->size - (at - base);
        if (n > size)
            n = size;
        memcpy(out, page->data + (at - base), n);
        out += n;
        at += n;
        size -= n;
    }
    return true;
}
typedef struct {
    uint8_t tag[4];
    unsigned pos, size;
} Chunk;
static bool chunk(FILE *f, unsigned *next, unsigned end, Chunk *c)
{
    uint8_t h[8];
    if (*next > end || end - *next < 8 || !avi_read_at(f, *next, h, 8))
        return false;
    memcpy(c->tag, h, 4);
    c->pos = *next + 8;
    c->size = le32(h + 4);
    if (c->size > end - c->pos)
        return false;
    *next = c->pos + c->size + (c->size & 1);
    return *next <= end;
}
MediaIssue avi_issue;
static bool reject(MediaIssue issue)
{
    avi_issue = issue;
    return false;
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
            return reject(ISSUE_TRACKS);
        bool audio = a.streams++, header = false, format = false;
        unsigned sub = c.pos + 4, limit = c.pos + c.size;
        while (sub < limit) {
            Chunk s;
            if (!chunk(f, &sub, limit, &s))
                return false;
            if (!memcmp(s.tag, "strh", 4)) {
                if (header || s.size < 48 || !read_at(f, s.pos, b, 48) || le32(b + 28))
                    return false;
                if (memcmp(b, audio ? "auds" : "vids", 4))
                    return reject(audio ? ISSUE_SOUND : ISSUE_ORDER);
                header = true;
                if (!audio) {
                    a.scale = le32(b + 20);
                    a.fps = le32(b + 24);
                    a.frames = le32(b + 32);
                    if (!a.scale || a.scale > 1000000 ||
                        !a.frames || a.frames > 1000000)
                        return false;
                    if (a.fps < a.scale || a.fps > VIDEO_INPUT_FPS * a.scale)
                        return reject(ISSUE_RATE);
                }
            } else if (!memcmp(s.tag, "strf", 4)) {
                unsigned need = audio ? 16 : 40;
                if (format || s.size < need || !read_at(f, s.pos, b, need))
                    return false;
                format = true;
                if (audio) {
                    a.hz = le32(b + 4);
                    a.channels = le16(b + 2);
                    if (!a.channels || a.channels > 2)
                        return reject(ISSUE_CHANNEL);
                    if (a.hz < 8000 || a.hz > 48000)
                        return reject(ISSUE_HZ);
                    if (le16(b) == 0x55) {
                        a.bps = le32(b + 8);
                        a.mp3 = true;
                        if (!a.bps || a.bps > 64000)
                            return reject(ISSUE_MP3);
                        continue;
                    }
                    if (le16(b) != 1 || le16(b + 14) != 16 ||
                        le16(b + 12) != 2 * a.channels)
                        return reject(ISSUE_SOUND);
                } else {
                    a.width = le32(b + 4);
                    a.height = le32(b + 8);
                    if (mpeg4_part2(b + 16)) {
                        if (a.width != 256)
                            return reject(ISSUE_XWIDTH);
                        if (!a.height || a.height > 192 || a.height % 2)
                            return reject(ISSUE_XHEIGHT);
                        a.xvid = true;
                        continue;
                    }
                    if (!avi_mjpeg(b + 16))
                        return reject(ISSUE_CODEC);
                    if (!a.width || !a.height || a.width > 256 || a.height > 192)
                        return reject(ISSUE_SIZE);
                }
            }
        }
        if (!header || !format)
            return false;
    }
    return a.streams != 0;
}
void avi_close(void)
{
#ifdef MOONSHELL_NEXT
    if (a.xvid)
        xv_close();
#endif
    free(a.pages);
    memset(&a, 0, sizeof a);
}
bool avi_mp3(void) { return a.mp3; }
unsigned avi_rate(void) { return a.hz; }
unsigned avi_length(void) { return a.samples; }
bool avi_open(FILE *f)
{
    avi_close();
    avi_issue = ISSUE_AVI;
    if (fseek(f, 0, SEEK_END))
        return false;
    long bytes = ftell(f);
    uint8_t h[12];
    if (bytes < 12 || bytes > INT32_MAX || !read_at(f, 0, h, 12) || memcmp(h, "RIFF", 4) ||
        memcmp(h + 8, "AVI ", 4) || le32(h + 4) != bytes - 8)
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
#ifdef MOONSHELL_NEXT
    if (a.xvid && !xv_open(a.height))
        return reject(ISSUE_XVID);
#endif
    avi_issue = ISSUE_NONE;
    if (a.xvid)
        a.pages = calloc(2, sizeof(AviPage));
    a.samples = n;
    return true;
}
static bool next_packet(FILE *f, Cursor *cur, bool audio)
{
    Chunk c;
    while (cur->next < a.end) {
        if (!chunk(f, &cur->next, a.end, &c) || !memcmp(c.tag, "LIST", 4))
            return false;
        if (!c.size && (audio || !a.xvid))
            continue;
        if (audio ? memcmp(c.tag, "01wb", 4)
                  : (memcmp(c.tag, "00dc", 4) && memcmp(c.tag, "00db", 4)))
            continue;
        if (audio && !a.mp3 && (c.size % (2 * a.channels)))
            return false;
        if (audio)
            a.pad = c.size & 1;
        cur->left = c.size;
        return true;
    }
    return false;
}
unsigned avi_bytes(FILE *f, uint8_t *dst, unsigned count)
{
    unsigned done = 0;
    while (done < count) {
        if (!a.audio.left && !next_packet(f, &a.audio, true))
            break;
        unsigned n = count - done;
        if (n > a.audio.left)
            n = a.audio.left;
        if (dst) {
            if (!avi_read_at(f, a.audio.next - a.audio.left - a.pad, dst, n))
                break;
            dst += n;
        }
        a.audio.left -= n;
        done += n;
    }
    return done;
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
            if (!avi_read_at(f, a.audio.next - a.audio.left, dst, n * stride))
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
    if (a.mp3 || sample < a.audio.number)
        a.audio = (Cursor){.next = a.start};
    a.video = (Cursor){.next = a.start};
    if (a.mp3) {
        unsigned bytes = (uint64_t)sample * a.bps / a.hz;
        return avi_bytes(f, NULL, bytes) == bytes;
    }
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
    uint64_t frame = (uint64_t)ms * a.fps / (1000 * a.scale);
    unsigned target = frame < a.frames ? (unsigned)frame : a.frames - 1;
    if (target < a.video.number)
        return true;
#ifdef MOONSHELL_NEXT
    if (a.xvid) {
        bool restarting = !a.video.number;
        if (restarting && target) {
            // Refresh the VOL header before decoding from the previous I picture.
            if (!xv_open(a.height) || !next_packet(f, &a.video, false))
                return false;
            unsigned n = a.video.left;
            if (!xv_frame(f, a.video.next - n - (n & 1), n, NULL))
                return false;
            a.video.number = 1;
        }
        // When far behind, jump to the newest independent frame if available.
        // Otherwise keep all reference pictures, omitting their RGB conversion.
        if (target > a.video.number && (restarting || target >= a.video.number + 2)) {
            unsigned prior_number = a.video.number;
            Cursor scan = a.video;
            while (scan.number <= target) {
                if (!(scan.number % 32) && !movie_service())
                    return false;
                Cursor prior = scan;
                if (!next_packet(f, &scan, false))
                    return false;
                unsigned len = scan.left;
                uint8_t h[256];
                unsigned bytes = len < sizeof h ? len : sizeof h;
                if (bytes && !avi_read_at(f, scan.next - len - (len & 1), h, bytes))
                    return false;
                for (unsigned i = 0; i + 4 < bytes; i++)
                    if (!memcmp(h + i, "\0\0\1\xb6", 4) && h[i + 4] < 64) {
                        a.video = prior;
                        break;
                    }
                scan.number++;
            }
            *dropped += a.video.number - prior_number;
        }
        // A reference one frame behind can still be displayed instead of
        // throwing it away. Limit that allowance to 50 ms and seek exactly.
        if (!restarting && a.fps >= 20 * a.scale && target > a.video.number &&
            target + 1 < a.frames)
            target--;
        while (a.video.number <= target) {
            if (!next_packet(f, &a.video, false))
                return false;
            unsigned n = a.video.left;
            bool show = a.video.number == target && n;
            if (n && !xv_frame(f, a.video.next - n - (n & 1), n, show ? dst : NULL))
                return false;
            a.video.number++;
            if (show)
                (*pictures)++;
            else {
                (*dropped)++;
                if (a.video.number <= target && !movie_service())
                    return false;
            }
        }
        return true;
    }
#endif
    while (a.video.number <= target) {
        if (!next_packet(f, &a.video, false))
            return false;
        if (a.video.number++ < target) {
            (*dropped)++;
            if (!(a.video.number % 32) && !movie_service())
                return false;
        }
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
    if (src && read_at(f, offset, src, n) && src[0] == 255 && src[1] == 216) {
        if (jpeg_frame420(src, n, dst, width, height)) {
            free(src);
            (*pictures)++;
            return true;
        }
        if (stbi_info_from_memory(src, n, &w, &h, &ch) && w == (int)width && h == (int)height)
            rgb = stbi_load_from_memory(src, n, &w, &h, &ch, 3);
    }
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
