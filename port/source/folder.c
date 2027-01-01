#include "folder.h"
#include <blocksds_version.h>
#include <stdlib.h>
#include <unistd.h>
#include "launch.h"

void *folder_open(void)
{
    char path[MEDIA_PATH];
    return getcwd(path, sizeof path) ? folder_open_at(path) : NULL;
}

#if BLOCKSDS_VERSION_EQUALS(2, 1, 0) && !defined(PORTABLE_DIRECTORY)
// Use the exact FatFs ABI supplied with this SDK. Attributes are already in
// each directory record, avoiding a second name lookup per visible item.
#define f_opendir libnds_f_opendir
#define f_readdir libnds_f_readdir
#define f_closedir libnds_f_closedir
#include "../fatfs/ff.h"
typedef struct {
    DIR dir;
    FILINFO info;
} Scan;

void *folder_open_at(const char *path)
{
    Scan *scan = calloc(1, sizeof(*scan));
    if (scan && f_opendir(&scan->dir, path) != FR_OK) {
        free(scan);
        return NULL;
    }
    return scan;
}

int folder_next(void *dir, FileInfo *entry)
{
    Scan *scan = dir;
    FILINFO *info = &scan->info;
    if (f_readdir(&scan->dir, info) != FR_OK)
        return -1;
    if (!info->fname[0])
        return 0;
    *entry = (FileInfo){info->fname,
                        info->fattrib & AM_DIR,
                        info->fattrib & AM_HID,
                        info->fattrib & AM_SYS,
                        info->fattrib & AM_RDO,
                        info->fattrib & AM_ARC,
                        !info->fsize,
                        info->fsize};
    return 1;
}

void folder_close(void *dir)
{
    Scan *scan = dir;
    f_closedir(&scan->dir);
    free(scan);
}
#else
#include <dirent.h>
#include <errno.h>
#include <fat.h>
#include <sys/stat.h>
#include <string.h>
typedef struct {
    DIR *dir;
    char path[MEDIA_PATH];
    size_t base;
} Scan;

void *folder_open_at(const char *path)
{
    Scan *scan = calloc(1, sizeof(*scan));
    if (!scan)
        return NULL;
    int n = snprintf(scan->path, sizeof scan->path, "%s%s", path,
                     *path && path[strlen(path) - 1] == '/' ? "" : "/");
    if (n < 0 || n >= (int)sizeof scan->path || !(scan->dir = opendir(path))) {
        free(scan);
        return NULL;
    }
    scan->base = n;
    return scan;
}

int folder_next(void *dir, FileInfo *entry)
{
    errno = 0;
    Scan *scan = dir;
    struct dirent *d = readdir(scan->dir);
    if (!d || !d->d_name[0])
        return errno ? -1 : 0;
    if (strlen(d->d_name) >= sizeof scan->path - scan->base)
        return -1;
    strcpy(scan->path + scan->base, d->d_name);
    struct stat st;
    bool folder = d->d_type == DT_DIR;
    if (!folder) {
        if (stat(scan->path, &st))
            return -1;
        folder = S_ISDIR(st.st_mode);
    }
    int attr = FAT_getAttr(scan->path);
    if (attr < 0)
        attr = 0;
    *entry = (FileInfo){d->d_name,
                        folder,
                        attr & ATTR_HIDDEN,
                        attr & ATTR_SYSTEM,
                        attr & ATTR_READONLY,
                        attr & ATTR_ARCHIVE,
                        !folder && st.st_size == 0,
                        folder ? 0 : st.st_size};
    return 1;
}

void folder_close(void *dir)
{
    Scan *scan = dir;
    closedir(scan->dir);
    free(scan);
}
#endif
