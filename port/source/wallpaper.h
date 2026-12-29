#pragma once
#include <stdbool.h>
#include <stdint.h>

// Stored as two screens, upper first. A null frame restores the skin.
bool wallpaper_set(const uint16_t *frame);
void wallpaper_load(void);
const uint16_t *wallpaper_get(void);
bool wallpaper_import(const char *path, uint16_t *screens);
