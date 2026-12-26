#include "folder.h"
#include <blocksds_version.h>
#include <stdlib.h>
#include <unistd.h>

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

void *folder_open(void)
{
    char path[1024];
    if (!getcwd(path, sizeof(path)))
        return NULL;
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
void *folder_open(void) { return opendir("."); }

int folder_next(void *dir, FileInfo *entry)
{
    errno = 0;
    struct dirent *d = readdir(dir);
    if (!d || !d->d_name[0])
        return errno ? -1 : 0;
    struct stat st;
    bool folder = d->d_type == DT_DIR;
    if (!folder) {
        if (stat(d->d_name, &st))
            return -1;
        folder = S_ISDIR(st.st_mode);
    }
    int attr = FAT_getAttr(d->d_name);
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

void folder_close(void *dir) { closedir(dir); }
#endif
