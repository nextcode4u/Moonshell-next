#include "history.h"
#include <errno.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
#define DATA ROOT "/recent.txt"
#define OLD ROOT "/recent.bak"
#define NEW ROOT "/recent.tmp"
static bool valid(const char *p)
{
    return *p == '/' && p[1] && !strpbrk(p, "\r\n:\\") && strlen(p) < MEDIA_PATH &&
           !strstr(p, "/../") && !strstr(p, "//") && !strstr(p, "/./");
}
static bool read_list(History *h, const char *path)
{
    h->count = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    char line[MEDIA_PATH + 2];
    bool ok = fgets(line, sizeof line, f) && !strcmp(line, "MSN1\n");
    while (ok && fgets(line, sizeof line, f)) {
        if (!strcmp(line, "end\n")) {
            bool done = fgetc(f) == EOF && !ferror(f);
            fclose(f);
            return done;
        }
        size_t n = strcspn(line, "\n");
        if (line[n] != '\n' || h->count >= RECENTS)
            break;
        line[n] = 0;
        if (!valid(line))
            break;
        strcpy(h->files[h->count++], line);
    }
    fclose(f);
    return false;
}
bool history_read(History *h)
{
    if (read_list(h, DATA))
        return true;
    if (read_list(h, OLD))
        return true;
    h->count = 0;
    struct stat st;
    return stat(DATA, &st) != 0 && errno == ENOENT && stat(OLD, &st) != 0 && errno == ENOENT;
}
// Never replace or clear another program's file at a shared name.
static bool managed(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return errno == ENOENT;
    char tag[5];
    bool ours = fread(tag, 1, sizeof tag, f) == sizeof tag && !memcmp(tag, "MSN1\n", sizeof tag);
    return !fclose(f) && ours;
}
static bool discard(const char *p) { return !remove(p) || errno == ENOENT; }
bool history_clear(void)
{
    if (!managed(DATA) || !managed(OLD) || !managed(NEW))
        return false;
    bool a = discard(DATA), b = discard(OLD), c = discard(NEW);
    return a && b && c;
}
bool history_add(const char *path)
{
    static History h;
    if (!valid(path) || !history_read(&h))
        return false;
    if (h.count && !strcasecmp(path, h.files[0]))
        return true;
    if (mkdir(ROOT, 0777) && errno != EEXIST)
        return false;
    if (!managed(DATA) || !managed(OLD) || !managed(NEW))
        return false;
    FILE *f = fopen(NEW, "wb");
    if (!f)
        return false;
    bool ok = fprintf(f, "MSN1\n%s\n", path) > 0;
    unsigned count = 1;
    for (unsigned i = 0; ok && i < h.count && count < RECENTS; i++) {
        if (!strcasecmp(path, h.files[i]))
            continue;
        ok = fprintf(f, "%s\n", h.files[i]) > 0;
        count++;
    }
    ok = ok && fputs("end\n", f) >= 0 && !ferror(f);
    if (fclose(f) || !ok || !read_list(&h, NEW) || h.count != count || strcmp(h.files[0], path))
        return false;
    if (read_list(&h, DATA)) {
        if (!discard(OLD) || rename(DATA, OLD))
            return false;
    } else if (!discard(DATA))
        return false;
    return !rename(NEW, DATA);
}
