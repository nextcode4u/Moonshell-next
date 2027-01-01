#pragma once
#include <stdbool.h>
#include <string.h>
#include <strings.h>

// Require every search term. Preserve UTF-8 filenames even when the keyboard
// can only enter the ASCII part of a name.
static inline bool music_matches(const char *path, const char *query)
{
    while (*query) {
        query += strspn(query, " ");
        if (!*query)
            break;
        size_t n = strcspn(query, " ");
        const char *p = path;
        while (*p && strncasecmp(p, query, n))
            p++;
        if (!*p)
            return false;
        query += n;
    }
    return true;
}
