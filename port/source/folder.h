#pragma once
#include <stdbool.h>
typedef struct {
    const char *name;
    bool folder, hidden, system, readonly, archive, empty;
    unsigned bytes;
} FileInfo;
void *folder_open(void);
void *folder_open_at(const char *path);
int folder_next(void *dir, FileInfo *entry);
void folder_close(void *dir);
