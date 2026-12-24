#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "skin.h"

extern int stbi_zlib_decode_buffer(char *, int, const char *, int);

enum { PIXELS = 256 * 192, RAW = 8 + 2 * PIXELS };
static uint16_t *walls;

static uint32_t word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool unpack(FILE *f, long length, uint16_t *pair)
{
    unsigned char head[52];
    if (length < 52 || fread(head, 1, 52, f) != 52 || head[0] != 42 ||
        (memcmp(head + 1, "Skin files package for FishShell2 type.4", 40) &&
         memcmp(head + 1, "Skin files package for MoonShell2 type.5", 40)))
        return false;
    unsigned count = word(head + 44), bytes = word(head + 48);
    if (!count || count > 512 || bytes < count * 16 || bytes > 65536 || bytes > length - 52)
        return false;
    unsigned char *dir = malloc(bytes);
    if (!dir)
        return false;
    unsigned found = 0;
    if (fread(dir, 1, bytes, f) == bytes) {
        for (unsigned i = 0; i < count; i++) {
            const unsigned char *p = dir + 16 * i;
            unsigned name = word(p), size = word(p + 4), stored = word(p + 8),
                     offset = word(p + 12);
            if (name >= bytes || dir[name] >= bytes - name || size != RAW || !stored ||
                stored > RAW + 1024 || offset < 52 + bytes || offset > length ||
                stored > length - offset)
                continue;
            const char *key = (const char *)dir + name + 1;
            int which;
            if (dir[name] == 13 && !memcmp(key, "FL_BG_Top.b15", 13))
                which = 0;
            else if (dir[name] == 16 && !memcmp(key, "FL_BG_Bottom.b15", 16))
                which = 1;
            else
                continue;
            unsigned char *src = malloc(stored), *raw = malloc(RAW);
            if (src && raw && !fseek(f, offset, SEEK_SET) && fread(src, 1, stored, f) == stored &&
                stbi_zlib_decode_buffer((char *)raw, RAW, (char *)src, stored) == RAW &&
                word(raw) == (256u | (192u << 16))) {
                memcpy(pair + which * PIXELS, raw + 8, RAW - 8);
                found |= 1u << which;
            }
            free(raw);
            free(src);
            if (found == 3)
                break;
        }
    }
    free(dir);
    return found == 3;
}

bool skin_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint16_t *pair = malloc(2 * PIXELS * sizeof(uint16_t));
    bool ok = false;
    if (pair && !fseek(f, 0, SEEK_END)) {
        long size = ftell(f);
        rewind(f);
        ok = unpack(f, size, pair);
    }
    fclose(f);
    if (!ok) {
        free(pair);
        return false;
    }
    free(walls);
    walls = pair;
    return true;
}

void skin_draw(uint16_t *dst, bool sub, int row)
{
    for (int y = 0; y < 192; y++) {
        unsigned base = 0x8000 | (2 + y / 64) | ((4 + y / 48) << 5) | ((8 + y / 24) << 10);
        if (y < 16 || (sub && y >= 150))
            base = 0x8000 | 2 | (5 << 5) | (10 << 10);
        for (int x = 0; x < 256; x++) {
            unsigned color = base;
            if (walls) {
                unsigned pixel = walls[(sub ? PIXELS : 0) + 256 * y + x];
                color = 0x8000 | ((pixel & 0x739c) >> 2);
            }
            if (row >= 0 && (y >> 3) == row)
                color = 0x8000 | 4 | (11 << 5) | (16 << 10);
            dst[256 * y + x] = color;
        }
    }
}
