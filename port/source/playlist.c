#include "playlist.h"
#include <string.h>
#include <strings.h>

bool playlist_file(const char *name)
{
    const char *ext = strrchr(name, '.');
    return ext && (!strcasecmp(ext, ".m3u") || !strcasecmp(ext, ".m3u8"));
}

static bool local_path(const char *folder, char *line, char *out)
{
    for (char *p = line; *p; p++) {
        if (*p == '\\')
            *p = '/';
        if ((unsigned char)*p < 32)
            return false;
    }
    // Keep all references on the current storage device.
    if (!strncasecmp(line, "sd:/", 4) || !strncasecmp(line, "fat:/", 5)) {
        const char *colon = strchr(line, ':');
        if (strncasecmp(folder, line, colon - line + 1))
            return false;
        line = (char *)colon + 1;
    }
    if (!*line || strchr(line, ':') || !strncmp(line, "//", 2))
        return false;
    const char *root = strchr(folder, '/');
    if (!root)
        return false;
    size_t used = *line == '/' ? 1 : strlen(root);
    if (!used || used >= MEDIA_PATH)
        return false;
    memcpy(out, root, used);
    if (used > 1 && out[used - 1] == '/')
        used--;
    for (;;) {
        char *end = strchr(line, '/');
        if (end)
            *end = 0;
        if (!*line || !strcmp(line, ".")) {
            if (!end)
                return false;
        } else if (!strcmp(line, "..")) {
            if (!end || used == 1)
                return false;
            while (used > 1 && out[used - 1] != '/')
                used--;
            if (used > 1)
                used--;
        } else {
            size_t n = strlen(line);
            if (used + (used > 1) + n >= MEDIA_PATH)
                return false;
            if (used > 1)
                out[used++] = '/';
            memcpy(out + used, line, n);
            used += n;
        }
        if (!end)
            break;
        line = end + 1;
    }
    out[used] = 0;
    return !playlist_file(out);
}

int playlist_next(FILE *f, const char *folder, char path[MEDIA_PATH])
{
    char buf[MEDIA_PATH + 4];
    for (;;) {
        unsigned n = 0;
        bool invalid = false;
        int c;
        while ((c = fgetc(f)) != EOF && c != '\r' && c != '\n') {
            if (!c || n >= sizeof buf - 1)
                invalid = true;
            else
                buf[n++] = c;
        }
        if (c == EOF && ferror(f))
            return -1;
        if (!n && c == EOF)
            return 0;
        if (invalid)
            continue;
        while (n && (buf[n - 1] == ' ' || buf[n - 1] == '\t'))
            n--;
        buf[n] = 0;
        char *p = buf + (n >= 3 && !memcmp(buf, "\xef\xbb\xbf", 3) ? 3 : 0);
        p += strspn(p, " \t");
        if (!*p || *p == '#')
            continue;
        if (*p == '"' && p < buf + n - 1 && buf[n - 1] == '"') {
            p++;
            buf[n - 1] = 0;
        }
        if (local_path(folder, p, path))
            return 1;
    }
}
