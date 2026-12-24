#pragma once
#include <stdbool.h>
typedef struct {
    unsigned music, movie;
    bool autoplay, show_hidden, hide_system;
} Preferences;
extern Preferences prefs;
void settings_load(void);
bool settings_save(void);
