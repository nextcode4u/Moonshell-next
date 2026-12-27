#pragma once
#include "folder.h"
#include "settings.h"

enum {
    FILTER_HIDDEN = 1,
    FILTER_SYSTEM = 2,
    FILTER_EMPTY = 4,
    FILTER_READONLY = 8,
    FILTER_ARCHIVE = 16
};

static inline unsigned file_filters(const FileInfo *f, const Preferences *p, bool private_name)
{
    unsigned mask = 0;
    if (!p->show_hidden && (private_name || f->hidden))
        mask |= FILTER_HIDDEN;
    if (p->hide_system && f->system)
        mask |= FILTER_SYSTEM;
    if (!f->folder) {
        if (p->hide_empty && f->empty)
            mask |= FILTER_EMPTY;
        if (p->hide_readonly && f->readonly)
            mask |= FILTER_READONLY;
        if (p->hide_archive && f->archive)
            mask |= FILTER_ARCHIVE;
    }
    return mask;
}
