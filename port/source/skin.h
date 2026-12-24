#pragma once
#include <stdbool.h>
#include <stdint.h>

bool skin_load(const char *path);
void skin_draw(uint16_t *dst, bool sub, int row);
bool skin_rows(bool large);
bool skin_item(uint16_t *dst, unsigned row, unsigned kind, bool large, bool selected);
