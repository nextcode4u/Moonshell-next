#include "mix.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <sys/stat.h>

bool mix_add(Mix *mix, const char *folder, const char *track)
{
    if (!folder || !track)
        return false;
    const char *drive = strchr(track, ':');
    if (drive) {
        if (drive[1] != '/' || strncasecmp(folder, track, drive - track + 1))
            return false;
        track = drive + 1;
    }
    if (mix->count == MIX_CAPACITY || !track || !*track || strpbrk(track, "\r\n:\\"))
        return false;
    const char *base = strchr(folder, '/');
    if (!base)
        return false;
    char path[MEDIA_PATH];
    int n = snprintf(path, sizeof path, "%s%s%s", track[0] == '/' ? "" : base,
                     track[0] == '/' || base[strlen(base) - 1] == '/' ? "" : "/", track);
    if (n <= 1 || n >= (int)sizeof path || strstr(path, "/../") || strstr(path, "//") ||
        strpbrk(path, "\n\r"))
        return false;
    char *item = malloc(n + 1);
    if (!item)
        return false;
    memcpy(item, path, n + 1);
    mix->path[mix->count++] = item;
    return true;
}
bool mix_move(Mix *mix, unsigned from, unsigned to)
{
    if (from >= mix->count || to >= mix->count)
        return false;
    char *item = mix->path[from];
    if (from < to)
        memmove(mix->path + from, mix->path + from + 1, (to - from) * sizeof(item));
    if (to < from)
        memmove(mix->path + to + 1, mix->path + to, (from - to) * sizeof(item));
    mix->path[to] = item;
    return true;
}
bool mix_remove(Mix *mix, unsigned at)
{
    if (at >= mix->count)
        return false;
    free(mix->path[at]);
    mix->count--;
    memmove(mix->path + at, mix->path + at + 1, (mix->count - at) * sizeof(char *));
    mix->path[mix->count] = NULL;
    return true;
}
void mix_clear(Mix *mix)
{
    while (mix->count)
        mix_remove(mix, mix->count - 1);
}

bool mix_save(const Mix *mix, const char *name, char result[48])
{
    if (!mix->count || strlen(name) > 24 || *name == '.' || *name == ' ' ||
        strpbrk(name, "/\\:\n\r*?\"<>|"))
        return false;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++)
        if (*p < 32)
            return false;
    FILE *f = NULL;
    for (int i = 1; i <= 999; i++) {
        if (*name)
            snprintf(result, 48, "%s.m3u8", name);
        else
            snprintf(result, 48, "Mix%03d.m3u8", i);
        struct stat st;
        if (!stat(result, &st)) {
            if (*name)
                return false;
            continue;
        }
        if (errno != ENOENT)
            return false;
        f = fopen(result, "wbx");
        if (f)
            break;
        if (*name || errno != EEXIST)
            return false;
    }
    if (!f)
        return false;
    bool ok = fputs("#EXTM3U\n", f) >= 0;
    for (unsigned i = 0; i < mix->count && ok; i++)
        ok = fprintf(f, "%s\n", mix->path[i]) > 0;
    if (fclose(f) || !ok) {
        remove(result);
        return false;
    }
    f = fopen(result, "rb");
    if (!f)
        return false;
    char line[MEDIA_PATH + 1];
    ok = fgets(line, sizeof line, f) && !strcmp(line, "#EXTM3U\n");
    for (unsigned i = 0; i < mix->count && ok; i++) {
        size_t len = strlen(mix->path[i]);
        ok = fgets(line, sizeof line, f) && !strncmp(line, mix->path[i], len) && line[len] == '\n';
    }
    ok = ok && fgetc(f) == EOF && !ferror(f);
    if (fclose(f) || !ok) {
        remove(result);
        return false;
    }
    return true;
}
