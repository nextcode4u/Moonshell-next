#pragma once
#include <stdbool.h>
typedef struct {
    const char *name;
    bool folder, hidden, system;
} FileInfo;
void *folder_open(void);
int folder_next(void *dir, FileInfo *entry);
void folder_close(void *dir);
