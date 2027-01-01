#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint64_t previous, longest, budget;
    unsigned late, count, refills;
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

static inline bool light_refresh(const StreamStats *s, bool slow_disk, bool force_full)
{
    return !force_full && (slow_disk || (s->budget && s->longest >= s->budget - s->budget / 4));
}

extern StreamStats timing;
bool performance_save(char name[16]);
void heap_sample(void);
struct PrintConsole;
void performance_view(struct PrintConsole *screen);
void folder_profile(uint64_t start, unsigned entries, unsigned blocks);
void stack_sample(void);
