#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef bool (*SplashWait)(unsigned tick);
bool splash_play(const char *path, uint16_t *screen, SplashWait wait);
