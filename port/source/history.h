#pragma once
#include <stdbool.h>
#include "launch.h"
enum { RECENTS = 8 };
typedef struct {
    unsigned count;
    char files[RECENTS][MEDIA_PATH];
} History;
bool history_read(History *h);
bool history_add(const char *path);
bool history_clear(void);
