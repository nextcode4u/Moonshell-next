#pragma once
#include <stdbool.h>
#include "reader.h"
typedef struct {
    unsigned number;
    long offset;
    Encoding enc;
    bool classic;
} BookmarkPreview;
bool bookmark_preview(const char *name, unsigned slot, BookmarkPreview *preview);
bool bookmark_save(const char *name);
bool bookmark_load(const char *name);
bool bookmark_store(const char *name, unsigned slot);
bool bookmark_fetch(const char *name, unsigned slot, unsigned *preview);
