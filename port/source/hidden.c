#include "hidden.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>

enum { MAX_PATHS = 64 };
static char *paths[MAX_PATHS];
static const char *children[MAX_PATHS];
static unsigned count, matches;

void hidden_read(FILE *f)
{
    matches = 0;
    while (count)
        free(paths[--count]);
    if (!f)
        return;
    char line[1028];
    while (count < MAX_PATHS && fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            do
                c = fgetc(f);
            while (c != EOF && c != '\n');
            continue;
        }
        char *path = line;
        if (!strncmp(path, "\xef\xbb\xbf", 3))
            path += 3;
        path[strcspn(path, "\r\n")] = 0;
        for (char *p = path; *p; p++)
            if (*p == '\\')
                *p = '/';
        size_t n = strlen(path);
        if (n && path[n - 1] == '/')
            path[--n] = 0;
        if (n < 2 || n >= 1024 || *path != '/' || strstr(path, "//"))
            continue;
        char *copy = malloc(n + 1);
        if (!copy)
            break;
        paths[count++] = memcpy(copy, path, n + 1);
    }
}

void hidden_load(void)
{
    FILE *f = fopen("/moonshell-next/hidepath.ini", "rb");
    if (!f && errno == ENOENT)
        f = fopen("/moonshl2/hidepath.ini", "rb");
    if (!f && errno == ENOENT)
        f = fopen("/fishell2/hidepath.ini", "rb");
    hidden_read(f);
    if (f)
        fclose(f);
}

// Resolve parent paths once per scan. A rule for /media/private must
// never hide /other/private or the similarly named /media/private2.
void hidden_folder(const char *cwd)
{
    matches = 0;
    const char *root = strchr(cwd, '/');
    if (!root)
        return;
    size_t len = strlen(root);
    while (len && root[len - 1] == '/')
        len--;
    for (unsigned i = 0; i < count; i++) {
        const char *slash = strrchr(paths[i], '/');
        if ((size_t)(slash - paths[i]) == len && !strncasecmp(root, paths[i], len))
            children[matches++] = slash + 1;
    }
}

bool hidden_child(const char *name)
{
    for (unsigned i = 0; i < matches; i++)
        if (!strcasecmp(children[i], name))
            return true;
    return false;
}
