#include "audio_meter.h"
// Indexed Matroska and WebM. Single video and audio tracks without lacing.
// Element IDs and SimpleBlock layout from https://www.matroska.org/technical/elements.html
#include "mkv.h"
#include "video_rate.h"
#ifdef MOONSHELL_NEXT
#include <nds.h>
#endif
#include "avi.h"
#include "video_service.h"
#include "planar.h"
#include "../codecs/vpx/vpx/vpx_decoder.h"
#include "../codecs/vpx/vpx/vp8dx.h"
#include "../codecs/opus/include/opus.h"
#include <stdlib.h>
#include <string.h>
typedef struct {
    unsigned id, start, end;
} Element;
typedef struct {
    unsigned offset, size, at;
    bool key;
} Packet;
typedef struct {
    unsigned number, count;
    Packet *packets;
} Track;
static struct {
    Track video, audio;
    bool vp8, opus, initialized, high_rate;
    unsigned slot;
    vpx_codec_ctx_t context;
    OpusDecoder *decoder;
    unsigned skip, padding, decoded, ready, used;
    int gain;
    int16_t *pcm;
    uint8_t *data;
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
bool mkv_cancelled;
static bool element(FILE *f, unsigned *at, unsigned end, Element *e)
{
#ifdef MOONSHELL_NEXT
    if (!(REG_KEYINPUT & KEY_B)) {
        mkv_cancelled = true;
        return false;
    }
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
    uint8_t head[19] = {0};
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
        } else if (e.id == 0x63a2 && e.end - e.start == 19) {
            if (fread(head, 1, 19, f) != 19)
                return false;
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
    if (type == 2 && !strcmp(codec, "A_OPUS") && !m.audio.number && ch && ch <= 2 &&
        !memcmp(head, "OpusHead", 8) && head[8] == 1 && head[9] == ch && !head[18]) {
        m.skip = (head[10] + head[11] * 256) / 2;
        m.gain = (int16_t)(head[16] + head[17] * 256);
        m.opus = true;
        m.audio.number = id;
        m.channels = ch;
        m.rate = 24000;
        return true;
    }
    bool vp8 = !strcmp(codec, "V_VP8");
    if (type == 1 && (vp8 || !strcmp(codec, "V_MJPEG")) && !m.video.number && w && h && w <= 256 &&
        h <= 192) {
        if (vp8 && ((w | h) & 1))
            return false;
        m.vp8 = vp8;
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
        if (!element(f, &at, c.end, &e))
            return false;
        if (e.id == 0xa0) {
            unsigned sub = e.start;
            Element block = {0};
            while (sub < e.end) {
                Element a;
                if (!element(f, &sub, e.end, &a))
                    return false;
                if (a.id == 0xa1)
                    block = a;
                if (a.id == 0x75a2) {
                    unsigned pad;
                    if (!number(f, a, &pad) || pad > 120000000)
                        return false;
                    m.padding = (uint64_t)pad * 24000 / 1000000000;
                }
            }
            if (!block.id || fseek(f, block.start, SEEK_SET))
                return false;
            e = block;
            e.id = 0xa3;
        }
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
        Packet p = {e.start + 4, e.end - e.start - 4, (unsigned)ms, (b[3] & 128) != 0};
        if (id && id == m.video.number) {
            if (m.video.count) {
                // Millisecond timestamps round 60 fps intervals to 16 or 17 ms.
                unsigned prev = m.video.packets[m.video.count - 1].at;
                if (ms < prev + 1000 / VIDEO_INPUT_FPS ||
                    ms - m.video.packets[0].at < m.video.count * 1000 / VIDEO_INPUT_FPS)
                    return false;
                if (ms < prev + 1000 / VIDEO_DRAW_FPS)
                    m.high_rate = true;
            }
            if (p.size > 98304 || (!m.video.count && ms > 80) || !append(&m.video, p))
                return false;
        } else if (id && id == m.audio.number) {
            if (m.opus) {
                if (p.size > 4096)
                    return false;
                uint8_t toc[2];
                if (fread(toc, 1, p.size > 1 ? 2 : 1, f) != (p.size > 1 ? 2 : 1))
                    return false;
                int frames = opus_packet_get_nb_samples(toc, p.size, 24000);
                if (frames <= 0 || frames > 2880 || ms * 24 > m.frames + 480 ||
                    ms * 24 + 480 < m.frames)
                    return false;
                p.at = m.frames;
                m.frames += frames;
                if (!append(&m.audio, p))
                    return false;
                continue;
            }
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
    if (!m.video.count || !m.audio.count || !m.frames)
        return false;
    if (m.vp8 || m.opus) {
        m.data = malloc(98304);
        if (!m.data)
            return false;
    }
    if (m.opus) {
        if (m.frames <= m.skip + m.padding)
            return false;
        m.frames -= m.skip + m.padding;
        m.decoder = opus_decoder_create(24000, m.channels, NULL);
        m.pcm = malloc(2880 * 4);
        if (!m.decoder || !m.pcm || opus_decoder_ctl(m.decoder, OPUS_SET_GAIN(m.gain)) != OPUS_OK)
            return false;
    }
    return true;
}
void mkv_close(void)
{
    if (m.decoder)
        opus_decoder_destroy(m.decoder);
    if (m.initialized)
        vpx_codec_destroy(&m.context);
    free(m.pcm);
    free(m.data);
    free(m.video.packets);
    free(m.audio.packets);
    memset(&m, 0, sizeof m);
}
bool mkv_open(FILE *f)
{
    mkv_close();
    mkv_cancelled = false;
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
    if (m.opus) {
        if (opus_decoder_ctl(m.decoder, OPUS_RESET_STATE) != OPUS_OK)
            return false;
        m.ready = m.used = 0;
        m.decoded = locate(&m.audio, frame + m.skip > 1920 ? frame + m.skip - 1920 : 0);
    }
    m.pos = frame;
    m.last = m.slot = 0;
    return true;
}
unsigned mkv_read(FILE *f, int16_t *dst, unsigned frames)
{
    unsigned got = 0;
    while (got < frames && m.pos < m.frames) {
        if (m.opus) {
            if (m.used == m.ready) {
                if (m.decoded >= m.audio.count)
                    break;
                uint64_t before = meter_now();
                Packet p = m.audio.packets[m.decoded++];
                if (fseek(f, p.offset, SEEK_SET) || fread(m.data, 1, p.size, f) != p.size)
                    break;
                METER(packet_us, before);
                before = meter_now();
                int n = opus_decode(m.decoder, m.data, p.size, m.pcm, 2880, 0);
                METER(opus_us, before);
                if (n <= 0 || p.at > m.pos + m.skip)
                    break;
                if (m.channels == 1)
                    for (int j = n; j; j--) {
                        int16_t x = m.pcm[j - 1];
                        m.pcm[j * 2 - 1] = m.pcm[j * 2 - 2] = x;
                    }
                m.ready = n;
                m.used = m.pos + m.skip - p.at;
                if (m.used >= m.ready) {
                    m.used = m.ready;
                    continue;
                }
            }
            unsigned n = m.ready - m.used;
            if (n > frames - got)
                n = frames - got;
            if (n > m.frames - m.pos)
                n = m.frames - m.pos;
            memcpy(dst, m.pcm + 2 * m.used, 4 * n);
            dst += 2 * n;
            m.used += n;
            m.pos += n;
            got += n;
            continue;
        }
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
    if (m.high_rate && !video_due(&m.slot, ms))
        return true;
    unsigned i = locate(&m.video, ms);
    if (i + 1 == m.last)
        return true;
    if (m.vp8) {
        if (!m.last || m.last > i) {
            if (m.initialized)
                vpx_codec_destroy(&m.context);
            m.initialized = false;
            vpx_codec_dec_cfg_t cfg = {1, m.width, m.height};
            if (vpx_codec_dec_init(&m.context, vpx_codec_vp8_dx(), &cfg, 0))
                return false;
            m.initialized = true;
            m.last = i;
            while (m.last && !m.video.packets[m.last].key)
                m.last--;
        }
        if (i > m.last + 1) {
            unsigned k = i;
            while (k > m.last && !m.video.packets[k].key)
                k--;
            if (k > m.last) {
                // Include pictures bypassed by a keyframe jump in the frame total.
                *pictures += k - m.last;
                *skipped += k - m.last;
                m.last = k;
            }
        }
        if (i - m.last > 120)
            return false;
        while (m.last <= i) {
            Packet p = m.video.packets[m.last];
            if (p.size < 3 || fseek(f, p.offset, SEEK_SET) || fread(m.data, 1, p.size, f) != p.size)
                return false;
            if (!(m.data[0] & 1)) {
                vpx_codec_stream_info_t info = {.sz = sizeof info};
                if (vpx_codec_peek_stream_info(vpx_codec_vp8_dx(), m.data, p.size, &info) ||
                    info.w != m.width || info.h != m.height)
                    return false;
            }
            if (vpx_codec_decode(&m.context, m.data, p.size, NULL, 0))
                return false;
            vpx_codec_iter_t it = NULL;
            vpx_image_t *img = vpx_codec_get_frame(&m.context, &it);
            if (!img || img->d_w != m.width || img->d_h != m.height)
                return false;
            if (m.last++ == i)
                planar420(img->planes[0], img->planes[1], img->planes[2], img->stride[0],
                          img->stride[1], dst, m.width, m.height);
            else {
                (*skipped)++;
                if (!movie_service())
                    return false;
            }
            (*pictures)++;
        }
        return true;
    }
    if (i > m.last)
        *skipped += i - m.last;
    m.last = i + 1;
    Packet p = m.video.packets[i];
    return mjpeg_draw(f, p.offset, p.size, m.width, m.height, dst, pictures);
}
