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
