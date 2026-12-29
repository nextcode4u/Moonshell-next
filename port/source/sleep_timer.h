#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    unsigned choice;
    uint64_t start;
} SleepTimer;

static inline unsigned sleep_minutes(const SleepTimer *timer)
{
    const unsigned minutes[] = {0, 5, 15, 30, 60, 90};
    return minutes[timer->choice];
}

static inline void sleep_cycle(SleepTimer *timer, uint64_t now)
{
    timer->choice = (timer->choice + 1) % 6;
    timer->start = now;
}

static inline unsigned sleep_remaining(const SleepTimer *timer, uint64_t now,
                                       uint32_t ticks_per_second)
{
    unsigned seconds = sleep_minutes(timer) * 60;
    uint64_t elapsed = now - timer->start;
    if (elapsed >= (uint64_t)seconds * ticks_per_second)
        return 0;
    return seconds - elapsed / ticks_per_second;
}

// Count uninterrupted idle time in the file browser only. The caller resets
// the start time when it returns from a modal screen or a file operation.
static inline bool browser_expired(uint64_t *since, uint64_t now, uint32_t hz,
                                   unsigned seconds, bool active)
{
    if (!seconds || active) {
        *since = now;
        return false;
    }
    return now - *since >= (uint64_t)seconds * hz;
}

enum BrowserIdle { IDLE_NONE, IDLE_CLOCK, IDLE_POWER_OFF };
static inline enum BrowserIdle browser_idle(uint64_t *since, uint64_t now, uint32_t hz,
                                            unsigned shutdown, unsigned clock, bool active)
{
    if (active || (!shutdown && !clock)) {
        *since = now;
        return IDLE_NONE;
    }
    if (shutdown && browser_expired(since, now, hz, shutdown, false))
        return IDLE_POWER_OFF;
    if (clock && now - *since >= (uint64_t)clock * hz)
        return IDLE_CLOCK;
    return IDLE_NONE;
}
