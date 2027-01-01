#include "groups.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

// One-based IDs stay stable as the card scan grows. Retain only the active field.
bool groups_init(Groups *g, unsigned limit)
{
    if (!limit || limit > 32768)
        return false;
    g->limit = limit;
    g->order = calloc(limit, sizeof *g->order);
    g->ids = calloc(limit, sizeof *g->ids);
    g->hash = calloc(limit * 2, sizeof *g->hash);
    if (g->order && g->ids && g->hash)
        return true;
    groups_free(g);
    return false;
}
void groups_free(Groups *g)
{
    for (unsigned i = 0; i < g->count; i++)
        free(g->groups[i].label);
    free(g->groups);
    free(g->ids);
    free(g->order);
    free(g->hash);
    *g = (Groups){0};
}
unsigned groups_note(Groups *g, unsigned track, const char *value)
{
    if (track >= g->limit)
        return 0;
    if (g->ids[track])
        return g->ids[track];
    if (!*value)
        value = "(Untagged)";
    unsigned slot = 0;
    for (const unsigned char *p = (const unsigned char *)value; *p; p++)
        slot = slot * 33 + tolower(*p);
    slot %= 2 * g->limit;
    while (g->hash[slot]) {
        unsigned id = g->hash[slot];
        if (!strcasecmp(g->groups[id - 1].label, value)) {
            g->groups[id - 1].tracks++;
            return g->ids[track] = id;
        }
        slot = (slot + 1) % (2 * g->limit);
    }
    size_t bytes = strlen(value) + 1;
    if (g->bytes + bytes > g->limit * 32u)
        goto full;
    if (!(g->count % 64)) {
        MusicGroup *next = realloc(g->groups, (g->count + 64) * sizeof *next);
        if (!next)
            goto full;
        g->groups = next;
    }
    char *label = malloc(bytes);
    if (!label)
        goto full;
    memcpy(label, value, bytes);
    g->bytes += bytes;
    g->groups[g->count++] = (MusicGroup){label, 1};
    return g->ids[track] = g->hash[slot] = g->count;
full:
    g->full = true;
    return 0;
}

// Only the UI thread sorts. Indexes remain valid after list reallocations.
static const Groups *active;
static const Entry *files;
static int compare(const void *left, const void *right)
{
    unsigned a = *(const uint16_t *)left, b = *(const uint16_t *)right;
    uint32_t x = active->order[a], y = active->order[b];
    if (x != y)
        return x < y ? -1 : 1;
    return file_order(files[a].name, files[b].name);
}
void groups_sort(const Groups *g, const Entry *entries, uint16_t *indexes, unsigned n)
{
    active = g;
    files = entries;
    qsort(indexes, n, sizeof *indexes, compare);
    files = NULL;
    active = NULL;
}
