// Alternating card-local snapshots. Only replace a recognized older generation.
#include "pocket.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
static const char *const files[] = {ROOT "/listen0.bin", ROOT "/listen1.bin"};
enum { MAGIC = 0x31514d4e, MAX_TIME = 604800 };
static bool safe(const char *s)
{
    return s && *s == '/' && s[1] && strlen(s) < MEDIA_PATH && !strpbrk(s, "\r\n:\\") &&
           !strstr(s, "//") && !strstr(s, "/../") && !strstr(s, "/./") &&
           strcmp(s + strlen(s) - 1, "/");
}
static char *copy_path(const char *s)
{
    char *p = malloc(strlen(s) + 1);
    if (p)
        strcpy(p, s);
    return p;
}
static void drop(Pocket *p, unsigned row)
{
    if (row >= p->count)
        return;
    free(p->recent[row].path);
    --p->count;
    memmove(p->recent + row, p->recent + row + 1, (p->count - row) * sizeof(Played));
    p->recent[p->count] = (Played){0};
    p->changed = true;
}
void pocket_forget(Pocket *p, unsigned row)
{
    if (row < p->count) {
        drop(p, row);
        p->forget_pending = true;
    }
}
void pocket_free(Pocket *p)
{
    mix_clear(&p->queue);
    while (p->count)
        drop(p, p->count - 1);
    *p = (Pocket){0};
}
static bool media(const char *path, struct stat *st)
{
    return safe(path) && !stat(path, st) && S_ISREG(st->st_mode) && st->st_size > 0;
}
bool pocket_valid(const char *path, unsigned bytes, unsigned stamp)
{
    struct stat st;
    return media(path, &st) && bytes == (uint32_t)st.st_size && stamp == (uint32_t)st.st_mtime;
}
bool pocket_record(Pocket *p, const char *path, unsigned second, unsigned length, bool finished)
{
    struct stat st;
    if (!media(path, &st) || length > MAX_TIME || second > MAX_TIME)
        return false;
    unsigned row = 0;
    while (row < p->count && strcasecmp(path, p->recent[row].path))
        row++;
    Played item = {.path = copy_path(path),
                   .bytes = st.st_size,
                   .stamp = st.st_mtime,
                   .second = finished || second >= length ? 0 : second,
                   .length = length};
    if (!item.path)
        return false;
    if (row < p->count) {
        Played *old = p->recent + row;
        if (old->bytes == item.bytes && old->stamp == item.stamp)
            item.plays = old->plays;
        drop(p, row);
    }
    if ((finished || second >= 10) && item.plays != UINT32_MAX)
        item.plays++;
    if (p->count == PLAYS)
        drop(p, PLAYS - 1);
    memmove(p->recent + 1, p->recent, p->count * sizeof(Played));
    p->recent[0] = item;
    p->count++;
    p->changed = true;
    return true;
}
bool pocket_mark(Pocket *p, unsigned index, unsigned second)
{
    struct stat st;
    if (index >= p->queue.count || second > MAX_TIME || !media(p->queue.path[index], &st))
        return false;
    if (p->index == index && p->second == second && p->bytes == (uint32_t)st.st_size &&
        p->stamp == (uint32_t)st.st_mtime)
        return true;
    p->index = index;
    p->second = second;
    p->bytes = st.st_size;
    p->stamp = st.st_mtime;
    p->changed = true;
    return true;
}
void pocket_move(Pocket *p, unsigned from, unsigned to)
{
    if (from == to || !mix_move(&p->queue, from, to))
        return;
    if (p->index == from)
        p->index = to;
    else if (from < p->index && to >= p->index)
        p->index--;
    else if (from > p->index && to <= p->index)
        p->index++;
    p->changed = true;
}
void pocket_remove(Pocket *p, unsigned index)
{
    if (!mix_remove(&p->queue, index))
        return;
    if (index < p->index)
        p->index--;
    else if (index == p->index) {
        if (index >= p->queue.count)
            p->index = 0;
        p->second = p->bytes = p->stamp = 0;
    }
    p->changed = true;
}
bool pocket_append(Pocket *p, const char *cwd, const char *name, bool next)
{
    if (!mix_add(&p->queue, cwd, name))
        return false;
    if (next && p->queue.count > 1)
        pocket_move(p, p->queue.count - 1, p->index + 1);
    p->changed = true;
    return true;
}
typedef struct {
    FILE *file;
    uint32_t sum;
    bool write, verify;
} Stream;
static bool io(Stream *s, void *data, unsigned n)
{
    if (s->verify) {
        unsigned char buf[128];
        for (unsigned i = 0; i < n;) {
            unsigned part = n - i > sizeof buf ? sizeof buf : n - i;
            if (fread(buf, 1, part, s->file) != part || memcmp(buf, (uint8_t *)data + i, part))
                return false;
            i += part;
        }
    } else if ((s->write ? fwrite(data, 1, n, s->file) : fread(data, 1, n, s->file)) != n)
        return false;
    for (unsigned i = 0; i < n; i++)
        s->sum = (s->sum ^ ((uint8_t *)data)[i]) * 16777619u;
    return true;
}
static bool transfer(Stream *s, Pocket *p, uint32_t generation)
{
    uint32_t header[] = {MAGIC,     generation, p->queue.count, p->index,
                         p->second, p->bytes,   p->stamp,       p->count};
    if (!io(s, header, sizeof header) || header[0] != MAGIC || header[1] != generation ||
        header[2] > MIX_CAPACITY || header[3] >= (header[2] ? header[2] : 1) ||
        header[4] > MAX_TIME || header[7] > PLAYS)
        return false;
    if (!s->write) {
        p->index = header[3];
        p->second = header[4];
        p->bytes = header[5];
        p->stamp = header[6];
    }
    for (unsigned i = 0; i < header[2] + header[7]; i++) {
        bool song = i < header[2];
        Played *r = song ? NULL : &p->recent[i - header[2]];
        char buf[MEDIA_PATH];
        char *path = s->write ? (song ? p->queue.path[i] : r->path) : buf;
        uint16_t n = s->write ? strlen(path) : 0;
        if (!io(s, &n, sizeof n) || !n || n >= MEDIA_PATH || !io(s, path, n))
            return false;
        if (!s->write)
            buf[n] = 0;
        if (strlen(path) != n || !safe(path))
            return false;
        if (!song) {
            uint32_t meta[] = {r->bytes, r->stamp, r->second, r->length, r->plays};
            if (!io(s, meta, sizeof meta) || meta[3] > MAX_TIME || meta[2] > meta[3])
                return false;
            if (!s->write) {
                r->bytes = meta[0];
                r->stamp = meta[1];
                r->second = meta[2];
                r->length = meta[3];
                r->plays = meta[4];
                r->path = copy_path(path);
                if (!r->path)
                    return false;
                p->count++;
            }
        } else if (!s->write && !mix_add(&p->queue, "/", path))
            return false;
    }
    uint32_t check = s->sum;
    if (s->write && !s->verify)
        return fwrite(&check, 4, 1, s->file) == 1;
    return fread(&check, 4, 1, s->file) == 1 && check == s->sum && fgetc(s->file) == EOF &&
           !ferror(s->file);
}
static int inspect(unsigned index, uint32_t *generation)
{
    FILE *f = fopen(files[index], "rb");
    if (!f)
        return errno == ENOENT ? 0 : -1;
    uint32_t h[2];
    bool ok = fread(h, 4, 2, f) == 2 && h[0] == MAGIC && h[1];
    if (fclose(f) || !ok)
        return -1;
    *generation = h[1];
    return 1;
}
static int active = -1;
static uint32_t current;
static bool restore(Pocket *p, unsigned slot, uint32_t gen)
{
    FILE *f = fopen(files[slot], "rb");
    if (!f)
        return false;
    Stream s = {f, 2166136261u, false, false};
    bool ok = transfer(&s, p, gen);
    if (fclose(f) || !ok) {
        pocket_free(p);
        return false;
    }
    return true;
}
bool pocket_load(Pocket *p)
{
    uint32_t gen[2] = {0};
    int a = inspect(0, gen), b = inspect(1, gen + 1);
    active = -1;
    current = 0;
    if (!a && !b) {
        pocket_free(p);
        return true;
    }
    for (int i = 0; i < 2; i++) {
        unsigned slot = (gen[1] > gen[0]) ^ i;
        if (!gen[slot])
            continue;
        Pocket *temp = calloc(1, sizeof *temp);
        if (!temp)
            return false;
        bool ok = restore(temp, slot, gen[slot]);
        if (ok) {
            pocket_free(p);
            *p = *temp;
            active = slot;
            current = gen[slot];
        }
        free(temp);
        if (ok)
            return true;
    }
    return false;
}
static bool write_slot(Pocket *p)
{
    if (!p->changed)
        return true;
    if (current == UINT32_MAX || (mkdir(ROOT, 0777) && errno != EEXIST))
        return false;
    unsigned slot = active == 0 ? 1 : 0;
    uint32_t gen;
    int known = inspect(slot, &gen);
    if (known < 0 || (known && active < 0))
        return false;
    FILE *f = fopen(files[slot], known ? "wb" : "wbx");
    if (!f)
        return false;
    Stream s = {f, 2166136261u, true, false};
    bool ok = transfer(&s, p, current + 1);
    if (fclose(f) || !ok)
        return false;
    // Verify directly against the live queue, without allocating a second
    // copy of every path while the decoder owns the rest of the heap.
    f = fopen(files[slot], "rb");
    if (!f)
        return false;
    Stream check = {f, 2166136261u, true, true};
    ok = transfer(&check, p, current + 1);
    if (fclose(f))
        ok = false;
    if (ok) {
        active = slot;
        current++;
        p->changed = false;
    }
    return ok;
}

bool pocket_store(Pocket *p)
{
    if (!write_slot(p))
        return false;
    if (p->forget_pending) {
        // Replace the fallback too, so recovery cannot revive forgotten
        // entries. Ordinary saves still write only once.
        p->changed = true;
        if (!write_slot(p))
            return false;
        p->forget_pending = false;
    }
    return true;
}

bool pocket_enqueue_live(Pocket *p, const char *folder, const char *playing, int occurrence,
                         const char *selection, bool next)
{
    Mix *q = &p->queue;
    unsigned old = q->count;
    if (old >= MIX_CAPACITY || !mix_add(q, folder, playing))
        return false;
    // Keep the actual occurrence for repeated tracks. When entering from the
    // browser, prefer a matching saved position over the first duplicate.
    const char *absolute = q->path[old];
    if (occurrence < 0) {
        if (p->index < old && !strcasecmp(absolute, q->path[p->index]))
            occurrence = p->index;
        else
            for (unsigned i = 0; i < old; i++)
                if (!strcasecmp(absolute, q->path[i])) {
                    occurrence = i;
                    break;
                }
    }
    bool insert = occurrence < 0;
    if (!insert) {
        bool matches = (unsigned)occurrence < old && !strcasecmp(absolute, q->path[occurrence]);
        mix_remove(q, old);
        if (!matches)
            return false;
    }
    if (!mix_add(q, folder, selection)) {
        if (insert)
            mix_remove(q, old);
        return false;
    }
    if (insert) {
        mix_move(q, old, 0);
        occurrence = 0;
    }
    if (insert || p->index != (unsigned)occurrence)
        p->second = p->bytes = p->stamp = 0;
    p->index = occurrence;
    if (next)
        mix_move(q, q->count - 1, p->index + 1);
    p->changed = true;
    return true;
}
