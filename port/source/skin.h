#pragma once
#include <stdbool.h>
#include <stdint.h>

void skin_cache(bool enabled);
void skin_clear_clock(uint16_t *dst);
bool skin_browser_clock(uint16_t *dst, unsigned year, unsigned month, unsigned day, unsigned hour,
                        unsigned minute);
bool skin_load(const char *path);
void skin_draw(uint16_t *dst, bool sub, int row);
bool skin_rows(bool large);
bool skin_item(uint16_t *dst, unsigned row, unsigned kind, bool large, bool selected);

enum { LIST_TOP = 32, PLAIN_ROWS = 19, SINGLE_ROWS = 9, DOUBLE_ROWS = 5 };

// Classic item backgrounds include a one-pixel border above and below the icon.
static inline int list_pitch(int rows)
{
    return (rows == SINGLE_ROWS || rows == 10) ? 18 : rows == DOUBLE_ROWS ? 34 : 8;
}
static inline int list_top(int rows)
{
    return rows == SINGLE_ROWS || rows == DOUBLE_ROWS ? 192 - rows * list_pitch(rows) : LIST_TOP;
}

bool skin_hold(uint16_t *dst, int x, int y, unsigned frame);
void skin_check(uint16_t *dst, unsigned row, bool on);
bool skin_error(uint16_t *dst, uint16_t *ink);
void skin_confirm(uint16_t *dst);
void skin_confirm_press(uint16_t *dst, int pressed);
void skin_radio(uint16_t *dst, unsigned slot, bool on);
int skin_radio_hit(unsigned x, unsigned y);
int skin_confirm_hit(unsigned x, unsigned y);
bool skin_playing(uint16_t *dst, unsigned row, bool large);
void skin_press(int y);
void skin_scroll(uint16_t *dst, int count, int rows, int cursor);
int scroll_target(int cursor, int count, int rows, int y);
typedef struct {
    unsigned seconds, total, volume;
    bool paused;
} TransportState;
void skin_transport_update(uint16_t *dst, const TransportState *old, const TransportState *now);
bool skin_transport_ready(void);
void skin_transport(uint16_t *dst, unsigned seconds, unsigned total, unsigned volume, bool paused);
enum SkinInk {
    INK_FILE, INK_FOLDER, INK_SELECTED, INK_READER, INK_BOOK_TITLE, INK_BOOK_EMPTY,
    INK_BOOK_PAGE, INK_APP, INK_APP_EMPTY, INK_ERROR, INK_HELP, INK_MENU, INK_MENU_SELECTED, INK_COUNT
};
uint16_t skin_ink(enum SkinInk id, bool light);
uint16_t skin_text(bool light, bool folder, bool selected);
void skin_options(uint16_t *dst, bool sub);
bool skin_clock_display(uint16_t *dst, unsigned hour, unsigned minute, unsigned style,
                        unsigned background, bool twelve);
bool skin_browser_time(uint16_t *dst, unsigned year, unsigned month, unsigned day,
                       unsigned hour, unsigned minute, bool twelve);
bool skin_clock(uint16_t *dst, unsigned hour, unsigned minute, unsigned style);
bool skin_music_ready(void);
bool skin_order_ready(unsigned mode);
bool skin_order(uint16_t *dst, unsigned mode);
void skin_music(uint16_t *dst, bool paused);

enum { PAGE_WALL = 5, SAVE_WALL, LOAD_WALL, APP_WALL, APP_TOP, BOOK_PREVIEW, MEMO_TOP, MEMO_BOTTOM, CUSTOM_TOP, CUSTOM_BOTTOM, IMAGE_OVERLAY, WALL_COUNT };
void skin_panel(uint16_t *dst, unsigned panel);
bool skin_slot(uint16_t *dst, unsigned slot, bool selected);
bool skin_app_row(uint16_t *dst, unsigned row, bool selected);

void skin_wallpaper(const uint16_t *screens);
bool skin_custom(void);
void skin_classic_wall(uint16_t *dst, bool lower);
bool skin_classic_row(uint16_t *dst, int y, unsigned kind, bool large, bool selected, bool playing);
bool skin_classic_clock(uint16_t *dst, bool playing, const char *date, const char *time);
bool skin_system_menu(uint16_t *dst, int selected);
void skin_scroll_at(uint16_t *dst, int count, int rows, int position, int start);
int scroll_target_at(int cursor, int count, int rows, int y, int start);

void skin_wall_progress(uint16_t *screen, unsigned pixels);
bool skin_image_overlay(uint16_t *screen);
bool skin_page(uint16_t *dst, unsigned id);
void skin_choice(uint16_t *dst, int x, int y, bool radio, bool on);
void skin_memo_info(uint16_t *dst);
