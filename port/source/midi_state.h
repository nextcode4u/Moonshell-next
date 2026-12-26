#pragma once
#include <stdint.h>
#include <string.h>

// One velocity per key. The top bit marks a released key held by the pedal.
typedef struct {
    uint8_t notes[16][128];
    uint8_t pedal[16];
} MidiState;

static inline void midi_note(MidiState *s, unsigned channel, unsigned note, unsigned velocity)
{
    if (channel >= 16 || note >= 128 || velocity >= 128)
        return;
    uint8_t *v = &s->notes[channel][note];
    if (velocity)
        *v = velocity;
    else if (s->pedal[channel] && *v)
        *v |= 128;
    else
        *v = 0;
}

static inline void midi_control(MidiState *s, unsigned channel, unsigned control, unsigned value)
{
    if (channel >= 16)
        return;
    if (control == 120)
        memset(s->notes[channel], 0, 128);
    if (control == 123)
        for (int i = 0; i < 128; i++)
            midi_note(s, channel, i, 0);
    if (control != 64 && control != 121)
        return;
    s->pedal[channel] = control == 64 && value >= 64;
    if (!s->pedal[channel])
        for (int i = 0; i < 128; i++)
            if (s->notes[channel][i] & 128)
                s->notes[channel][i] = 0;
}
