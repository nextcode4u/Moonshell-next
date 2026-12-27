// Fixed and variable packet ASF reader for the Rockbox WMA decoder.
// The caller owns the file. All offsets are confined to the ASF Data object.
#include "stream.h"
#include "wmadec.h"
#include <limits.h>

typedef struct {
    FILE *f;
    asf_waveformatex_t format;
    WMADecodeContext codec;
    unsigned stamp, packet, start, count, next, stream, left, pos, limit, props, width;
    unsigned ready, index, frames, used, group_end;
    unsigned minimum, end, cursor, address, stride, anchors[256];
    bool error, declared[128];
    uint8_t block[MAX_CODED_SUPERFRAME_SIZE + 16];
    uint8_t data[];
} Player;
static Player *s;

static unsigned u16le(const uint8_t *p) { return p[0] | p[1] << 8; }
static unsigned u32le(const uint8_t *p) { return u16le(p) | (u16le(p + 2) << 16); }
static uint64_t u64le(const uint8_t *p) { return u32le(p) | ((uint64_t)u32le(p + 4) << 32); }
static bool read_at(FILE *f, unsigned at, void *b, unsigned n)
{
    return !fseek(f, at, SEEK_SET) && fread(b, 1, n, f) == n;
}
static bool reset(unsigned packet)
{
    memset(&s->codec, 0, sizeof s->codec);
    s->next = packet;
    s->group_end = s->ready = s->left = s->frames = s->index = s->used = 0;
    s->error = false;
    if (wma_decode_init(&s->codec, &s->format) < 0)
        return false;
    memset(*s->codec.frame_out, 0, sizeof *s->codec.frame_out);
    return true;
}
void wma_close(void)
{
    free(s);
    s = NULL;
}
bool wma_error(void) { return s && s->error; }
bool wma_open(FILE *f, unsigned *rate, unsigned *frames)
{
    wma_close();
    uint8_t b[112];
    if (fseek(f, 0, SEEK_END))
        return false;
    long length = ftell(f);
    if (length < 80 || length > INT_MAX || !read_at(f, 0, b, 30) || u32le(b) != 0x75b22630 ||
        u64le(b + 16) < 30 || u64le(b + 16) > (unsigned)length - 50)
        return false;
    unsigned header = u32le(b + 16), objects = u32le(b + 24), at = 30, packet = 0, stream = 0;
    unsigned minimum = 0;
    uint64_t ms = 0;
    asf_waveformatex_t fmt = {0};
    bool declared[128] = {false};
    if (objects > 256)
        return false;
    for (unsigned i = 0; i < objects; i++) {
        if (header - at < 24 || !read_at(f, at, b, 24) || u64le(b + 16) < 24 ||
            u64le(b + 16) > header - at)
            return false;
        unsigned len = u32le(b + 16), id = u32le(b);
        if (id == 0x8cabdca1) {
            if (len < 104 || !read_at(f, at, b, 104))
                return false;
            minimum = u32le(b + 92);
            packet = u32le(b + 96);
            if (minimum < 9 || packet > 65536 || packet < minimum)
                return false;
            uint64_t play = u64le(b + 64) / 10000, preroll = u64le(b + 80);
            if (play <= preroll || play - preroll > 86400000)
                return false;
            ms = play - preroll;
        } else if (id == 0xb7dc0791) {
            if (len < 78 || !read_at(f, at, b, 78) || (b[73] & 128))
                return false;
            unsigned number = b[72] & 127, type_size = u32le(b + 64);
            if (!number || declared[number] || type_size > len - 78 ||
                u32le(b + 68) > len - 78 - type_size)
                return false;
            declared[number] = true;
            // Select one classic audio stream and retain the other IDs so
            // interleaved packets can skip only declared foreign payloads.
            if (stream || u32le(b + 24) != 0xf8699e40 || type_size < 18) {
                at += len;
                continue;
            }
            if (!read_at(f, at + 78, b + 78, 18))
                return false;
            fmt.codec_id = u16le(b + 78);
            if (fmt.codec_id != 0x160 && fmt.codec_id != 0x161) {
                at += len;
                continue;
            }
            stream = number;
            fmt.channels = u16le(b + 80);
            fmt.rate = u32le(b + 82);
            fmt.blockalign = u16le(b + 90);
            fmt.datalen = u16le(b + 94);
            if (fmt.channels < 1 ||
                fmt.channels > 2 || fmt.rate < 8000 || fmt.rate > 48000 || u32le(b + 86) < 500 ||
                u32le(b + 86) > 64000 || fmt.blockalign < 8 ||
                fmt.blockalign > MAX_CODED_SUPERFRAME_SIZE || fmt.datalen > sizeof fmt.data ||
                fmt.datalen < (fmt.codec_id == 0x160 ? 4 : 6) || type_size - 18 < fmt.datalen ||
                !read_at(f, at + 96, fmt.data, fmt.datalen))
                return false;
            fmt.bitrate = u32le(b + 86) * 8;
        }
        at += len;
    }
    if (!packet || !stream || !ms || !read_at(f, header, b, 50) || u32le(b) != 0x75b22636 ||
        u64le(b + 16) < 50 || u64le(b + 16) > (unsigned)length - header || !u64le(b + 40) ||
        u64le(b + 40) > (u64le(b + 16) - 50) / minimum)
        return false;
    s = calloc(1, sizeof *s + packet);
    if (!s)
        return false;
    s->f = f;
    s->format = fmt;
    s->packet = packet;
    s->count = u32le(b + 40);
    s->stream = stream;
    memcpy(s->declared, declared, sizeof declared);
    s->minimum = minimum;
    s->end = header + u32le(b + 16);
    s->stride = (s->count + 255) / 256;
    s->anchors[0] = s->address = s->start = header + 50;
    if (!reset(0)) {
        wma_close();
        return false;
    }
    *rate = fmt.rate;
    *frames = (unsigned)(ms * fmt.rate / 1000);
    return true;
}

static unsigned field(unsigned kind)
{
    unsigned n = (kind & 3) == 3 ? 4 : kind & 3;
    if (n > s->limit - s->pos) {
        s->error = true;
        return 0;
    }
    const uint8_t *p = s->data + s->pos;
    s->pos += n;
    return n == 4 ? u32le(p) : n == 2 ? u16le(p) : n ? *p : 0;
}
// Variable-length packets carry their physical size in the payload header.
// Save sparse offsets on demand. Sequential playback reads the prefix once
// and continues from that file position, even after a backwards seek.
static unsigned read_packet(void)
{
    if (s->next >= s->count)
        return 0;
    if (s->minimum == s->packet)
        return read_at(s->f, s->start + s->next * s->packet, s->data, s->packet) ? s->packet : 0;

    if (s->next != s->cursor) {
        unsigned slot = s->next / s->stride;
        while (!s->anchors[slot])
            slot--;
        if (s->cursor > s->next || slot * s->stride > s->cursor) {
            s->address = s->anchors[slot];
            s->cursor = slot * s->stride;
        }
    }
    while (s->cursor <= s->next) {
        unsigned remaining = s->end - s->address;
        if (remaining < 9 || !read_at(s->f, s->address, s->data, 9))
            return 0;
        const uint8_t *p = s->data + (s->data[0] == 0x82 ? 3 : 0);
        if (*p & 128)
            return 0;
        unsigned kind = *p >> 5;
        unsigned len = kind == 3 ? u32le(p+2) : kind == 2 ? u16le(p+2) :
                       kind ? p[2] : s->packet;
        if (len < s->minimum || len > s->packet || len > remaining ||
            (s->count - s->cursor - 1) > (remaining - len) / s->minimum)
            return 0;
        if (!(s->cursor % s->stride))
            s->anchors[s->cursor / s->stride] = s->address;
        if (s->cursor == s->next && fread(s->data + 9, 1, len - 9, s->f) != len - 9)
            return 0;
        s->address += len;
        if (s->cursor++ == s->next)
            return len;
    }
    return 0;
}

static bool packet(void)
{
    unsigned physical = read_packet();
    if (!physical)
        return false;
    s->next++;
    s->pos = 0;
    s->limit = physical;
    unsigned flags = field(1);
    if (flags & 128) {
        if (flags != 0x82)
            return false;
        field(2);
        flags = field(1);
    }
    s->props = field(1);
    unsigned len = field(flags >> 5);
    field(flags >> 1);
    unsigned pad = field(flags >> 3);
    s->stamp = field(3);
    field(2);
    if (!len)
        len = s->packet;
    if (len > physical || pad > len || len - pad < s->pos)
        return false;
    s->limit = len - pad;
    unsigned payloads = (flags & 1) ? field(1) : 1;
    s->left = payloads & 63;
    s->width = payloads >> 6;
    return s->left && !s->error && (!(flags & 1) || s->width);
}

static bool block(void)
{
    // A WMA block may span packet boundaries.
    for (unsigned attempt = 0; attempt < 256; attempt++) {
        if (s->group_end) {
            // ASF replicated-data length one marks a run of complete objects.
            // Each length prefix is local to this payload, not the packet.
            unsigned n = field(1);
            if (s->error || !n || n != s->format.blockalign || n > s->group_end - s->pos)
                break;
            memcpy(s->block, s->data + s->pos, n);
            s->pos += n;
            if (s->pos == s->group_end)
                s->group_end = 0;
            s->used = n;
        } else {
            if (!s->left) {
                if (s->next == s->count && !s->used)
                    return false;
                if (!packet())
                    break;
            }
            s->left--;
            unsigned stream = field(s->props >> 6) & 127;
            field(s->props >> 4);
            unsigned offset = field(s->props >> 2), extra = field(s->props);
            if (s->error || !s->declared[stream] || extra > s->limit - s->pos)
                break;
            s->pos += extra;
            unsigned n = s->width ? field(s->width) : s->limit - s->pos;
            if (s->error || !n || n > s->limit - s->pos)
                break;
            if (stream != s->stream) {
                s->pos += n;
                continue;
            }
            if (extra == 1) {
                if (s->used)
                    break;
                s->group_end = s->pos + n;
                continue;
            }
            unsigned start = s->pos;
            s->pos += n;
            if (offset && !s->used)
                continue;
            if (offset != s->used || n > s->format.blockalign - s->used)
                break;
            memcpy(s->block + s->used, s->data + start, n);
            s->used += n;
        }
        if (s->used == s->format.blockalign) {
            s->used = 0;
            if (!wma_decode_superframe_init(&s->codec, s->block, s->format.blockalign))
                break;
            if (s->codec.nb_frames <= 0)
                continue;
            s->frames = s->codec.nb_frames;
            return true;
        }
    }
    s->error = true;
    return false;
}
static int16_t pcm(int32_t x)
{
    x >>= 14;
    return x > 32767 ? 32767 : x < -32768 ? -32768 : x;
}
unsigned wma_read(int16_t *dst, unsigned frames)
{
    if (!s || s->error)
        return 0;
    unsigned done = 0;
    while (done < frames) {
        if (!s->ready) {
            if (!s->frames && !block())
                break;
            s->frames--;
            int n = wma_decode_superframe_frame(&s->codec, s->block, s->format.blockalign);
            if (n <= 0 || n > BLOCK_MAX_SIZE) {
                s->error = true;
                break;
            }
            s->ready = n;
            s->index = 0;
        }
        unsigned n = frames - done;
        if (n > s->ready)
            n = s->ready;
        if (dst)
            for (unsigned i = 0; i < n; i++) {
                *dst++ = pcm((*s->codec.frame_out)[0][s->index + i]);
                *dst++ = pcm((*s->codec.frame_out)[s->format.channels - 1][s->index + i]);
            }
        s->index += n;
        s->ready -= n;
        done += n;
    }
    return done;
}
bool wma_seek(unsigned sample)
{
    if (!s)
        return false;
    if (!sample)
        return reset(0);
    // ASF send times are in milliseconds. Restart one packet early to
    // rebuild the transform overlap, then discard PCM up to the target.
    unsigned ms = (uint64_t)sample * 1000 / s->format.rate;
    unsigned lo = 0, hi = s->count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        s->next = mid;
        if (!packet())
            return false;
        if (s->stamp <= ms)
            lo = mid + 1;
        else
            hi = mid;
    }
    unsigned start = lo > 1 ? lo - 2 : 0;
    if (!reset(start) || !packet())
        return false;
    unsigned pos = (uint64_t)s->stamp * s->format.rate / 1000;
    if (pos > sample || sample - pos > 10 * s->format.rate)
        return false;
    return wma_read(NULL, sample - pos) == sample - pos;
}
