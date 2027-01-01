#pragma once
#include "option_rows.h"
#include <stdbool.h>
#include <stdint.h>

enum FilePress { PRESS_NONE, PRESS_WAIT, PRESS_OPEN, PRESS_OPTIONS, PRESS_CANCEL };
enum FilePress classic_press(unsigned *frames, bool pressed, bool held, bool cancel);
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
void classic_captions(uint16_t *dst, const char *previous, const char *current,
                      const char *next, int offset);
void classic_music(uint16_t *dst, unsigned language, const char *filename, const char *title,
                   const char *artist, unsigned seconds, unsigned total, unsigned rate,
                   unsigned volume, bool paused, bool all, bool timed, unsigned order);

int classic_quick_hit(int x, int y);
void classic_quick(uint16_t *screen, unsigned language, int selection);

void classic_memo(uint16_t *dst, unsigned language, int color, bool thick, const char *name,
                  const char *status);
void classic_options(uint16_t *top, uint16_t *bottom, Preferences *p, int tab, int first,
                     int current, bool failed);
int classic_setup_hit(int x, int y);
void classic_setup(uint16_t *top, uint16_t *bottom, const Preferences *p, int current, bool failed);
void classic_photo_icons(uint16_t *screen);
void classic_photo_info(uint16_t *screen, unsigned language, const char *name, const char *notice,
                        int width, int height, unsigned zoom, unsigned page, unsigned total,
                        bool preview, bool expanded, bool child, bool memo);
void classic_photo_options(uint16_t *screen, const Preferences *draft, int current, bool failed);

int classic_reader_hit(int x, int y);
void classic_reader_options(uint16_t *screen, unsigned language, unsigned selection);
void classic_subtitle(uint16_t *dst, const char *text);
