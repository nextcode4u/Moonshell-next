#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int side;
    unsigned taps;
    uint64_t due;
    bool down, seeking;
} MusicKeys;

enum MusicAction { MUSIC_NONE, MUSIC_PAGE, MUSIC_TRACK, MUSIC_PAUSE, MUSIC_BLANK, MUSIC_SEEK };

// Time in milliseconds. A single tap is ambiguous until the second-tap window closes.
// Never catch up missed seeks on a slow card.
static inline enum MusicAction music_keys(MusicKeys *state, uint64_t now, int pressed, int held,
                                          bool cancel, int *step)
{
    if (cancel || (held && state->side && held != state->side && !pressed)) {
        *state = (MusicKeys){0};
        return MUSIC_NONE;
    }
    if (pressed) {
        unsigned taps = pressed == state->side && now < state->due ? state->taps : 0;
        *state = (MusicKeys){.side = pressed, .taps = taps, .down = true, .due = now + 400};
    }
    *step = state->side;
    if (state->down && held) {
        if (now < state->due)
            return MUSIC_NONE;
        state->seeking = true;
        state->due = now + 500;
        return MUSIC_SEEK;
    }
    if (state->down) {
        if (state->seeking) {
            *state = (MusicKeys){0};
            return MUSIC_NONE;
        }
        state->down = false;
        state->due = now + 250;
        if (++state->taps == 3) {
            *state = (MusicKeys){0};
            return *step < 0 ? MUSIC_PAUSE : MUSIC_BLANK;
        }
    }
    if (!state->taps || now < state->due)
        return MUSIC_NONE;
    unsigned taps = state->taps;
    *state = (MusicKeys){0};
    return taps == 1 ? MUSIC_PAGE : MUSIC_TRACK;
}

// Map physical A B X Y to unique logical actions. Shoulder chords always stay physical.
static inline const char *music_layout(unsigned profile)
{
    static const char *const choices[] = {"ABXY", "ABYX", "AXBY", "AXYB", "AYBX", "AYXB",
                                          "BAXY", "BAYX", "BXAY", "BXYA", "BYAX", "BYXA",
                                          "XABY", "XAYB", "XBAY", "XBYA", "XYAB", "XYBA",
                                          "YABX", "YAXB", "YBAX", "YBXA", "YXAB", "YXBA"};
    return choices[profile < 24 ? profile : 0];
}
static inline unsigned music_buttons(unsigned k, unsigned profile, unsigned a, unsigned b,
                                     unsigned x, unsigned y)
{
    if (!profile)
        return k;
    const unsigned bits[] = {a, b, x, y};
    const char *map = music_layout(profile);
    unsigned out = k & ~(a | b | x | y);
    for (unsigned i = 0; i < 4; i++)
        if (k & bits[i])
            out |= map[i] == 'A' ? a : map[i] == 'B' ? b : map[i] == 'X' ? x : y;
    return out;
}
