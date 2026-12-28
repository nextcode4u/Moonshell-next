#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t since;
    bool waiting, connected, unplugged, resume;
} CarSupply;

typedef enum { CAR_RUN, CAR_PAUSE, CAR_WAIT, CAR_RESTORE, CAR_OFF } CarAction;

// Start on battery normally. Only an actual connected-to-disconnected edge
// begins a power-loss pause. A closed lid always takes precedence.
static inline CarAction car_update(CarSupply *s, uint64_t now, unsigned hz, bool connected,
                                   bool closed, bool key, bool playing)
{
    if (s->connected && !connected)
        s->unplugged = true;
    s->connected = connected;
    if (connected || (key && !closed))
        s->unplugged = false;
    if (!closed && !s->unplugged) {
        if (!s->waiting)
            return CAR_RUN;
        s->waiting = false;
        return CAR_RESTORE;
    }
    if (!s->waiting) {
        s->since = now;
        s->waiting = true;
        s->resume = playing;
        return CAR_PAUSE;
    }
    return now - s->since >= (uint64_t)600 * hz ? CAR_OFF : CAR_WAIT;
}

static inline void car_channels(int16_t *buffer, unsigned frames, unsigned side)
{
    if (side == 1 || side == 2)
        for (unsigned i = 0; i < frames; i++)
            buffer[2 * i + (side == 1)] = 0;
}
