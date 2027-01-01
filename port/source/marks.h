#pragma once
#include "launch.h"
typedef struct {
    uint32_t time[4]; // seconds plus one, zero denotes an empty slot
    int32_t video, captions;
    char label[4][17];
    uint16_t voice[4];
} Marks;
bool marks_read(const char *path, Marks *out);
bool marks_save(const char *path, const Marks *marks);
