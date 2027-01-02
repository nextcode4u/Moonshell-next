#pragma once
#include <stdint.h>

// Maxmod counts output frames. The decoder counts source frames, including
// both samples of each pair averaged for output above 32768 Hz.
static inline uint32_t dpg_elapsed(uint32_t samples, unsigned rate, unsigned buffer,
                                   unsigned drained, uint32_t seek_floor)
{
    unsigned pending = drained < buffer ? buffer - drained : 0;
    unsigned delay = pending * (rate > 32768 ? 2 : 1);
    uint32_t actual = samples > delay ? samples - delay : 0;
    if (actual < seek_floor)
        actual = seek_floor;
    return rate ? (uint64_t)actual * 1000 / rate : 0;
}

static inline uint32_t dpg_frame(uint32_t ms, unsigned fps256)
{
    return (uint64_t)ms * fps256 / 256000;
}

// Continue decoding predictive frames even when the screen cannot keep up.
// Preserve every on-time picture and keep a bounded display cadence while late.
static inline int dpg_show(unsigned index, unsigned lag)
{
    if (!lag)
        return 1;
    return index % (lag <= 2 ? 2 : 4) == 0;
}

// Seek from a complete Layer II frame. Constant-size frames have no padding
// ambiguity. Decode one frame of filter history before the target when possible.
static inline unsigned dpg_mp2_offset(unsigned samples, unsigned rate, unsigned bitrate,
                                      unsigned *skip)
{
    *skip = 0;
    if (!rate || !bitrate)
        return 0;
    uint64_t frame_bytes = 144ULL * bitrate;
    if (frame_bytes % rate)
        return (uint64_t)samples * bitrate / (8ULL * rate);
    unsigned index = samples / 1152;
    if (index)
        index--;
    *skip = samples - index * 1152;
    return index * (frame_bytes / rate);
}
