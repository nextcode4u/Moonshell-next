#include "music_resume.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif

static const char *const files[] = {ROOT "/music0.pos", ROOT "/music1.pos"};
typedef struct {
    uint32_t magic, generation, second, bytes, stamp;
    char path[MEDIA_PATH];
    uint32_t check;
} Record;
enum { MAGIC = 0x31524d4e };

static bool valid(const char *path)
{
    return path && path[0] == '/' && path[1] && !strpbrk(path, "\r\n:\\") &&
           !strstr(path, "/../") && !strstr(path, "/./") && !strstr(path, "//") &&
           strlen(path) < MEDIA_PATH;
}

static uint32_t checksum(const Record *r)
{
    const unsigned char *p = (const unsigned char *)r;
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < sizeof(*r) - sizeof(r->check); i++)
        hash = (hash ^ p[i]) * 16777619u;
    return hash;
}

// Never overwrite a file that we cannot identify as ours.
static int read_slot(unsigned i, Record *r)
{
    FILE *f = fopen(files[i], "rb");
    if (!f)
        return errno == ENOENT ? 0 : -1;
    bool ok = fread(r, 1, sizeof *r, f) == sizeof *r && fgetc(f) == EOF && !ferror(f);
    if (fclose(f) || !ok || r->magic != MAGIC || !memchr(r->path, 0, sizeof r->path) ||
        !valid(r->path) || !r->generation || r->second > 604800 || checksum(r) != r->check)
        return -1;
    return 1;
}

static int newest(Record *r, int status[2])
{
    status[0] = read_slot(0, r);
    status[1] = read_slot(1, r + 1);
    if (status[0] != 1)
        return status[1] == 1 ? 1 : -1;
    return status[1] == 1 && r[1].generation > r[0].generation ? 1 : 0;
}

static bool metadata(const char *path, struct stat *st)
{
    return valid(path) && !stat(path, st) && S_ISREG(st->st_mode) && st->st_size > 0 &&
           (uint64_t)st->st_size <= UINT32_MAX;
}

bool resume_music_store(const char *path, unsigned second)
{
    struct stat st;
    if (!metadata(path, &st) || second > 604800 || (mkdir(ROOT, 0777) && errno != EEXIST))
        return false;
    Record r[2];
    int status[2], prev = newest(r, status);
    int next = prev < 0 ? (status[0] < 0 ? 1 : 0) : 1 - prev;
    if (status[next] < 0 || (prev >= 0 && r[prev].generation == UINT32_MAX))
        return false;
    Record *w = r + next;
    memset(w, 0, sizeof *w);
    w->magic = MAGIC;
    w->generation = prev < 0 ? 1 : r[prev].generation + 1;
    w->second = second;
    w->bytes = st.st_size;
    w->stamp = (uint32_t)st.st_mtime;
    strcpy(w->path, path);
    w->check = checksum(w);
    FILE *f = fopen(files[next], status[next] ? "wb" : "wbx");
    if (!f)
        return false;
    bool ok = fwrite(w, 1, sizeof *w, f) == sizeof *w;
    if (fclose(f) || !ok)
        return false;
    return read_slot(next, r + 1 - next) == 1 && !memcmp(r, r + 1, sizeof *r);
}

bool resume_music_read(char path[MEDIA_PATH], unsigned *second)
{
    Record r[2];
    int status[2], slot = newest(r, status);
    struct stat st;
    if (slot < 0 || !metadata(r[slot].path, &st) || r[slot].bytes != st.st_size ||
        r[slot].stamp != (uint32_t)st.st_mtime)
        return false;
    strcpy(path, r[slot].path);
    *second = r[slot].second;
    return true;
}
void resume_music_clear(void)
{
    Record r;
    for (unsigned i = 0; i < 2; i++)
        if (read_slot(i, &r) == 1)
            remove(files[i]);
}
