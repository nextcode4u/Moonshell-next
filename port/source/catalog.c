// Only the current filtered scan determines visibility. The disk index is a tag cache.
#include "catalog.h"
#include "launch.h"
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
#define DATA ROOT "/albums.idx"
#define OLD ROOT "/albums.old"
#define TEMP ROOT "/albums.new"
enum { OLD_MAGIC = 0x31434d4e, MAGIC = 0x32434d4e };
static unsigned hash(const char *s)
{
    unsigned x = 2166136261u;
    while (*s)
        x = (x ^ (uint8_t)*s++) * 16777619u;
    return x;
}
void catalog_free(Catalog *c)
{
    free(c->song);
    free(c->hash);
    names_clear(&c->names);
    *c = (Catalog){0};
}
static Song *find(Catalog *c, const char *path)
{
    unsigned slot = hash(path) % (3 * c->limit);
    while (c->hash[slot]) {
        Song *s = c->song + c->hash[slot] - 1;
        if (!strcmp(s->path, path))
            return s;
        slot = (slot + 1) % (3 * c->limit);
    }
    if (c->count >= 2 * c->limit)
        return NULL;
    if (c->count == c->cap) {
        Song *items = realloc(c->song, (c->cap + 64) * sizeof *items);
        if (!items)
            return NULL;
        c->song = items;
        c->cap += 64;
    }
    char *copy = names_add(&c->names, path);
    if (!copy)
        return NULL;
    Song *s = c->song + c->count;
    *s = (Song){.path = copy};
    c->hash[slot] = ++c->count;
    return s;
}
static bool load(Catalog *c, FILE *f)
{
    uint32_t h[3];
    if (fread(h, 4, 3, f) != 3 || (h[0] != MAGIC && h[0] != OLD_MAGIC) || h[1] > c->limit)
        return false;
    c->serial = h[2];
    if (h[0] == OLD_MAGIC)
        c->dirty = true;
    for (unsigned i = 0; i < h[1]; i++) {
        uint32_t a[7];
        char path[MEDIA_PATH], album[ALBUM_LABEL];
        if (fread(a, 4, 7, f) != 7 || !a[0] || a[0] >= sizeof path || !a[1] ||
            a[1] >= sizeof album || a[4] > c->serial || fread(path, 1, a[0], f) != a[0] ||
            fread(album, 1, a[1], f) != a[1])
            return false;
        path[a[0]] = album[a[1]] = 0;
        if (strlen(path) != a[0] || strlen(album) != a[1] ||
            a[6] != (hash(path) ^ hash(album) ^ a[2] ^ a[3] ^ a[4] ^ a[5]))
            return false;
        Song *s = find(c, path);
        if (!s || s->album)
            return false;
        s->size = h[0] == OLD_MAGIC ? 0 : a[2];
        s->stamp = a[3];
        s->added = a[4];
        s->order = a[5];
        s->album = names_add(&c->names, album);
        if (!s->album)
            return false;
    }
    return fgetc(f) == EOF && !ferror(f);
}
bool catalog_begin(Catalog *c, unsigned limit)
{
    catalog_free(c);
    if (!limit || limit > 16384)
        return false;
    c->limit = limit;
    c->hash = calloc(3 * limit, sizeof *c->hash);
    if (!c->hash)
        return false;
    FILE *f = fopen(DATA, "rb");
    if (!f)
        f = fopen(OLD, "rb");
    if (f) {
        bool ok = load(c, f);
        fclose(f);
        if (!ok) {
            catalog_free(c);
            c->limit = limit;
            c->hash = calloc(3 * limit, sizeof *c->hash);
            if (!c->hash)
                return false;
            c->dirty = true;
        }
    }
    return true;
}
bool catalog_visit(Catalog *c, const char *path, unsigned bytes)
{
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode))
        return true;
    // Cached files that disappeared can occupy every old slot. During
    // discovery allow the old and new sets to coexist, then compact once.
    if (!c->hash || c->used >= c->limit)
        return false;
    Song *r = find(c, path);
    if (!r)
        return false;
    if (r->seen)
        return true;
    if (r->album && r->size == bytes && r->stamp == (uint32_t)st.st_mtime) {
        r->seen = true;
        c->used++;
        c->matched++;
        return true;
    }
    static TrackInfo tags;
    tags_read(path, &tags, false);
    c->parsed++;
    char album[ALBUM_LABEL];
    if (tags.album[0])
        album_label(&tags, album);
    else {
        const char *end = strrchr(path, '/'), *s = end;
        if (s)
            while (s > path && s[-1] != '/')
                s--;
        if (s && s < end && end[-1] != ':')
            snprintf(album, sizeof album, "%.*s", (int)(end - s), s);
        else
            strcpy(album, "(Untagged)");
    }
    r->album = names_add(&c->names, album);
    if (!r->album)
        return false;
    r->seen = true;
    c->used++;
    r->size = bytes;
    r->stamp = st.st_mtime;
    r->order = ((uint32_t)(tags.disc ? tags.disc : 1) << 16) | (tags.number ? tags.number : 65535);
    if (!r->added && c->serial < UINT32_MAX)
        r->added = ++c->serial;
    c->dirty = true;
    return true;
}
static bool owned(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return errno == ENOENT;
    uint32_t magic;
    bool ok = fread(&magic, 4, 1, f) && (magic == MAGIC || magic == OLD_MAGIC);
    return !fclose(f) && ok;
}
bool catalog_finish(Catalog *c, bool persist)
{
    // Release the hash before allocating the shelf and drop stale entries
    // even on a partial scan. Never persist an incomplete generation.
    free(c->hash);
    c->hash = NULL;
    if (c->count != c->used) {
        unsigned kept = 0;
        for (unsigned i = 0; i < c->count; i++)
            if (c->song[i].seen)
                c->song[kept++] = c->song[i];
        c->count = kept;
        c->dirty = true;
    }
    if (!persist || !c->dirty)
        return true;
    if ((mkdir(ROOT, 0777) && errno != EEXIST) || !owned(DATA) || !owned(OLD) || !owned(TEMP))
        return false;
    FILE *f = fopen(TEMP, "wb");
    if (!f)
        return false;
    uint32_t h[] = {MAGIC, c->used, c->serial};
    bool ok = fwrite(h, 4, 3, f) == 3;
    for (unsigned i = 0; ok && i < c->count; i++) {
        Song *s = c->song + i;
        if (!s->seen)
            continue;
        uint32_t a[] = {strlen(s->path),
                        strlen(s->album),
                        s->size,
                        s->stamp,
                        s->added,
                        s->order,
                        hash(s->path) ^ hash(s->album) ^ s->size ^ s->stamp ^ s->added ^ s->order};
        ok = fwrite(a, 4, 7, f) == 7 && fwrite(s->path, 1, a[0], f) == a[0] &&
             fwrite(s->album, 1, a[1], f) == a[1];
    }
    if (fclose(f) || !ok) {
        remove(TEMP);
        return false;
    }
    if (remove(OLD) && errno != ENOENT)
        return false;
    bool moved = !rename(DATA, OLD);
    if (!moved && errno != ENOENT)
        return false;
    if (rename(TEMP, DATA)) {
        if (moved)
            rename(OLD, DATA);
        return false;
    }
    if (moved)
        remove(OLD);
    return true;
}
