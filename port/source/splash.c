// MoonShell 2 zlib key frame and independent BGR555 delta frames.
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
bool splash_play(const char *path, uint16_t *screen, SplashWait wait)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint32_t head[2];
    uint16_t *key = NULL, *delta = NULL, *frame = NULL;
    bool ok = false;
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
            desc.tick >= 300 || desc.words > MAX_WORDS ||
            desc.words * 2 > (unsigned long)bytes - desc.at || desc.pixels > PIXELS ||
            fseek(f, desc.at, SEEK_SET) || fread(delta, 2, desc.words, f) != desc.words)
            goto done;
        if (!i) {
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
