#pragma once
#include "art.h"
#include "groups.h"
typedef struct {
    char *path, *album;
    uint32_t size, stamp, added, order;
    bool seen;
} Song;
typedef struct {
    Song *song;
    uint16_t *hash;
    unsigned count, cap, limit, used, serial, parsed, matched;
    bool dirty;
    Names names;
} Catalog;
bool catalog_begin(Catalog *c, unsigned limit);
bool catalog_visit(Catalog *c, const char *path, unsigned bytes);
bool catalog_finish(Catalog *c, bool persist);
void catalog_free(Catalog *c);
