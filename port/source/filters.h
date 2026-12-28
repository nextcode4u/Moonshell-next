#pragma once
#include <string.h>
#include <strings.h>
#include "folder.h"
#include "settings.h"

enum {
    FILTER_HIDDEN = 1,
    FILTER_SYSTEM = 2,
    FILTER_EMPTY = 4,
    FILTER_READONLY = 8,
    FILTER_ARCHIVE = 16,
    FILTER_NDS = 32
};

static inline unsigned file_filters(const FileInfo *f, const Preferences *p, bool private_name)
{
    unsigned mask = 0;
    if (!p->show_hidden && (private_name || f->hidden))
        mask |= FILTER_HIDDEN;
    if (p->hide_system && f->system)
        mask |= FILTER_SYSTEM;
    if (!f->folder) {
        if (p->hide_nds) {
            const char *dot = strrchr(f->name, '.');
            if (dot && !strcasecmp(dot, ".nds"))
                mask |= FILTER_NDS;
        }
        if (p->hide_empty && f->empty)
            mask |= FILTER_EMPTY;
        if (p->hide_readonly && f->readonly)
            mask |= FILTER_READONLY;
        if (p->hide_archive && f->archive)
            mask |= FILTER_ARCHIVE;
    }
    return mask;
}

// Only shorten the row caption. Keep folders, dotfiles and paths untouched.
static inline const char *row_caption(const char *name, bool hide, char *out, size_t capacity)
{
    const char *dot = hide ? strrchr(name, '.') : NULL;
    if (!dot || dot == name || !dot[1] || (size_t)(dot - name) >= capacity)
        return name;
    memcpy(out, name, dot - name);
    out[dot - name] = 0;
    return out;
}
