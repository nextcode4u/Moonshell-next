#include "mp3_index.h"
#include <string.h>

// Skip consecutive ID3 tags without searching through embedded pictures for sync.
bool mpeg_start(FILE *file, unsigned end, unsigned *start)
{
    uint8_t h[10];
    unsigned at = 0;
    for (int i = 0; i < 16; i++) {
        if (end - at < sizeof h || fseek(file, at, SEEK_SET) ||
            fread(h, 1, sizeof h, file) != sizeof h)
            return false;
        if (memcmp(h, "ID3", 3)) {
            *start = at;
            return true;
        }
        if (h[3] < 2 || h[3] > 4)
            return false;
        unsigned n = 0;
        for (int j = 6; j < 10; j++) {
            if (h[j] & 128)
                return false;
            n = n * 128 + h[j];
        }
        unsigned span = n + 10 + (h[3] == 4 && (h[5] & 16) ? 10 : 0);
        if (span > end - at)
            return false;
        at += span;
    }
    return false;
}

static unsigned be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

// Use the already decoded first Layer III frame. Ignore bad optional metadata.
Mp3Index mp3_index(const uint8_t *frame, unsigned size, unsigned available)
{
    Mp3Index index = {0};
    if (size < 4 || size > available || frame[0] != 255 || (frame[1] & 0xe6) != 0xe2 ||
        (frame[1] & 24) == 8)
        return index;
    bool v1 = (frame[1] & 24) == 24;
    bool mono = (frame[3] >> 6) == 3;
    unsigned pos = 4 + (v1 ? (mono ? 17 : 32) : (mono ? 9 : 17));
    if (!(frame[1] & 1))
        pos += 2;
    if (size < pos + 12 || (memcmp(frame + pos, "Xing", 4) && memcmp(frame + pos, "Info", 4)))
        return index;
    unsigned flags = be32(frame + pos + 4);
    unsigned frames = be32(frame + pos + 8);
    unsigned samples = v1 ? 1152 : 576;
    if (!(flags & 1) || !frames || frames > UINT32_MAX / samples || frames > available / 24)
        return index;
    pos += 12;
    unsigned bytes = available;
    if (flags & 2) {
        if (size < pos + 4)
            return index;
        bytes = be32(frame + pos);
        if (bytes < size || bytes > available || frames > bytes / 24)
            return index;
        pos += 4;
    }
    index.bytes = bytes;
    index.samples = frames * samples;
    if ((flags & 4) && size - pos >= 100 && !frame[pos] && frame[pos + 99]) {
        for (int i = 1; i < 100; i++)
            if (frame[pos + i] < frame[pos + i - 1])
                return index;
        memcpy(index.toc, frame + pos, 100);
        index.has_toc = true;
    }
    return index;
}

unsigned mp3_offset(const Mp3Index *index, unsigned sample)
{
    if (!index->samples || sample >= index->samples)
        return index->bytes;
    if (!index->has_toc)
        return (uint64_t)sample * index->bytes / index->samples;
    uint64_t scaled = (uint64_t)sample * 100;
    unsigned i = scaled / index->samples;
    unsigned from = index->toc[i], to = i == 99 ? 256 : index->toc[i + 1];
    unsigned fraction = ((scaled % index->samples) * (to - from) << 16) / index->samples;
    return ((uint64_t)((from << 16) + fraction) * index->bytes) >> 24;
}

static unsigned frame_bytes(const uint8_t *p, unsigned rate)
{
    static const uint16_t kbps[2][16] = {
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
        {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}};
    static const unsigned rates[4] = {44100, 48000, 32000, 0};
    if (p[0] != 255 || (p[1] & 0xe6) != 0xe2 || !rate)
        return 0;
    unsigned v = p[1] >> 3 & 3;
    if (v == 1 || (rates[p[2] >> 2 & 3] >> (v == 3 ? 0 : v == 2 ? 1 : 2)) != rate)
        return 0;
    unsigned br = kbps[v == 3][p[2] >> 4];
    return br ? (v == 3 ? 144000u : 72000u) * br / rate + ((p[2] >> 1) & 1) : 0;
}

unsigned mp3_sync(const uint8_t *buffer, unsigned size, unsigned rate)
{
    // A seek can land in arbitrary compressed data. Verify three consecutive
    // headers so embedded sync-like bytes cannot switch layer or sample rate.
    if (size < 12)
        return size;
    for (unsigned i = 0; i <= size - 4; i++) {
        if (buffer[i] != 255)
            continue;
        unsigned pos = i;
        for (int n = 0; n < 3; n++) {
            unsigned bytes = frame_bytes(buffer + pos, rate);
            if (!bytes || bytes > size - pos)
                break;
            if (n == 2)
                return i;
            pos += bytes;
            if (pos > size - 4)
                break;
        }
    }
    return size;
}

unsigned mp3_seek_window(FILE *file, unsigned at, unsigned end, unsigned rate, uint8_t *window)
{
    if (at >= end || fseek(file, at, SEEK_SET))
        return 0;
    unsigned size = end - at < MP3_PROBE ? end - at : MP3_PROBE;
    if (fread(window, 1, size, file) != size || ferror(file))
        return 0;
    unsigned skip = mp3_sync(window, size, rate);
    if (skip == size)
        return 0;

    // Preserve the frame data already fetched while looking for sync. Seeking
    // backwards to the header would re-read most of this block on a FAT card.
    unsigned keep = size - skip;
    if (skip)
        memmove(window, window + skip, keep);
    unsigned extra = end - at - size;
    if (extra > MP3_WINDOW - keep)
        extra = MP3_WINDOW - keep;
    if (extra && (fread(window + keep, 1, extra, file) != extra || ferror(file)))
        return 0;
    return keep + extra;
}
