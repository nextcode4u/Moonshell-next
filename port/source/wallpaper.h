#pragma once
#include <stdbool.h>
#include <stdint.h>

// Stored as two screens, upper first. A null frame restores the skin.
void wallpaper_progress(void (*callback)(unsigned pixels));
bool wallpaper_set(const uint16_t *frame);
void wallpaper_load(void);
const uint16_t *wallpaper_get(void);
bool wallpaper_import(const char *path, uint16_t *screens);

uint16_t wallpaper_pastel(uint16_t pixel, bool lower);
bool wallpaper_apply(const uint16_t *frame, bool split, unsigned pastel);
bool wallpaper_span(const uint8_t *rgb, unsigned width, unsigned height, unsigned orientation,
                    bool gap, unsigned pastel);
