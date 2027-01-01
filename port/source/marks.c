#include "marks.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <sys/stat.h>
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
typedef struct {
    uint32_t magic, generation, bytes, stamp;
    Marks marks;
    char path[MEDIA_PATH];
    uint32_t check;
} Record;
// The first format stored four times and two offsets without labels.
typedef struct {
    uint32_t magic, generation, bytes, stamp, time[4];
    int32_t video, captions;
    char path[MEDIA_PATH];
    uint32_t check;
} LegacyMarks;
static uint32_t hash(const void *data, size_t n)
{
    const unsigned char *p = data;
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}
static bool sane(const Marks *m)
{
    for (unsigned i = 0; i < 4; i++)
        if (m->time[i] > 604801 || !memchr(m->label[i], 0, sizeof m->label[i]) ||
            m->voice[i] > 9999 || strpbrk(m->label[i], "\n\r"))
            return false;
    return m->video >= -5000 && m->video <= 5000 && m->captions >= -5000 && m->captions <= 5000;
}
static int inspect(const char *file, Record *r, const char *path)
{
    FILE *f = fopen(file, "rb");
    if (!f)
        return errno == ENOENT ? 0 : -1;
    size_t n = fread(r, 1, sizeof *r, f);
    bool ok = fgetc(f) == EOF && !ferror(f);
    if (fclose(f) || !ok)
        return -1;
    if (n == sizeof(LegacyMarks)) {
        LegacyMarks old;
        memcpy(&old, r, sizeof old);
        if (old.magic != 0x314D4E4D || old.check != hash(&old, offsetof(LegacyMarks, check)))
            return -1;
        memset(r, 0, sizeof *r);
        r->generation = old.generation;
        r->bytes = old.bytes;
        r->stamp = old.stamp;
        memcpy(r->marks.time, old.time, sizeof old.time);
        r->marks.video = old.video;
        r->marks.captions = old.captions;
        memcpy(r->path, old.path, sizeof old.path);
    } else if (n != sizeof *r || r->magic != 0x324D4E4D ||
               r->check != hash(r, offsetof(Record, check)))
        return -1;
    if (!r->generation || !sane(&r->marks) || !memchr(r->path, 0, sizeof r->path) ||
        strcmp(path, r->path))
        return -1;
    return 1;
}
// Single-threaded UI. Keep the two records off the ARM9 stack.
static bool access_marks(const char *path, Marks *out, const Marks *in)
{
    static Record r[2];
    char file[2][96];
    int status[2];
    struct stat st;
    if (!path || *path != '/' || strlen(path) >= MEDIA_PATH || stat(path, &st) ||
        !S_ISREG(st.st_mode) || st.st_size <= 0)
        return false;
    if (in && (!sane(in) || (mkdir(ROOT "/marks", 0777) && errno != EEXIST)))
        return false;
    int newest = -1;
    for (int i = 0; i < 2; i++) {
        snprintf(file[i], sizeof file[i], ROOT "/marks/%08lx.%d",
                 (unsigned long)hash(path, strlen(path)), i);
        status[i] = inspect(file[i], r + i, path);
        if (status[i] == 1 && (newest < 0 || r[i].generation > r[newest].generation))
            newest = i;
    }
    if (out) {
        if (newest < 0 || r[newest].bytes != (uint32_t)st.st_size ||
            r[newest].stamp != (uint32_t)st.st_mtime)
            return false;
        *out = r[newest].marks;
        return true;
    }
    int i = newest < 0 ? (status[0] < 0) : 1 - newest;
    if (status[i] < 0)
        return false;
    Record *m = r + i;
    memset(m, 0, sizeof *m);
    m->magic = 0x324D4E4D;
    m->generation = newest < 0 ? 1 : r[newest].generation + 1;
    if (!m->generation)
        return false;
    m->marks = *in;
    m->bytes = st.st_size;
    m->stamp = st.st_mtime;
    strcpy(m->path, path);
    m->check = hash(m, offsetof(Record, check));
    FILE *f = fopen(file[i], status[i] ? "wb" : "wbx");
    if (!f)
        return false;
    bool ok = fwrite(m, 1, sizeof *m, f) == sizeof *m;
    uint32_t expected = m->check;
    return !fclose(f) && ok && inspect(file[i], m, path) == 1 && m->check == expected;
}
bool marks_read(const char *path, Marks *out)
{
    *out = (Marks){0};
    return access_marks(path, out, NULL);
}
bool marks_save(const char *path, const Marks *in) { return access_marks(path, NULL, in); }
