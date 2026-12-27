#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint64_t previous, longest, budget;
    unsigned late, count;
    unsigned pictures, skipped, max_lag;
    bool armed;
} StreamStats;

static inline void sample_stream(StreamStats *stats, uint64_t tick, bool paused)
{
    if (paused) {
        stats->armed = false;
        return;
    }
    if (stats->armed) {
        uint64_t gap = tick - stats->previous;
        if (gap > stats->longest)
            stats->longest = gap;
        if (gap >= stats->budget)
            stats->late++;
        stats->count++;
    }
    stats->previous = tick;
    stats->armed = true;
}

extern StreamStats timing;
void heap_sample(void);
struct PrintConsole;
void performance_view(struct PrintConsole *screen);
void folder_profile(uint64_t start, unsigned entries, unsigned blocks);
void stack_sample(void);
