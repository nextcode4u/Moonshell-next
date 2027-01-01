#pragma once
#include "launch.h"
enum { MIX_CAPACITY = 256 };
typedef struct {
    char *path[MIX_CAPACITY];
    unsigned count;
} Mix;
bool mix_add(Mix *mix, const char *folder, const char *track);
bool mix_move(Mix *mix, unsigned from, unsigned to);
bool mix_remove(Mix *mix, unsigned at);
void mix_clear(Mix *mix);
bool mix_save(const Mix *mix, const char *name, char result[48]);
