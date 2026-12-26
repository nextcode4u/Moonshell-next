#pragma once
#include <stdbool.h>
typedef struct {
    unsigned music, movie, language, screen_timeout;
    unsigned order;
    bool history, show_hidden, hide_system;
    bool double_rows, hide_empty, hide_archive, hide_readonly, hide_covers;
    char skin[1024];
} Preferences;
extern Preferences prefs;
void settings_load(void);
bool settings_save(void);
