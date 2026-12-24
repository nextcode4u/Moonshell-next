#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include "settings.h"

Preferences prefs = {96, 96, false, false, true};
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
#define CFG ROOT "/settings.ini"
#define NEW ROOT "/settings.tmp"
#define OLD ROOT "/settings.bak"

void settings_load(void)
{
    FILE *f = fopen(CFG, "rb");
    if (!f && errno == ENOENT)
        f = fopen(OLD, "rb");
    if (!f)
        return;
    char line[80];
    while (fgets(line, sizeof(line), f)) {
        char key[32], extra;
        unsigned value;
        if (sscanf(line, "%31[a-z_]=%u %c", key, &value, &extra) != 2)
            continue;
        if (!strcmp(key, "music_volume") && value <= 127)
            prefs.music = value;
        if (!strcmp(key, "movie_volume") && value <= 127)
            prefs.movie = value;
        if (!strcmp(key, "autoplay") && value <= 1)
            prefs.autoplay = value;
        if (!strcmp(key, "show_hidden") && value <= 1)
            prefs.show_hidden = value;
        if (!strcmp(key, "hide_system") && value <= 1)
            prefs.hide_system = value;
    }
    fclose(f);
}

bool settings_save(void)
{
    if (mkdir(ROOT, 0777) && errno != EEXIST)
        return false;
    FILE *f = fopen(NEW, "wb");
    if (!f)
        return false;
    int n = fprintf(
        f, "music_volume=%u\nmovie_volume=%u\nautoplay=%d\nshow_hidden=%d\nhide_system=%d\n",
        prefs.music, prefs.movie, prefs.autoplay, prefs.show_hidden, prefs.hide_system);
    if (fclose(f) || n < 0)
        return false;
    struct stat st;
    bool exists = stat(CFG, &st) == 0;
    if (!exists && errno != ENOENT)
        return false;
    if (exists) {
        if (remove(OLD) && errno != ENOENT)
            return false;
        if (rename(CFG, OLD))
            return false;
    }
    if (rename(NEW, CFG)) {
        if (exists)
            rename(OLD, CFG);
        return false;
    }
    return true;
}
