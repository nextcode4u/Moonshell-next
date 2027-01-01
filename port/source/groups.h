#pragma once
#include "listing.h"
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    char *label;
    unsigned short tracks;
} MusicGroup;
typedef struct {
    MusicGroup *groups;
    uint32_t *order;
    uint16_t *ids, *hash;
    unsigned count, limit, bytes;
    bool full;
} Groups;
bool groups_init(Groups *g, unsigned limit);
void groups_free(Groups *g);
unsigned groups_note(Groups *g, unsigned track, const char *value);

void groups_sort(const Groups *g, const Entry *entries, uint16_t *indexes, unsigned n);
