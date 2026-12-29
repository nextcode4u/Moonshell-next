#include "wallpaper.h"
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

static uint32_t checksum(uint32_t serial, const uint16_t *frame)
{
    uint32_t hash = 2166136261u ^ serial;
    if (frame)
        for (int i = 0; i < PIXELS; i++)
            hash = (hash ^ frame[i]) * 16777619u;
    return hash;
}

// New snapshots alternate slots so an interrupted write leaves the last choice usable.
static bool load_slot(int slot, uint32_t *serial, bool *enabled, uint16_t *pixels)
{
    FILE *f = fopen(slots[slot], "rb");
    if (!f)
        return false;
    uint32_t header[4];
    bool ok = fread(header, sizeof header, 1, f) == 1 && header[0] == 0x3157534d && header[1] &&
              header[2] <= 1;
    if (ok && header[2])
        ok = fread(pixels, 2, PIXELS, f) == PIXELS;
    if (ok)
        ok = fgetc(f) == EOF && !ferror(f) &&
             header[3] == checksum(header[1], header[2] ? pixels : NULL);
    if (fclose(f) || !ok)
        return false;
    *serial = header[1];
    *enabled = header[2];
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
    bool use_frame = false;
    for (int i = 0; i < 2; i++) {
        uint32_t serial;
        bool enabled;
        if (load_slot(i, &serial, &enabled, buffer) && serial > generation) {
            current = i;
            generation = serial;
            use_frame = enabled;
            if (enabled)
                memcpy(buffer + PIXELS, buffer, PIXELS * 2);
        }
    }
    if (current >= 0) {
        if (use_frame) {
            memcpy(buffer, buffer + PIXELS, PIXELS * 2);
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

bool wallpaper_set(const uint16_t *frame)
{
    if (generation == UINT32_MAX || (mkdir(ROOT, 0777) && errno != EEXIST))
        return false;
    int next = current == 0 ? 1 : 0;
    uint16_t *buffer = malloc(PIXELS * 4);
    if (!buffer)
        return false;
    if (frame)
        for (int i = 0; i < PIXELS; i++)
            buffer[i] = frame[i] | 0x8000;
    uint32_t header[] = {0x3157534d, generation + 1, frame != NULL,
                         checksum(generation + 1, frame ? buffer : NULL)};
    struct stat st;
    bool exists = stat(slots[next], &st) == 0;
    if (exists) {
        uint32_t magic;
        FILE *check = fopen(slots[next], "rb");
        if (!check)
            goto fail;
        bool own = fread(&magic, sizeof magic, 1, check) == 1 && magic == header[0];
        if (fclose(check) || !own)
            goto fail;
    } else if (errno != ENOENT)
        goto fail;
    FILE *out = fopen(slots[next], exists ? "wb" : "wbx");
    if (!out)
        goto fail;
    bool ok = fwrite(header, sizeof header, 1, out) == 1 &&
              (!frame || fwrite(buffer, 2, PIXELS, out) == PIXELS);
    uint32_t serial;
    bool enabled;
    if (fclose(out) || !ok || !load_slot(next, &serial, &enabled, buffer + PIXELS) ||
        serial != generation + 1 || enabled != (frame != NULL) ||
        (frame && memcmp(buffer, buffer + PIXELS, PIXELS * 2)))
        goto fail;
    free(active);
    active = frame ? buffer : NULL;
    if (!frame)
        free(buffer);
    current = next;
    generation = serial;
    return true;
fail:
    free(buffer);
    return false;
}
