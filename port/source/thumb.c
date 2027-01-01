#include "thumb.h"
#include "gallery.h"
#include "../stb/stb_image.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static RowThumb *rows;

void thumb_reset(void)
{
    free(rows);
    rows = NULL;
}

static RowThumb *slot(int index)
{
    if (!rows)
        rows = calloc(THUMB_SLOTS, sizeof *rows);
    if (!rows || index < 0)
        return NULL;
    RowThumb *t = &rows[index % THUMB_SLOTS];
    if (t->item != index + 1) {
        t->item = index + 1;
        t->ready = false;
    }
    return t;
}

void thumb_row(uint16_t *dst, int y, bool large, int index)
{
    if (!rows || index < 0)
        return;
    RowThumb *t = &rows[index % THUMB_SLOTS];
    if (t->item != index + 1 || !t->ready)
        return;
    int step = large ? 1 : 2;
    for (int j = 0; j < 32; j += step) {
        int py = y + 1 + j / step;
        if ((unsigned)py >= 192)
            continue;
        for (int x = 0; x < 32; x += step)
            dst[256 * py + 4 + x / step] = t->pixels[j * 32 + x];
    }
}

static bool app_icon(FILE *f, uint16_t *out)
{
    uint8_t raw[0x240];
    if (fseek(f, 0x68, SEEK_SET) || fread(raw, 1, 4, f) != 4)
        return false;
    unsigned offset = raw[0] | (raw[1] << 8) | (raw[2] << 16) | ((unsigned)raw[3] << 24);
    if (offset < 512 || offset > 0x7fffffff - sizeof raw || fseek(f, offset, SEEK_SET) ||
        fread(raw, 1, sizeof raw, f) != sizeof raw)
        return false;
    unsigned version = raw[0] + (raw[1] << 8);
    if (version != 1 && version != 2 && version != 3 && version != 0x103)
        return false;
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            unsigned tile = (y / 8) * 4 + x / 8;
            unsigned byte = raw[32 + tile * 32 + 4 * (y % 8) + (x % 8) / 2];
            unsigned color = (byte >> (4 * (x & 1))) & 15;
            const uint8_t *c = raw + 0x220 + color * 2;
            out[32 * y + x] = color ? (0x8000 | c[0] | (c[1] << 8)) : 0xffff;
        }
    }
    return true;
}
unsigned char *photo_embedded(FILE *f, Photo info, int *w, int *h)
{
    if (!info.bytes || fseek(f, info.offset, SEEK_SET))
        return NULL;
    unsigned char *data = malloc(info.bytes), *rgb = NULL;
    int c;
    if (data && fread(data, 1, info.bytes, f) == info.bytes &&
        stbi_info_from_memory(data, info.bytes, w, h, &c) && *w > 0 && *h > 0 && *w <= 512 &&
        *h <= 512 && *w * *h <= 128 * 1024)
        rgb = stbi_load_from_memory(data, info.bytes, w, h, &c, 3);
    free(data);
    return rgb;
}

// RGB previews respect EXIF orientation. DPG supplies a 64x48 15-bit surface.
static void sample(uint16_t *dst, int side, int stride, int height, const uint8_t *rgb,
                   const uint16_t *movie, int w, int h, unsigned orientation)
{
    int ow = orientation >= 5 ? h : w, oh = orientation >= 5 ? w : h;
    int tw = side, th = height;
    if (ow * height > oh * side)
        th = oh * side / ow;
    else
        tw = ow * height / oh;
    if (tw < 1)
        tw = 1;
    if (th < 1)
        th = 1;
    int xs[256];
    for (int i = 0; i < tw; i++)
        xs[i] = i * ow / tw;
    for (int y = 0; y < height; ++y) {
        uint16_t *row = dst + y * stride;
        int sy = y - (height - th) / 2;
        for (int x = 0; x < side; x++)
            row[x] = 0x8000;
        if (sy < 0 || sy >= th)
            continue;
        sy = sy * oh / th;
        for (int x = 0; x < tw; x++) {
            unsigned i = photo_index(orientation, w, h, xs[x], sy);
            if (movie)
                row[(side - tw) / 2 + x] = movie[i];
            else {
                const uint8_t *p = rgb + 3 * i;
                row[(side - tw) / 2 + x] =
                    0x8000 | (p[0] >> 3) | ((p[1] >> 3) << 5) | ((p[2] >> 3) << 10);
            }
        }
    }
}

static bool prepare(const char *path, uint16_t *screen, bool classic, RowThumb *t)
{
    const char *ext = strrchr(path, '.');
    if (!ext || (!screen && !t))
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    Photo info = {.orientation = 1};
    int w = 64, h = 48;
    uint16_t *movie = NULL;
    unsigned char *rgb = NULL;
    if (!strcasecmp(ext, ".nds") || !strcasecmp(ext, ".srl") || !strcasecmp(ext, ".dsi")) {
        bool ok = t && app_icon(f, t->pixels);
        fclose(f);
        return ok;
    }
    if (!strcasecmp(ext, ".dpg")) {
        movie = malloc(64 * 48 * 2);
        if (!movie || !gallery_movie(f, movie)) {
            free(movie);
            fclose(f);
            return false;
        }
    } else if (!strcasecmp(ext, ".ipk")) {
        rgb = gallery_cover(f, &w, &h);
    } else {
        if (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")) {
            info = photo_info(f);
            rgb = photo_embedded(f, info, &w, &h);
        }
        // Never decode a large source just because the cursor crossed it.
        // Only the selected row can request a full-file fallback.
        if (!rgb && screen && !fseek(f, 0, SEEK_END)) {
            long bytes = ftell(f);
            int channels;
            if (bytes > 0 && bytes <= 256 * 1024 && !fseek(f, 0, SEEK_SET) &&
                stbi_info_from_file(f, &w, &h, &channels) && w > 0 && h > 0 && w <= 1024 &&
                h <= 1024 && w * h <= 192 * 1024 && !fseek(f, 0, SEEK_SET))
                rgb = stbi_load_from_file(f, &w, &h, &channels, 3);
        }
    }
    fclose(f);
    if (!movie && !rgb)
        return false;
    if (t)
        sample(t->pixels, 32, 32, 32, rgb, movie, w, h, info.orientation);
    if (screen) {
        if (classic)
            sample(screen, 256, 256, 192, rgb, movie, w, h, info.orientation);
        else
            sample(screen + 54 * 256 + 184, 64, 256, 64, rgb, movie, w, h, info.orientation);
    }
    stbi_image_free(rgb);
    free(movie);
    return true;
}

bool picture_preview(const char *path, uint16_t *screen, bool classic, int index)
{
    RowThumb *t = classic ? slot(index) : NULL;
    bool ok = prepare(path, screen, classic, t);
    if (t)
        t->ready = ok;
    return ok;
}

// One visible row per idle turn. Return whether an attempt consumed this turn.
bool thumb_prepare(int index, const char *path)
{
    if (index < 0 || (rows && rows[index % THUMB_SLOTS].item == index + 1))
        return false;
    RowThumb *t = slot(index);
    if (!t)
        return false;
    t->ready = prepare(path, NULL, false, t);
    return true;
}
