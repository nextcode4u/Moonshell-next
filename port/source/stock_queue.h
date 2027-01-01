#pragma once
#include "launch.h"

typedef struct {
    FILE *stream;
    unsigned remaining, position;
    char current[MEDIA_PATH];
} StockQueue;

// The caller owns the read-only file. Returns 1 for a path, 0 at a checked
// end marker, and -1 for malformed or truncated data.
bool stock_begin(StockQueue *queue, FILE *stream);
int stock_next(StockQueue *queue, char path[MEDIA_PATH]);
