#pragma once
#include <stdint.h>
#include <string.h>

// Two unequal delays at 16 kHz. Keep the feedback below unity and store
// history only for the active MIDI file.
typedef struct {
    int16_t early[709], late[1103];
    unsigned a, b;
    uint8_t send[16];
} MidiRoom;

static inline int16_t midi_clip(int value)
{
    return value > 32767 ? 32767 : value < -32768 ? -32768 : value;
}

static inline unsigned midi_send(const MidiRoom *r, unsigned channel, unsigned tone, unsigned drum)
{
    if (channel >= 16)
        return 0;
    unsigned value = 16 + r->send[channel];
    return (channel == 9 ? drum : tone) * (value > 127 ? 127 : value) * 2;
}

static inline int16_t midi_mix(MidiRoom *r, int dry, int wet)
{
    int a = r->early[r->a], b = r->late[r->b];
    r->early[r->a] = midi_clip(wet + b / 3);
    r->late[r->b] = midi_clip(wet + a / 2);
    if (++r->a == 709)
        r->a = 0;
    if (++r->b == 1103)
        r->b = 0;
    return midi_clip(dry + (a + b) / 2);
}
