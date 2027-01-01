// Single logical Ogg Opus stream, mapping family zero. The container clock
// is always 48 kHz, independent of the input and output sample rates.
#include "opus_stream.h"
#include "../codecs/opus/include/opus.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

enum { MAX_PAGE = 27 + 255 + 255 * 255, PACKET = 8192, FRAMES = 2880 };
typedef struct {
    FILE *file;
    OpusDecoder *decoder;
    uint8_t page[MAX_PAGE], packet[PACKET];
    int16_t pcm[FRAMES * 2];
    unsigned serial, number, start, total, position, drop, index, ready, segment, at;
    bool failed;
} Track;
static Track *t;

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

static bool page_in(bool continued)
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
    return fread(p + t->at, 1, bytes, t->file) == bytes && checksum(p, t->at + bytes);
}

// Skip the body of large tags, retaining only their signature.
static int packet(bool tags)
{
    unsigned n = 0;
    for (;;) {
        if (t->segment == t->page[26] && !page_in(n != 0))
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
static bool reset(void)
{
    t->number = t->segment = t->page[26] = 0;
    t->index = t->ready = t->position = 0;
    t->failed = false;
    if (fseek(t->file, 0, SEEK_SET) || packet(false) < 19 || memcmp(t->packet, "OpusHead", 8) ||
        t->packet[8] > 15 || (t->packet[9] != 1 && t->packet[9] != 2) || t->packet[18])
        return false;
    t->start = (t->packet[10] + 256u * t->packet[11] + 1) / 2;
    t->drop = t->start;
    int gain = (int16_t)(t->packet[16] + 256 * t->packet[17]);
    return opus_decoder_ctl(t->decoder, OPUS_RESET_STATE) == OPUS_OK &&
           opus_decoder_ctl(t->decoder, OPUS_SET_GAIN(gain)) == OPUS_OK && packet(true) >= 16 &&
           !memcmp(t->packet, "OpusTags", 8);
}

void opus_track_close(void)
{
    if (t)
        opus_decoder_destroy(t->decoder);
    free(t);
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

bool opus_track_open(FILE *file, unsigned *rate, unsigned *frames)
{
    opus_track_close();
    t = calloc(1, sizeof *t);
    if (!t)
        return false;
    t->file = file;
    t->decoder = opus_decoder_create(24000, 2, NULL);
    if (!t->decoder || !reset() || fseek(file, 0, SEEK_END))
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
        uint64_t end = le32(p + 6) | ((uint64_t)le32(p + 10) << 32);
        if (!checksum(p, n - i) || end > 2ULL * UINT_MAX || end / 2 <= t->start)
            goto fail;
        t->total = end / 2 - t->start;
        if (!reset())
            goto fail;
        *rate = 24000;
        *frames = t->total;
        return true;
    }
fail:
    opus_track_close();
    return false;
}

unsigned opus_track_read(int16_t *out, unsigned count)
{
    unsigned done = 0;
    if (count > t->total - t->position)
        count = t->total - t->position;
    while (done < count && !t->failed) {
        if (t->index == t->ready) {
            int n = packet(false);
            int got = n > 0 ? opus_decode(t->decoder, t->packet, n, t->pcm, FRAMES, 0) : -1;
            if (got <= 0) {
                t->failed = true;
                break;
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
    if (!t || frame >= t->total || !reset())
        return false;
    // Skip complete pages before the 80 ms decoder preroll. A page ending
    // mid-packet must stay paired with the continuation on the next page.
    unsigned target = frame + t->start;
    long best = ftell(t->file);
    unsigned seq = t->number, base = 0;
    if (best < 0)
        return false;
    if (t->segment == t->page[26] && target > 1920) {
        uint8_t h[282];
        for (;;) {
            if (fread(h, 1, 27, t->file) != 27 || memcmp(h, "OggS", 4) ||
                le32(h + 14) != t->serial || !h[26])
                return false;
            if (!le32(h + 10) && le32(h + 6) / 2 > target - 1920)
                break;
            if (fread(h + 27, 1, h[26], t->file) != h[26])
                return false;
            unsigned size = 0;
            for (unsigned i = 0; i < h[26]; i++)
                size += h[27 + i];
            if (fseek(t->file, size, SEEK_CUR))
                return false;
            if (!le32(h + 10) && h[26 + h[26]] < 255) {
                best = ftell(t->file);
                base = le32(h + 6) / 2;
                seq = le32(h + 18) + 1;
            }
        }
        if (best < 0 || fseek(t->file, best, SEEK_SET))
            return false;
        t->number = seq;
    }
    t->drop = target - base;
    t->position = frame;
    return true;
}
