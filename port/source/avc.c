// One decoder lives only for the active movie. Rebuild prediction at a sync frame after a seek.
#include "avc.h"
#include "../codecs/h264bsd/h264bsd_decoder.h"
#include <stdlib.h>
#include <string.h>
static storage_t *decoder;
static uint8_t *packet;
static unsigned next;
void avc_close(void)
{
    if (decoder) {
        h264bsdShutdown(decoder);
        h264bsdFree(decoder);
    }
    free(packet);
    packet = NULL;
    decoder = NULL;
    next = 0;
}
#include "planar.h"
#include "video_service.h"
static bool feed(unsigned len, const MovieSample *s, uint16_t *dst)
{
    uint8_t *p = packet;
    unsigned ready = 0;
    memset(packet + len, 0, 16);
    for (unsigned calls = 0; len && calls < 128; calls++) {
        u32 used = 0, id, key, errors;
        unsigned result = h264bsdDecode(decoder, p, len, next, &used);
        if (result > H264BSD_HDRS_RDY || used > len)
            return false;
        p += used;
        len -= used;
        uint8_t *y = h264bsdNextOutputPicture(decoder, &id, &key, &errors);
        if (y) {
            unsigned pitch = 16 * h264bsdPicWidth(decoder), rows = 16 * h264bsdPicHeight(decoder);
            if (!s || errors || pitch < s->width || rows < s->height || ++ready > 1)
                return false;
            if (dst)
                planar420(y, y + pitch * rows, y + pitch * rows * 5 / 4, pitch, pitch / 2, dst,
                          s->width, s->height);
        }
    }
    return !len && ready == (s != NULL);
}
static bool init(const MovieSample *s)
{
    avc_close();
    decoder = h264bsdAlloc();
    if (!decoder)
        return false;
    if (h264bsdInit(decoder, 1)) {
        h264bsdFree(decoder);
        decoder = NULL;
        return false;
    }
    packet = malloc(65536 + 16);
    if (!packet)
        return false;
    for (int i = 0; i < 2; i++) {
        int n = 0;
        const void *data = aac_parameter(s->track, i, &n);
        if (!data || n <= 0 || n > 4096)
            return false;
        memcpy(packet, "\0\0\0\1", 4);
        memcpy(packet + 4, data, n);
        if (!feed(n + 4, NULL, NULL))
            return false;
    }
    next = s->key;
    return true;
}
bool avc_draw(FILE *f, const MovieSample *s, uint16_t *dst, unsigned *pictures, unsigned *skipped)
{
    if (!decoder || next > s->number + 1 || next < s->key) {
        if (!init(s))
            return false;
    }
    if (s->number + 1 == next)
        return true;
    // Bound the amount of work triggered by a long jump.
    if (s->number - next > 120)
        return false;
    while (next <= s->number) {
        unsigned pos, n;
        if (!aac_packet(s->track, next, &pos, &n) || n > 65536 || fseek(f, pos, SEEK_SET) ||
            fread(packet, 1, n, f) != n)
            return false;
        for (unsigned at = 0; at < n;) {
            if (n - at < 5)
                return false;
            uint8_t *p = packet + at;
            unsigned size = ((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
            if (!size || size > n - at - 4)
                return false;
            unsigned kind = p[4] & 31;
            if (kind != 1 && kind != 5 && kind != 6 && kind != 9)
                return false;
            memcpy(p, "\0\0\0\1", 4);
            at += 4 + size;
        }
        if (!feed(n, s, next == s->number ? dst : NULL))
            return false;
        if (next != s->number) {
            (*skipped)++;
            if (!movie_service())
                return false;
        }
        next++;
        (*pictures)++;
    }
    return true;
}
