#include "bookmark.h"
#include "reader.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
#define MARKS ROOT "/bookmarks"

static uint32_t mix(uint32_t hash, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    while (size--)
        hash = (hash ^ *p++) * 16777619u;
    return hash;
}

static bool identity(unsigned slot, const char *name, char *path, uint32_t meta[5])
{
    char cwd[1024];
    if (!getcwd(cwd, sizeof(cwd)))
        return false;
    uint32_t hash = mix(2166136261u, cwd, strlen(cwd) + 1);
    hash = mix(hash, name, strlen(name));
    if (slot >= 4)
        return false;
    if (slot)
        snprintf(path, 128, MARKS "/%08lx-%u.mark", (unsigned long)hash, slot + 1);
    else
        snprintf(path, 128, MARKS "/%08lx.mark", (unsigned long)hash);
    FILE *f = fopen(name, "rb");
    if (!f)
        return false;
    unsigned char sample[256];
    bool ok = false;
    if (!fseek(f, 0, SEEK_END)) {
        long size = ftell(f);
        if (size > 0 && !fseek(f, 0, SEEK_SET)) {
            unsigned n = size > 256 ? 256 : size;
            if (fread(sample, 1, n, f) == n) {
                meta[0] = 0x314b4d4d;
                meta[1] = hash;
                meta[2] = size;
                meta[3] = mix(hash, sample, n);
                meta[4] = reader_layout();
                ok = true;
            }
        }
    }
    fclose(f);
    return ok;
}

bool bookmark_store(const char *name, unsigned slot)
{
    char path[128], tmp[136], old[136];
    uint32_t data[7];
    if (!identity(slot, name, path, data) || page >= page_capacity ||
        (mkdir(ROOT, 0777) && errno != EEXIST) || (mkdir(MARKS, 0777) && errno != EEXIST))
        return false;
    data[5] = encoding;
    data[6] = page;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    snprintf(old, sizeof(old), "%s.bak", path);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;
    uint32_t hash = mix(mix(2166136261u, data, sizeof(data)), pages, (page + 1) * sizeof(long));
    bool ok = fwrite(data, sizeof(data), 1, f) == 1 &&
              fwrite(pages, sizeof(long), page + 1, f) == page + 1 &&
              fwrite(&hash, sizeof(hash), 1, f) == 1;
    if (fclose(f) || !ok)
        return false;
    struct stat st;
    bool exists = !stat(path, &st);
    if (!exists && errno != ENOENT)
        return false;
    if (exists) {
        if (remove(old) && errno != ENOENT)
            return false;
        if (rename(path, old))
            return false;
    }
    if (rename(tmp, path)) {
        if (exists)
            rename(old, path);
        return false;
    }
    return true;
}

static uint32_t word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

// 2.10 Stable writes four 16-byte slots immediately after its 48-byte header.
// The earlier version 5 layout has different fields and cannot be substituted.
static bool legacy_mark(const char *name, unsigned slot, unsigned size, BookmarkPreview *preview)
{
    const char *dot = strrchr(name, '.');
    char path[1024];
    if (!dot || dot - name > (long)sizeof(path) - 5 || strchr(dot, '/'))
        return false;
    memcpy(path, name, dot - name);
    strcpy(path + (dot - name), ".bkm");
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    unsigned char record[112];
    bool ok = fread(record, 1, sizeof record, f) == sizeof record && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok || word(record) != 6 || memcmp(record + 4, "MoonShell2 bookmark file.", 26))
        return false;
    const unsigned char *item = record + 48 + 16 * slot;
    unsigned offset = word(item), line = word(item + 12);
    if (offset >= size || line > size)
        return false;
    if (!preview)
        return reader_locate(offset);
    *preview = (BookmarkPreview){line + 1, offset, encoding, true};
    return true;
}

static bool fetch(const char *name, unsigned slot, BookmarkPreview *preview)
{
    char path[128], old[136];
    uint32_t meta[5], data[7], check;
    if (!identity(slot, name, path, meta))
        return false;
    FILE *f = fopen(path, "rb");
    if (!f && errno == ENOENT) {
        snprintf(old, sizeof(old), "%s.bak", path);
        f = fopen(old, "rb");
        if (!f && errno == ENOENT)
            return legacy_mark(name, slot, meta[2], preview);
    }
    if (!f)
        return false;
    if (fseek(f, 0, SEEK_END)) {
        fclose(f);
        return false;
    }
    long size = ftell(f);
    rewind(f);
    long *offsets = NULL;
    bool ok = false;
    if (fread(data, sizeof(data), 1, f) != 1 || memcmp(meta, data, sizeof(meta)) ||
        data[5] >= ENCODINGS || data[6] >= READER_MAX_PAGES)
        goto done;
    unsigned count = data[6] + 1;
    if (size != (long)(sizeof(data) + sizeof(check) + count * sizeof(long)))
        goto done;
    offsets = malloc(count * sizeof(long));
    if (!offsets || fread(offsets, sizeof(long), count, f) != count ||
        fread(&check, sizeof(check), 1, f) != 1 || ferror(f) ||
        check != mix(mix(2166136261u, data, sizeof(data)), offsets, count * sizeof(long)))
        goto done;
    for (unsigned i = 0; i < count; i++)
        if (offsets[i] < 0 || (uint32_t)offsets[i] >= meta[2] ||
            (i && offsets[i] <= offsets[i - 1]))
            goto done;
    if (preview) {
        *preview = (BookmarkPreview){count, offsets[count - 1], (Encoding)data[5], false};
        ok = true;
        goto done;
    }
    if (!reader_reserve(count) || !reader_select((Encoding)data[5]))
        goto done;
    memcpy(pages, offsets, count * sizeof(long));
    page = data[6];
    ok = true;
done:
    free(offsets);
    fclose(f);
    return ok;
}

bool bookmark_preview(const char *name, unsigned slot, BookmarkPreview *preview)
{
    return preview && fetch(name, slot, preview);
}

bool bookmark_fetch(const char *name, unsigned slot, unsigned *preview)
{
    if (!preview)
        return fetch(name, slot, NULL);
    BookmarkPreview info;
    if (!fetch(name, slot, &info))
        return false;
    *preview = info.number;
    return true;
}

bool bookmark_save(const char *name) { return bookmark_store(name, 0); }
bool bookmark_load(const char *name) { return bookmark_fetch(name, 0, NULL); }
