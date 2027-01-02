#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint64_t previous, longest, budget;
    unsigned late, count, refills, missing;
    bool primed;
    unsigned pictures, skipped, max_lag, presented;
    unsigned opus_us, packet_us, update_us;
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

// Count a read-ahead shortage only after the decoder has supplied audio.
// Maxmod may still meet its deadline by decoding the balance synchronously.
static inline void sample_reserve(StreamStats *s, unsigned wanted, unsigned supplied, bool ending)
{
    if (s->primed && supplied < wanted && !ending) {
        s->refills++;
        unsigned shortfall = wanted - supplied;
        s->missing = shortfall > UINT32_MAX - s->missing ? UINT32_MAX : s->missing + shortfall;
    }
    if (supplied)
        s->primed = true;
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
