#pragma once
#include <stdbool.h>
#include <stdint.h>

int classic_follow(int scroll, int selection, int length, int pitch);
int classic_hit(int scroll, int y, int length, int pitch);
int classic_menu_hit(int x, int y);
void classic_row(uint16_t *screen, int y, unsigned kind, bool large, bool selected, bool playing,
                 const char *name, unsigned bytes, bool sizes);
void classic_dim(uint16_t *screen);
void classic_menu(uint16_t *screen, int selected, unsigned language, bool large);
void classic_help(uint16_t *screen, unsigned language, bool child, const char *path,
                  const char *name, const char *notice);
void classic_time(uint16_t *screen, int year, int month, int day, int hour, int minute, int second,
                  bool twelve, bool music);
void classic_music(uint16_t *dst, unsigned language, const char *filename, const char *title,
                   const char *artist, unsigned seconds, unsigned total, unsigned rate,
                   unsigned volume, bool paused, bool all);

int classic_quick_hit(int x, int y);
void classic_quick(uint16_t *screen, unsigned language, int selection);

void classic_memo(uint16_t *dst, unsigned language, int color, bool thick,
                  const char *name, const char *status);
