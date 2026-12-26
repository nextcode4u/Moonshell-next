#pragma once
#include <stdbool.h>
enum { ONCE, IN_ORDER, REPEAT_ONE, REPEAT_ALL, SHUFFLE, ORDER_COUNT };
// Search the visible list once. Only automatic playback repeats a single
// track. Shuffle skips the current item when the folder has alternatives.
static inline int next_song(int current, int count, int step, unsigned mode, bool manual,
                            unsigned random_value, bool (*song)(int))
{
    if (!manual && mode == ONCE)
        return -1;
    if (!manual && mode == REPEAT_ONE)
        return current;
    if (mode == SHUFFLE) {
        unsigned choices = 0;
        for (int i = 0; i < count; i++)
            if (i != current && song(i))
                choices++;
        if (!choices)
            return manual ? -1 : current;
        unsigned selected = random_value % choices;
        for (int i = 0; i < count; i++)
            if (i != current && song(i) && !selected--)
                return i;
        return -1;
    }
    int index = current;
    for (int i = 0; i < count; i++) {
        index += step;
        if (index < 0 || index >= count) {
            if (mode != REPEAT_ALL)
                return -1;
            index = step < 0 ? count - 1 : 0;
        }
        if (song(index))
            return index;
    }
    return -1;
}
