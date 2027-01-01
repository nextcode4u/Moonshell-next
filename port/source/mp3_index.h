#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint32_t samples, bytes;
    bool has_toc;
    uint8_t toc[100];
} Mp3Index;

bool mpeg_start(FILE *file, unsigned end, unsigned *start);
Mp3Index mp3_index(const uint8_t *frame, unsigned size, unsigned available);
unsigned mp3_offset(const Mp3Index *index, unsigned samples);
// Return the first verified Layer III header, or size if synchronization fails.
unsigned mp3_sync(const uint8_t *buffer, unsigned size, unsigned rate);

// Reads an aligned decoder window and leaves the file at the next unread byte.
enum { MP3_WINDOW = 16384, MP3_PROBE = 8192 };
unsigned mp3_seek_window(FILE *file, unsigned at, unsigned end, unsigned rate, uint8_t *window);

typedef struct {
    unsigned skip, length;
} Mp3Trim;
Mp3Trim mp3_trim(const uint8_t *header, unsigned bytes, const Mp3Index *index);
unsigned mp3_first_frame(const uint8_t *data, unsigned size, unsigned rate);
