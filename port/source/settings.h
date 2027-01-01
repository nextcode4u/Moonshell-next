#pragma once
#include <stdbool.h>
typedef struct {
    unsigned music, movie, language, screen_timeout;
    unsigned order, music_buttons;
    unsigned clock_style, clock_background, clock_delay;
    bool clock_twelve, compact_browser;
    bool boot_check, menu_click, repeat_setup;
    bool player_home;
    bool history, start_recent, show_hidden, hide_system;
    bool double_rows, hide_empty, hide_archive, hide_readonly, hide_covers;
    bool hide_extensions, hide_nds, hide_sizes, hide_thumbnails, lock_folder;
    bool keep_zoom, fast_pan, fast_drag;
    bool hide_photo_info, hide_photo_controls;
    unsigned photo_corner, slide_seconds;
    bool extra_buffer, resume_music, lid_music, gapless;
    unsigned meters;
    unsigned eq;
    char skin[1024];
} Preferences;
extern Preferences prefs;
static inline bool open_recent_on_start(const Preferences *p, bool child, bool direct)
{
    return p->start_recent && p->history && !child && !direct;
}
bool settings_setup_needed(bool direct, bool children);
void settings_load(void);
bool settings_save(void);
