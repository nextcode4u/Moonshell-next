#pragma once
#include "performance.h"

typedef struct {
    bool dsi;
    unsigned heap_bytes, stack_bytes, folder_ms, files, chunks, budget_ms, gap_ms;
    StreamStats playback;
} Report;

bool report_save(const Report *r, char name[16]);
