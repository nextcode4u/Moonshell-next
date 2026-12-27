// MoonShell 2 zlib/delta and palette LZSS16 splash animations.
// Format reference: source/arm9/source/libs/splash.cpp.
#include "splash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int stbi_zlib_decode_buffer(char *, int, const char *, int);
enum { PIXELS = 256 * 192, MAX_WORDS = PIXELS + 512 };
typedef struct {
    uint32_t tick, at, pixels, words;
} Frame;
// Legacy palette frames store their byte length in the third descriptor word.
// The fourth word is only used by zlib/delta streams. See the original
// fastlzss16decpalasm_body.s for token order and halfword distances.
static bool palette_frame(const uint16_t *data, unsigned words, uint16_t *out)
{
    if (words < 6 || data[1] || !data[0] || data[0] > 256)
        return false;
    unsigned count = data[0], at = 2 + count, pos = 0;
    if (at + 2 > words)
        return false;
    const uint16_t *palette = data + 2;
    uint32_t header = data[at] | ((uint32_t)data[at + 1] << 16);
    if ((header & 0xf0) != 0xf0 || header >> 8 != PIXELS)
        return false;
    at += 2;
    while (pos < PIXELS) {
        if (at + 2 > words)
            return false;
        uint32_t flags = data[at] | ((uint32_t)data[at + 1] << 16);
        at += 2;
        for (uint32_t mask = 1u << 31; mask && pos < PIXELS; mask >>= 1) {
            if (at >= words)
                return false;
            unsigned token = data[at++];
            if (flags & mask) {
                unsigned distance = (token & 4095) + 1, length = (token >> 12) + 3;
                if (distance > pos || length > PIXELS - pos)
                    return false;
                while (length--) {
                    out[pos] = out[pos - distance];
                    pos++;
                }
            } else {
                unsigned lo = token & 255, hi = token >> 8;
                if (lo >= count || hi >= count || PIXELS - pos < 2)
                    return false;
                out[pos++] = palette[lo];
                out[pos++] = palette[hi];
            }
        }
    }
    return true;
}

bool splash_play(const char *path, uint16_t *screen, SplashWait wait)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint32_t head[2];
    uint16_t *key = NULL, *delta = NULL, *frame = NULL;
    bool ok = false, indexed = false;
    if (fseek(f, 0, SEEK_END))
        goto done;
    long bytes = ftell(f);
    rewind(f);
    if (bytes < 24 || fread(head, 1, 8, f) != 8 || !head[1] || head[1] > 300)
        goto done;
    key = malloc(PIXELS * 2);
    delta = malloc(MAX_WORDS * 2);
    frame = malloc(PIXELS * 2);
    if (!key || !delta || !frame)
        goto done;
    unsigned previous = 0;
    for (unsigned i = 0; i < head[1]; i++) {
        Frame desc;
        if (fseek(f, 8 + 16 * i, SEEK_SET) || fread(&desc, 1, 16, f) != 16 ||
            desc.at < 8 + 16 * head[1] || desc.at > (unsigned long)bytes || desc.tick < previous ||
            desc.tick >= 300 || fseek(f, desc.at, SEEK_SET))
            goto done;
        unsigned remaining = (unsigned long)bytes - desc.at;
        if (!i) {
            uint32_t colors;
            if (remaining < 4 || fread(&colors, 4, 1, f) != 1 || fseek(f, desc.at, SEEK_SET))
                goto done;
            indexed = colors > 0 && colors <= 256;
        }
        if (indexed) {
            if (desc.pixels > remaining || desc.pixels > MAX_WORDS * 2 || (desc.pixels & 1) ||
                fread(delta, 1, desc.pixels, f) != desc.pixels ||
                !palette_frame(delta, desc.pixels / 2, frame))
                goto done;
        } else if (desc.words > MAX_WORDS || desc.words * 2 > remaining || desc.pixels > PIXELS ||
                   fread(delta, 2, desc.words, f) != desc.words) {
            goto done;
        } else if (!i) {
            if (desc.pixels != PIXELS ||
                stbi_zlib_decode_buffer((char *)key, PIXELS * 2, (char *)delta, desc.words * 2) !=
                    PIXELS * 2)
                goto done;
        } else {
            memcpy(frame, key, desc.pixels * 2);
            unsigned pos = 0;
            for (unsigned j = 0; j < desc.words; j++) {
                unsigned v = delta[j];
                if (v & 0x8000) {
                    if (pos >= desc.pixels)
                        goto done;
                    frame[pos++] = v;
                } else if (v > desc.pixels - pos)
                    goto done;
                else
                    pos += v;
            }
        }
        if (wait && !wait(desc.tick - previous))
            goto done;
        if (indexed)
            memcpy(screen, frame, PIXELS * 2);
        else
            memcpy(screen, i ? frame : key, desc.pixels * 2);
        previous = desc.tick;
    }
    ok = true;
done:
    fclose(f);
    free(frame);
    free(delta);
    free(key);
    return ok;
}
