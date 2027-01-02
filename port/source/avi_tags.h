#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// FFmpeg's MPEG-4 Part 2 encoder normally writes FMP4, even for a
// simple I/P stream. Keep the fixed-size and packet checks for every alias.
static inline bool mpeg4_part2(const uint8_t *tag)
{
    char code[4];
    for (unsigned i = 0; i < 4; i++)
        code[i] = tag[i] >= 'a' && tag[i] <= 'z' ? tag[i] - 'a' + 'A' : tag[i];
    return !memcmp(code, "XVID", 4) || !memcmp(code, "FMP4", 4) ||
           !memcmp(code, "DIVX", 4) || !memcmp(code, "DX50", 4) || !memcmp(code, "MP4V", 4);
}

static inline bool avi_mjpeg(const uint8_t *tag)
{
    return !memcmp(tag, "MJPG", 4) || !memcmp(tag, "mjpg", 4);
}
