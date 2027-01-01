#include "audio_meter.h"
// Single logical Ogg Opus stream, mapping family zero. The container clock
// is always 48 kHz, independent of the input and output sample rates.
#include "opus_stream.h"
#include "../codecs/opus/include/opus.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

enum { MAX_PAGE = 27 + 255 + 255 * 255, PACKET = 8192, FRAMES = 2880 };
enum { POINTS = 64, PREROLL = 1920 };
typedef struct {
    unsigned frame, number;
    long offset;
} Point;
typedef struct {
    Point first, points[POINTS];
    int gain;
    unsigned channels;
    FILE *file;
    OpusDecoder *decoder;
    uint8_t page[MAX_PAGE], packet[PACKET];
    int16_t pcm[FRAMES * 2];
    unsigned serial, number, start, total, position, drop, index, ready, segment, at;
    bool failed;
} Track;
static Track *t, *queued;
static int queued_id;

static uint32_t le32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}
static bool checksum(uint8_t *p, unsigned size)
{
    static uint32_t table[256];
    if (!table[1])
        for (unsigned i = 0; i < 256; i++) {
            uint32_t v = i << 24;
            for (int bit = 0; bit < 8; bit++)
                v = (v << 1) ^ ((v >> 31) ? 0x04c11db7 : 0);
            table[i] = v;
        }
    uint32_t expected = le32(p + 22), crc = 0;
    memset(p + 22, 0, 4);
    for (unsigned i = 0; i < size; i++)
        crc = (crc << 8) ^ table[(crc >> 24) ^ p[i]];
    return expected == crc;
}

static uint64_t granule(const uint8_t *p) { return le32(p + 6) | ((uint64_t)le32(p + 10) << 32); }

// Keep the first safe boundary in each time range. The index is bounded even
// for a long recording and is discarded when the decoder closes.
static void remember(Track *t, Point point)
{
    if (!t->total || !t->first.offset || !point.frame || point.frame >= t->total ||
        point.offset < 0)
        return;
    unsigned slot = (uint64_t)point.frame * POINTS / t->total;
    if (!t->points[slot].offset || t->points[slot].frame > point.frame)
        t->points[slot] = point;
}

static bool rewind_to(Track *t, Point p)
{
    if (fseek(t->file, p.offset, SEEK_SET) ||
        opus_decoder_ctl(t->decoder, OPUS_RESET_STATE) != OPUS_OK ||
        opus_decoder_ctl(t->decoder, OPUS_SET_GAIN(t->gain)) != OPUS_OK)
        return false;
    t->number = p.number;
    t->segment = t->page[26] = 0;
    t->index = t->ready = 0;
    t->failed = false;
    return true;
}

static bool page_in(Track *t, bool continued)
{
    uint8_t *p = t->page;
    if (fread(p, 1, 27, t->file) != 27 || memcmp(p, "OggS", 4) || p[4] || !p[26] ||
        !!(p[5] & 1) != continued || !!(p[5] & 2) != (t->number == 0) ||
        le32(p + 18) != t->number || (t->number && le32(p + 14) != t->serial))
        return false;
    t->serial = le32(p + 14);
    t->number++;
    if (fread(p + 27, 1, p[26], t->file) != p[26])
        return false;
    t->segment = 0;
    t->at = 27 + p[26];
    unsigned bytes = 0;
    for (unsigned i = 0; i < p[26]; i++)
        bytes += p[27 + i];
    if (fread(p + t->at, 1, bytes, t->file) != bytes || !checksum(p, t->at + bytes))
        return false;
    if (t->total && p[26 + p[26]] < 255 && granule(p) / 2 < t->total)
        remember(t, (Point){granule(p) / 2, t->number, ftell(t->file)});
    return true;
}

// Skip the body of large tags, retaining only their signature.
static int packet(Track *t, bool tags)
{
    unsigned n = 0;
    for (;;) {
        if (t->segment == t->page[26] && !page_in(t, n != 0))
            return -1;
        unsigned len = t->page[27 + t->segment++];
        if (n + len > (tags ? 4 * 1024 * 1024 : PACKET))
            return -1;
        if (n < PACKET)
            memcpy(t->packet + n, t->page + t->at, len > PACKET - n ? PACKET - n : len);
        t->at += len;
        n += len;
        if (len < 255)
            return n;
    }
}
static bool reset(Track *t)
{
    t->number = t->segment = t->page[26] = 0;
    t->index = t->ready = t->position = 0;
    t->failed = false;
    if (fseek(t->file, 0, SEEK_SET) || packet(t, false) < 19 || memcmp(t->packet, "OpusHead", 8) ||
        t->packet[8] > 15 || (t->packet[9] != 1 && t->packet[9] != 2) || t->packet[18])
        return false;
    if (!t->decoder) {
        t->channels = t->packet[9];
        t->decoder = opus_decoder_create(24000, t->channels, NULL);
    }
    if (!t->decoder || t->channels != t->packet[9])
        return false;
    t->start = (t->packet[10] + 256u * t->packet[11] + 1) / 2;
    t->drop = t->start;
    t->gain = (int16_t)(t->packet[16] + 256 * t->packet[17]);
    return opus_decoder_ctl(t->decoder, OPUS_RESET_STATE) == OPUS_OK &&
           opus_decoder_ctl(t->decoder, OPUS_SET_GAIN(t->gain)) == OPUS_OK &&
           packet(t, true) >= 16 && !memcmp(t->packet, "OpusTags", 8);
}

static void destroy(Track *track)
{
    if (!track)
        return;
    opus_decoder_destroy(track->decoder);
    free(track);
}

static void cancel_queue(void)
{
    if (queued)
        fclose(queued->file);
    destroy(queued);
    queued = NULL;
}

void opus_track_close(void)
{
    cancel_queue();
    destroy(t);
    t = NULL;
}

bool opus_identify(FILE *file)
{
    uint8_t header[36];
    if (fseek(file, 0, SEEK_SET) || fread(header, 1, sizeof header, file) != sizeof header)
        return false;
    return !memcmp(header, "OggS", 4) && header[4] == 0 && header[26] == 1 &&
           !memcmp(header + 28, "OpusHead", 8);
}

static Track *prepare(FILE *file)
{
    Track *t = calloc(1, sizeof *t);
    if (!t)
        return NULL;
    t->file = file;
    if (!reset(t))
        goto fail;
    long start = ftell(file);
    if (start > 0 && t->segment == t->page[26])
        t->first = (Point){0, t->number, start};
    if (fseek(file, 0, SEEK_END))
        goto fail;
    long size = ftell(file);
    if (size < 27)
        goto fail;
    unsigned n = size > MAX_PAGE ? MAX_PAGE : (unsigned)size;
    if (fseek(file, size - n, SEEK_SET) || fread(t->page, 1, n, file) != n)
        goto fail;
    for (int i = (int)n - 27; i >= 0; i--) {
        uint8_t *p = t->page + i;
        if (*p != 'O' || memcmp(p, "OggS", 4) || !(p[5] & 4) || le32(p + 14) != t->serial)
            continue;
        uint64_t end = granule(p);
        if (!checksum(p, n - i) || end > 2ULL * UINT_MAX || end / 2 <= t->start)
            goto fail;
        t->total = end / 2 - t->start;
        if (!(t->first.offset ? rewind_to(t, t->first) : reset(t)))
            goto fail;
        return t;
    }
fail:
    destroy(t);
    return NULL;
}

bool opus_track_open(FILE *file, unsigned *rate, unsigned *frames)
{
    opus_track_close();
    t = prepare(file);
    if (!t)
        return false;
    *rate = 24000;
    *frames = t->total;
    return true;
}

bool opus_stage(const char *path, int id)
{
    cancel_queue();
    if (!path || id < 0 || !t)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    queued = prepare(f);
    if (!queued) {
        fclose(f);
        return false;
    }
    queued_id = id;
    return true;
}

unsigned opus_track_read(int16_t *out, unsigned count)
{
    unsigned done = 0;
    if (count > t->total - t->position)
        count = t->total - t->position;
    while (done < count && !t->failed) {
        if (t->index == t->ready) {
            uint64_t before = meter_now();
            int n = packet(t, false);
            METER(packet_us, before);
            before = meter_now();
            int got = n > 0 ? opus_decode(t->decoder, t->packet, n, t->pcm, FRAMES, 0) : -1;
            METER(opus_us, before);
            if (got <= 0) {
                t->failed = true;
                break;
            }
            if (t->channels == 1)
                for (int j = got; j; j--) {
                    int16_t x = t->pcm[j - 1];
                    t->pcm[j * 2 - 1] = t->pcm[j * 2 - 2] = x;
                }
            t->ready = got;
            t->index = t->drop < t->ready ? t->drop : t->ready;
            t->drop -= t->index;
        }
        unsigned n = t->ready - t->index;
        if (n > count - done)
            n = count - done;
        memcpy(out + 2 * done, t->pcm + 2 * t->index, n * 4);
        t->index += n;
        done += n;
    }
    t->position += done;
    return done;
}

bool opus_track_error(void) { return t && t->failed; }

bool opus_track_seek(unsigned frame)
{
    if (!t || frame >= t->total)
        return false;
    unsigned target = frame + t->start;
    // Some nonstandard streams put audio on the tags page.
    if (!t->first.offset) {
        if (!reset(t))
            return false;
        t->drop = target;
        t->position = frame;
        return true;
    }
    unsigned limit = target > PREROLL ? target - PREROLL : 0;
    Point best = t->first;
    for (unsigned i = 0; i < POINTS; i++) {
        Point p = t->points[i];
        if (p.offset && p.frame > best.frame && p.frame <= limit)
            best = p;
    }
    if (limit > best.frame) {
        if (fseek(t->file, best.offset, SEEK_SET))
            return false;
        bool continued = false;
        unsigned seq = best.number;
        uint8_t h[282];
        for (;;) {
            if (fread(h, 1, 27, t->file) != 27 || memcmp(h, "OggS", 4) || h[4] || !h[26] ||
                !!(h[5] & 1) != continued || le32(h + 14) != t->serial || le32(h + 18) != seq++)
                return false;
            uint64_t end = granule(h);
            if (end != UINT64_MAX && end / 2 > limit)
                break;
            if (fread(h + 27, 1, h[26], t->file) != h[26])
                return false;
            unsigned bytes = 0;
            for (unsigned i = 0; i < h[26]; i++)
                bytes += h[27 + i];
            if (fseek(t->file, bytes, SEEK_CUR))
                return false;
            continued = h[26 + h[26]] == 255;
            if (!continued && end != UINT64_MAX) {
                if (end / 2 < best.frame)
                    return false;
                best = (Point){end / 2, seq, ftell(t->file)};
                if (best.offset < 0)
                    return false;
                remember(t, best);
            }
        }
    }
    if (!rewind_to(t, best))
        return false;
    t->drop = target - best.frame;
    t->position = frame;
    return true;
}

unsigned opus_continue(FILE **file, unsigned *position, unsigned *length, int *changed,
                       int16_t *dst, unsigned count)
{
    unsigned got = opus_track_read(dst, count);
    *position = t->position;
    if (got == count || !queued || t->failed || t->position != t->total)
        return got;
    destroy(t);
    fclose(*file);
    t = queued;
    queued = NULL;
    *file = t->file;
    *changed = queued_id + 1;
    *length = t->total;
    *position = opus_track_read(dst + got * 2, count - got);
    return got + *position;
}
