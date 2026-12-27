#include "accessories.h"
#include "launch.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#ifndef HOST_CHECK
#include <fat.h>
#endif
#ifndef NEXT_ROOT
#define NEXT_ROOT "/moonshell-next"
#define CLASSIC_ROOT "/moonshl2"
#define APP_ROOT "/apps/Moonshell-next"
#endif
typedef struct {
    char ext[16];
    char *path;
    bool exact;
} Handler;
static Handler handlers[64];
static char *apps[64];
static unsigned used, app_count;
const char *accessory(unsigned index) { return index < app_count ? apps[index] : NULL; }
const char *handler_for(const char *file)
{
    const char *ext = strrchr(file, '.');
    if (!ext || !strcasecmp(ext, ".nds"))
        return NULL;
    for (unsigned i = 0; i < used; i++)
        if (!strcasecmp(handlers[i].ext, ext + 1))
            return handlers[i].path;
    return NULL;
}
static void discover(const char *folder, bool extensions)
{
    DIR *d = opendir(folder);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)) && *e->d_name) {
        const char *name = e->d_name, *dot = strrchr(name, '.');
        if (*name == '.' || !dot || strcasecmp(dot, ".nds") ||
            !strcasecmp(name, "moonshell-next.nds"))
            continue;
        char path[MEDIA_PATH];
        int len = snprintf(path, sizeof path, "%s/%s", folder, name);
        if (len < 0 || len >= MEDIA_PATH)
            continue;
        // A folder ending in .nds must not claim a handler or a launch slot.
        struct stat st;
        if (stat(path, &st) || !S_ISREG(st.st_mode))
            continue;
        if (!extensions) {
            if (app_count < sizeof apps / sizeof *apps) {
                char *copy = strdup(path);
                if (copy)
                    apps[app_count++] = copy;
            }
            continue;
        }
        size_t n = strcspn(name, ".");
        if (!n || n >= sizeof handlers[0].ext || !isalnum((unsigned char)name[0]))
            continue;
        unsigned i = 0;
        while (i < used && (strlen(handlers[i].ext) != n || strncasecmp(name, handlers[i].ext, n)))
            i++;
        bool exact = name + n == dot;
        if (i >= 64)
            continue;
        if (i < used) {
            if (strncmp(handlers[i].path, folder, strlen(folder)) ||
                (handlers[i].exact && !exact) ||
                (handlers[i].exact == exact && strcasecmp(handlers[i].path, path) <= 0))
                continue;
        }
        char *copy = strdup(path);
        if (!copy)
            continue;
        if (i == used)
            used++;
        else
            free(handlers[i].path);
        handlers[i] = (Handler){.path = copy, .exact = exact};
        memcpy(handlers[i].ext, name, n);
    }
    closedir(d);
}
static int app_compare(const void *a, const void *b)
{
    const char *x = *(const char *const *)a, *y = *(const char *const *)b;
    int order = strcasecmp(strrchr(x, '/'), strrchr(y, '/'));
    return order ? order : strcmp(x, y);
}
void discover_apps(void)
{
    while (used)
        free(handlers[--used].path);
    while (app_count)
        free(apps[--app_count]);
    discover(NEXT_ROOT "/extlink", true);
    discover(CLASSIC_ROOT "/extlink", true);
    discover(NEXT_ROOT "/launch", false);
    discover(CLASSIC_ROOT "/launch", false);
    discover(APP_ROOT, false);
    qsort(apps, app_count, sizeof apps[0], app_compare);
}
static bool alias(const char *path, char out[256])
{
    char prefix[MEDIA_PATH];
    const char *p = strchr(path, '/');
    if (!p || strlen(path) >= sizeof prefix)
        return false;
    size_t len = 0;
    while (*p) {
        const char *end = strchr(++p, '/');
        if (!end)
            end = p + strlen(p);
        if (end == p)
            return false;
        memcpy(prefix, path, end - path);
        prefix[end - path] = 0;
        char part[32] = {0};
#ifndef HOST_CHECK
        if (!FAT_getShortNameFor(prefix, part))
            return false;
#endif
        if (!*part) {
            if (end - p > 12)
                return false;
            memcpy(part, p, end - p);
        }
        if (len + 1 + strlen(part) >= 256)
            return false;
        out[len++] = '/';
        strcpy(out + len, part);
        len += strlen(part);
        p = end;
    }
    return len > 1;
}
#define RECORD CLASSIC_ROOT "/extlink.dat"
#define TEMP CLASSIC_ROOT "/msnext.tmp"
#define BACKUP CLASSIC_ROOT "/msnext.orig"
bool publish_ext0(const char *application, const char *media)
{
    char a[256], b[256];
    if (!alias(application, a) || !alias(media, b))
        return false;
    FILE *f = fopen(TEMP, "wbx");
    if (!f)
        return false;
    bool ok = ext0_write(f, application, media, a, b);
    if (fclose(f) || !ok) {
        remove(TEMP);
        return false;
    }
    f = fopen(TEMP, "rb");
    char check[MEDIA_PATH];
    ok = f && ext0_read(f, check) && !strcmp(check, strchr(media, '/'));
    if (f)
        fclose(f);
    if (!ok) {
        remove(TEMP);
        return false;
    }
    bool preserved = false;
    f = fopen(RECORD, "rb");
    if (f) {
        bool record = ext0_read(f, check);
        fclose(f);
        if (!record) {
            if (!access(BACKUP, F_OK) || errno != ENOENT || rename(RECORD, BACKUP)) {
                remove(TEMP);
                return false;
            }
            preserved = true;
        } else if (remove(RECORD)) {
            remove(TEMP);
            return false;
        }
    } else if (errno != ENOENT) {
        remove(TEMP);
        return false;
    }
    if (!rename(TEMP, RECORD))
        return true;
    if (preserved)
        rename(BACKUP, RECORD);
    remove(TEMP);
    return false;
}
