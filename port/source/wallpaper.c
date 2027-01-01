#include "wallpaper.h"
#include "photo.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
enum { PIXELS = 256 * 192 };
static uint16_t *active;
static void (*progress)(unsigned pixels);
void wallpaper_progress(void (*callback)(unsigned pixels)) { progress = callback; }
static const char *slots[] = {ROOT "/wallpaper0.msw", ROOT "/wallpaper1.msw"};
static int current = -1;
static uint32_t generation;

const uint16_t *wallpaper_get(void) { return active; }

// Stable stores four 256x192 panels. The left column holds both browser screens.
bool wallpaper_import(const char *path, uint16_t *screens)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint32_t type;
    uint16_t palette[256], row[512];
    bool ok = fread(&type, sizeof type, 1, f) == 1 && (type == 1 || type == 2);
    if (ok && type == 1)
        ok = fread(palette, sizeof palette, 1, f) == 1;
    for (int y = 0; ok && y < 384; y++) {
        ok = fread(row, 512 * type, 1, f) == 1;
        for (int x = 0; ok && x < 256; x++) {
            unsigned c = type == 1 ? palette[((unsigned char *)row)[x]] : row[x];
            screens[256 * y + x] = c | 0x8000;
        }
    }
    ok = ok && !ferror(f);
    return !fclose(f) && ok;
}

static uint32_t checksum(uint32_t serial, const uint16_t *frame, unsigned screens)
{
    uint32_t hash = 2166136261u ^ serial;
    for (unsigned i = 0; i < screens * PIXELS; i++)
        hash = (hash ^ frame[i]) * 16777619u;
    return hash;
}

// The third word counts screens. Zero restores the skin, one mirrors legacy
// Next snapshots, and two keeps independent upper and lower backgrounds.
static bool load_slot(int slot, uint32_t *serial, unsigned *screens, uint16_t *pixels)
{
    FILE *f = fopen(slots[slot], "rb");
    if (!f)
        return false;
    uint32_t h[4];
    bool ok = fread(h, sizeof h, 1, f) == 1 && h[0] == 0x3157534d && h[1] && h[2] <= 2;
    if (ok && h[2])
        ok = fread(pixels, 2, h[2] * PIXELS, f) == h[2] * PIXELS;
    if (ok)
        ok = fgetc(f) == EOF && !ferror(f) && h[3] == checksum(h[1], pixels, h[2]);
    if (fclose(f) || !ok)
        return false;
    *serial = h[1];
    *screens = h[2];
    return true;
}

void wallpaper_load(void)
{
    free(active);
    active = NULL;
    current = -1;
    generation = 0;
    uint16_t *buffer = malloc(PIXELS * 4);
    if (!buffer)
        return;
    unsigned count = 0;
    for (int i = 0; i < 2; i++) {
        uint32_t serial;
        unsigned screens;
        if (load_slot(i, &serial, &screens, buffer) && serial > generation) {
            current = i;
            generation = serial;
            count = screens;
        }
    }
    if (current >= 0) {
        // A bad or stale second slot may have overwritten part of the scratch buffer.
        uint32_t serial;
        unsigned screens;
        if (count && (current == 1 || (load_slot(current, &serial, &screens, buffer) &&
                                       serial == generation && screens == count))) {
            if (count == 1)
                memcpy(buffer + PIXELS, buffer, PIXELS * 2);
            active = buffer;
            return;
        }
    } else if (wallpaper_import(ROOT "/bgbmp.dat", buffer) ||
               wallpaper_import("/moonshl2/internal/bgbmp.dat", buffer) ||
               wallpaper_import("/fishell2/internal/bgbmp.dat", buffer)) {
        active = buffer;
        return;
    }
    free(buffer);
}

uint16_t wallpaper_pastel(uint16_t pixel, bool lower)
{
    if (!lower)
        return 0xc210 | ((pixel & 0x7bde) >> 1);
    unsigned c = 0x8000;
    for (unsigned shift = 0; shift <= 10; shift += 5)
        c |= (20 + (((pixel >> shift) & 31) * 12 >> 5)) << shift;
    return c;
}

static bool store(uint16_t *buffer, unsigned count)
{
    if (generation == UINT32_MAX || (mkdir(ROOT, 0777) && errno != EEXIST))
        return false;
    int next = current == 0 ? 1 : 0;
    uint32_t header[] = {0x3157534d, generation + 1, count,
                         checksum(generation + 1, buffer, count)};
    struct stat st;
    bool exists = stat(slots[next], &st) == 0;
    if (exists) {
        uint32_t magic;
        FILE *check = fopen(slots[next], "rb");
        if (!check)
            return false;
        bool own = fread(&magic, sizeof magic, 1, check) == 1 && magic == header[0];
        if (fclose(check) || !own)
            return false;
    } else if (errno != ENOENT)
        return false;
    FILE *out = fopen(slots[next], exists ? "wb" : "wbx");
    if (!out)
        return false;
    bool ok = fwrite(header, sizeof header, 1, out) == 1;
    unsigned total = count * PIXELS;
    for (unsigned i = 0; ok && i < total;) {
        unsigned block = total - i < 8192 ? total - i : 8192;
        ok = fwrite(buffer + i, 2, block, out) == block;
        i += block;
        if (ok && progress)
            progress(i * 128 / total);
    }
    if (fclose(out) || !ok)
        return false;
    FILE *in = fopen(slots[next], "rb");
    if (!in)
        return false;
    uint16_t chunk[512];
    ok = fread(chunk, 1, sizeof header, in) == sizeof header &&
         !memcmp(header, chunk, sizeof header);
    for (unsigned i = 0; ok && i < total; i += 512) {
        ok = fread(chunk, 1, sizeof chunk, in) == sizeof chunk &&
             !memcmp(chunk, buffer + i, sizeof chunk);
        if (ok && progress && (i + 512) % 8192 == 0 && i + 512 < total)
            progress(128 + (i + 512) * 128 / total);
    }
    ok = ok && fgetc(in) == EOF && !ferror(in);
    if (fclose(in) || !ok)
        return false;
    free(active);
    active = buffer;
    current = next;
    generation = header[1];
    if (progress)
        progress(256);
    return true;
}

static bool publish(uint16_t *buffer, unsigned count)
{
    if (active && !memcmp(active, buffer, PIXELS * 4)) {
        free(buffer);
        return true;
    }
    if (store(buffer, count))
        return true;
    free(buffer);
    return false;
}

bool wallpaper_apply(const uint16_t *frame, bool split, unsigned pastel)
{
    if (!frame)
        return store(NULL, 0);
    uint16_t *buffer = malloc(PIXELS * 4);
    if (!buffer)
        return false;
    for (unsigned i = 0; i < PIXELS; i++) {
        uint16_t upper = frame[i] | 0x8000, lower = split ? frame[i + PIXELS] | 0x8000 : upper;
        buffer[i] = pastel & 1 ? wallpaper_pastel(upper, false) : upper;
        buffer[i + PIXELS] = pastel & 2 ? wallpaper_pastel(lower, true) : lower;
    }
    return publish(buffer, split || pastel ? 2 : 1);
}

// Cover both physical screens with one centered, aspect-preserving crop.
// The 72 hidden lines belong to the hinge and are never written to the SD.
bool wallpaper_span(const uint8_t *rgb, unsigned width, unsigned height, unsigned orientation,
                    bool gap, unsigned pastel)
{
    if (!rgb || !width || !height || width > 10000 || height > 10000 || orientation < 1 ||
        orientation > 8)
        return false;
    uint16_t *buffer = malloc(PIXELS * 4);
    if (!buffer)
        return false;
    unsigned w = orientation >= 5 ? height : width, h = orientation >= 5 ? width : height;
    unsigned full = 384 + (gap ? 72 : 0);
    unsigned crop_w = w, crop_h = h;
    if (w * full > 256 * h)
        crop_w = h * 256 / full;
    else
        crop_h = w * full / 256;
    if (!crop_w)
        crop_w = 1;
    if (!crop_h)
        crop_h = 1;
    unsigned xs[256];
    for (unsigned x = 0; x < 256; x++)
        xs[x] = (w - crop_w) / 2 + x * crop_w / 256;
    for (unsigned y = 0; y < 384; y++) {
        bool lower = y >= 192;
        unsigned sy = (h - crop_h) / 2 + (y + (lower && gap ? 72 : 0)) * crop_h / full;
        for (unsigned x = 0; x < 256; x++) {
            const uint8_t *p = rgb + 3 * photo_index(orientation, width, height, xs[x], sy);
            uint16_t pixel = 0x8000 | (p[0] >> 3) | ((p[1] >> 3) << 5) | ((p[2] >> 3) << 10);
            buffer[y * 256 + x] =
                (pastel & (lower ? 2 : 1)) ? wallpaper_pastel(pixel, lower) : pixel;
        }
    }
    return publish(buffer, 2);
}

bool wallpaper_set(const uint16_t *frame) { return wallpaper_apply(frame, false, 0); }
