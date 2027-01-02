#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { VIDEO_INPUT_FPS = 60, VIDEO_DRAW_FPS = 15 };

// Keep the original audio clock and select the current picture at most once
// per display slot. Slot zero is reserved for a new movie or explicit seek.
static inline bool video_due(unsigned *slot, unsigned ms)
{
    unsigned now = (uint64_t)ms * VIDEO_DRAW_FPS / 1000 + 1;
    if (*slot == now)
        return false;
    *slot = now;
    return true;
}
