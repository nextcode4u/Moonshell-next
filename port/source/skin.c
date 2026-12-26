#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "skin.h"

extern int stbi_zlib_decode_buffer(char *, int, const char *, int);

enum { PIXELS = 256 * 192, RAW = 8 + 2 * PIXELS };
static uint16_t *walls;
typedef struct {
    unsigned char *data;
    unsigned size;
} Layer;
typedef struct {
    Layer layers[2][8];
} Art;
static Art active;

static void clear_art(Art *art)
{
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 8; j++)
            free(art->layers[i][j].data);
    memset(art, 0, sizeof(*art));
}

static unsigned short half(const unsigned char *p) { return p[0] + p[1] * 256; }

// TGF is run-length encoded, with premultiplied BGR555 pixels and inverted alpha.
static bool draw_layer(const Layer *layer, uint16_t *dst, int x, int y, unsigned w, unsigned h)
{
    const unsigned char *p = layer->data;
    if (!p || layer->size < 4 || half(p) != w || half(p + 2) != h)
        return false;
    const unsigned char *end = p + layer->size;
    p += 4;
    for (unsigned row = 0; row < h; row++) {
        unsigned col = 0;
        while (col < w) {
            if (end - p < 2)
                return false;
            unsigned a = p[0], n = p[1];
            p += 2;
            if (a > 31 || !n || n > w - col)
                return false;
            if (a == 31) {
                col += n;
                continue;
            }
            if (end - p < 2 * n)
                return false;
            for (unsigned i = 0; i < n; i++, p += 2, col++) {
                if (!dst || (w == 256 && (row == 0 || row == h - 1)))
                    continue;
                uint16_t *out = dst + (y + (int)row) * 256 + x + col;
                unsigned fg = half(p), bg = *out, result = 0x8000;
                for (unsigned shift = 0; shift < 15; shift += 5) {
                    unsigned c = ((fg >> shift) & 31) + ((((bg >> shift) & 31) * a) >> 5);
                    result |= (c > 31 ? 31 : c) << shift;
                }
                *out = result;
            }
        }
    }
    return true;
}

static void import_layer(Art *art, FILE *file, const char *key, unsigned keylen, unsigned size,
                         unsigned stored, unsigned offset)
{
    static const char *names[] = {"Icon_Folder", "Icon_Sound", "Icon_Image",   "Icon_Text",
                                  "Icon_Video",  "Icon_Skin",  "ItemBG_Clear", "ItemBG_Select"};
    if (size > 36000 || size < 4 || keylen < 10 || memcmp(key, "FL_", 3))
        return;
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 8; j++) {
            char name[64];
            int len =
                snprintf(name, sizeof(name), "FL_%s_%s.tgf", i ? "Double" : "Single", names[j]);
            if (len != (int)keylen || memcmp(key, name, keylen))
                continue;
            Layer *layer = &art->layers[i][j];
            if (layer->data)
                return;
            unsigned char *src = malloc(stored);
            Layer candidate = {malloc(size), size};
            unsigned side = i ? 32 : 16;
            if (src && candidate.data && !fseek(file, offset, SEEK_SET) &&
                fread(src, 1, stored, file) == stored &&
                stbi_zlib_decode_buffer((char *)candidate.data, size, (char *)src, stored) ==
                    (int)size &&
                draw_layer(&candidate, NULL, 0, 0, j < 6 ? side : 256, j < 6 ? side : side + 2))
                *layer = candidate;
            else
                free(candidate.data);
            free(src);
            return;
        }
}

bool skin_rows(bool large) { return active.layers[large][6].data && active.layers[large][7].data; }

bool skin_item(uint16_t *dst, unsigned row, unsigned kind, bool large, bool selected)
{
    unsigned side = large ? 32 : 16;
    if (kind >= 6 || row >= (large ? DOUBLE_ROWS : SINGLE_ROWS) || !walls || !skin_rows(large))
        return false;
    unsigned y = LIST_TOP + row * side;
    uint16_t *area = dst + y * 256;
    memcpy(area, walls + PIXELS + y * 256, side * 256 * 2);
    draw_layer(&active.layers[large][selected ? 7 : 6], dst, 0, y - 1, 256, side + 2);
    draw_layer(&active.layers[large][kind], dst, 4, y, side, side);
    unsigned light = 0;
    for (int x = 48; x < 224; x += 16) {
        unsigned c = area[side / 2 * 256 + x];
        light += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    }
    return light > 11 * 62;
}

static uint32_t word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool unpack(FILE *f, long length, uint16_t *pair, Art *art)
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
            if (name >= bytes || dir[name] >= bytes - name || !stored || stored > RAW + 1024 ||
                offset < 52 + bytes || offset > length || stored > length - offset)
                continue;
            const char *key = (const char *)dir + name + 1;
            import_layer(art, f, key, dir[name], size, stored, offset);
            if (size != RAW)
                continue;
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
    Art art = {0};
    bool ok = false;
    if (pair && !fseek(f, 0, SEEK_END)) {
        long size = ftell(f);
        rewind(f);
        ok = unpack(f, size, pair, &art);
    }
    fclose(f);
    if (!ok) {
        clear_art(&art);
        free(pair);
        return false;
    }
    clear_art(&active);
    active = art;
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
