#pragma once
#include <stdbool.h>
typedef struct {
    unsigned music, movie;
    bool autoplay, show_hidden, hide_system;
    bool double_rows;
    char skin[1024];
} Preferences;
extern Preferences prefs;
void settings_load(void);
bool settings_save(void);
