#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/stat.h>
#include "settings.h"
#include "order.h"
#include "labels.h"

Preferences prefs = {.double_rows = true, .clock_twelve = true, .music = 96, .movie = 96, .hide_system = true, .hide_empty = true};
#ifndef ROOT
#define ROOT "/moonshell-next"
#endif
#define CFG ROOT "/settings.ini"
#define LEGACY_TMP ROOT "/settings.tmp"
#define OLD ROOT "/settings.bak"

// Current files have a completion marker. Older plain INI files remain valid.
static bool load(const char *path, bool apply)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    Preferences tmp = prefs;
    bool seen = false, marked = false, complete = false;
    char line[1100];
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            do
                c = fgetc(f);
            while (c != '\n' && c != EOF);
            continue;
        }
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "; Moonshell-next 1")) {
            marked = true;
            continue;
        }
        if (!strcmp(line, "; end")) {
            complete = true;
            continue;
        }
        char *s = strchr(line, '=');
        if (!s)
            continue;
        *s++ = 0;
        if (!strcmp(line, "skin")) {
            if (strlen(s) < sizeof(tmp.skin) && (!*s || *s == '/')) {
                strcpy(tmp.skin, s);
                seen = true;
            }
            continue;
        }
        if (!*s || strspn(s, "0123456789") != strlen(s))
            continue;
        unsigned long value = strtoul(s, NULL, 10);
        if (!strcmp(line, "extra_buffer") && value <= 1)
            tmp.extra_buffer = value;
        else if (!strcmp(line, "resume_music") && value <= 1)
            tmp.resume_music = value;
        else if (!strcmp(line, "lid_music") && value <= 1)
            tmp.lid_music = value;
        else if (!strcmp(line, "gapless") && value <= 1)
            tmp.gapless = value;
        else if (!strcmp(line, "meters") && value <= 2)
            tmp.meters = value;
        else if (!strcmp(line, "eq") && value <= 3)
            tmp.eq = value;
        else if (!strcmp(line, "music_volume") && value <= 127)
            tmp.music = value;
        else if (!strcmp(line, "boot_check") && value <= 1)
            tmp.boot_check = value;
        else if (!strcmp(line, "hide_photo_info") && value <= 1)
            tmp.hide_photo_info = value;
        else if (!strcmp(line, "hide_photo_controls") && value <= 1)
            tmp.hide_photo_controls = value;
        else if (!strcmp(line, "photo_corner") && value <= 4)
            tmp.photo_corner = value;
        else if (!strcmp(line, "slide_seconds") && (value == 0 || value == 10 || value == 30 || value == 60))
            tmp.slide_seconds = value;
        else if (!strcmp(line, "keep_zoom") && value <= 1)
            tmp.keep_zoom = value;
        else if (!strcmp(line, "fast_pan") && value <= 1)
            tmp.fast_pan = value;
        else if (!strcmp(line, "fast_drag") && value <= 1)
            tmp.fast_drag = value;
        else if (!strcmp(line, "menu_click") && value <= 1)
            tmp.menu_click = value;
        else if (!strcmp(line, "repeat_setup") && value <= 1)
            tmp.repeat_setup = value;
        else if (!strcmp(line, "compact_browser") && value <= 1)
            tmp.compact_browser = value;
        else if (!strcmp(line, "clock_style") && value < 3)
            tmp.clock_style = value;
        else if (!strcmp(line, "clock_background") && value < 3)
            tmp.clock_background = value;
        else if (!strcmp(line, "clock_twelve") && value <= 1)
            tmp.clock_twelve = value;
        else if (!strcmp(line, "clock_delay") &&
                 (value == 0 || value == 5 || value == 10 || value == 30 || value == 60))
            tmp.clock_delay = value;
        else if (!strcmp(line, "screen_timeout") && value <= 15 && value % 5 == 0)
            tmp.screen_timeout = value;
        else if (!strcmp(line, "language") && value < LANGUAGES)
            tmp.language = value;
        else if (!strcmp(line, "movie_volume") && value <= 127)
            tmp.movie = value;
        else if (!strcmp(line, "autoplay") && value <= 1)
            tmp.order = value;
        else if (!strcmp(line, "music_buttons") && value < 24)
            tmp.music_buttons = value;
        else if (!strcmp(line, "play_order") && value < ORDER_COUNT)
            tmp.order = value;
        else if (!strcmp(line, "start_recent") && value <= 1)
            tmp.start_recent = value;
        else if (!strcmp(line, "player_home") && value <= 1)
            tmp.player_home = value;
        else if (!strcmp(line, "history") && value <= 1)
            tmp.history = value;
        else if (!strcmp(line, "show_hidden") && value <= 1)
            tmp.show_hidden = value;
        else if (!strcmp(line, "hide_system") && value <= 1)
            tmp.hide_system = value;
        else if (!strcmp(line, "hide_empty") && value <= 1)
            tmp.hide_empty = value;
        else if (!strcmp(line, "hide_readonly") && value <= 1)
            tmp.hide_readonly = value;
        else if (!strcmp(line, "hide_archive") && value <= 1)
            tmp.hide_archive = value;
        else if (!strcmp(line, "hide_extensions") && value <= 1)
            tmp.hide_extensions = value;
        else if (!strcmp(line, "hide_nds") && value <= 1)
            tmp.hide_nds = value;
        else if (!strcmp(line, "hide_sizes") && value <= 1)
            tmp.hide_sizes = value;
        else if (!strcmp(line, "hide_thumbnails") && value <= 1)
            tmp.hide_thumbnails = value;
        else if (!strcmp(line, "lock_folder") && value <= 1)
            tmp.lock_folder = value;
        else if (!strcmp(line, "hide_covers") && value <= 1)
            tmp.hide_covers = value;
        else if (!strcmp(line, "double_rows") && value <= 1)
            tmp.double_rows = value;
        else
            continue;
        seen = true;
    }
    bool good = seen && (!marked || complete) && !ferror(f);
    if (fclose(f) || !good)
        return false;
    if (apply)
        prefs = tmp;
    return true;
}

bool settings_setup_needed(bool direct, bool children)
{
    if (direct || children)
        return false;
    if (prefs.repeat_setup)
        return true;
    // An existing or unreadable configuration must not be replaced by a fresh setup.
    const char *names[] = {CFG, OLD, LEGACY_TMP};
    struct stat st;
    for (unsigned i=0; i<3; i++)
        if (!stat(names[i], &st) || errno != ENOENT)
            return false;
    return true;
}

void settings_load(void)
{
    if (!load(CFG, true) && !load(OLD, true))
        load(LEGACY_TMP, true);
}

// Verify a closed file before replacing anything it protects. DLDI can
// persist file data but lose a final directory-only rename on shutdown.
static bool write_checked(const char *path, const char *text, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    size_t written = fwrite(text, 1, size, f);
    bool ok = written == size && !ferror(f);
    if (fclose(f) || !ok)
        return false;
    f = fopen(path, "rb");
    if (!f)
        return false;
    char chunk[128];
    for (size_t i = 0; i < size; i += sizeof(chunk)) {
        size_t n = size - i;
        if (n > sizeof(chunk))
            n = sizeof(chunk);
        if (fread(chunk, 1, n, f) != n || memcmp(chunk, text + i, n)) {
            ok = false;
            break;
        }
    }
    return !fclose(f) && ok;
}

bool settings_save(void)
{
    if (mkdir(ROOT, 0777) && errno != EEXIST)
        return false;
    static char text[2048];
    int n = snprintf(
        text, sizeof(text),
        "; Moonshell-next "
        "1\nmusic_volume=%u\nmovie_volume=%u\nautoplay=%d\nplay_order=%u\nhistory=%"
        "d\nshow_hidden=%d\nhide_"
        "system=%d\ndouble_rows=%d\nhide_empty=%d\nhide_readonly=%d\nhide_archive=%"
        "d\nhide_covers=%d\nlanguage=%u\nscreen_timeout=%u\n"
        "hide_extensions=%d\nhide_nds=%d\nhide_sizes=%d\nhide_thumbnails=%d\n"
        "lock_folder=%d\nstart_recent=%d\nclock_style=%u\nclock_background=%u\n"
        "clock_twelve=%d\nclock_delay=%u\ncompact_browser=%d\n"
        "hide_photo_info=%d\nhide_photo_controls=%d\nphoto_corner=%u\nslide_seconds=%u\n"
        "keep_zoom=%d\nfast_pan=%d\nfast_drag=%d\n"
        "extra_buffer=%d\nresume_music=%d\nlid_music=%d\ngapless=%d\nmeters=%u\neq=%u\n"
        "boot_check=%d\nmenu_click=%d\nrepeat_setup=%d\nmusic_buttons=%u\nplayer_home=%d\nskin=%"
        "s\n; end\n",
        prefs.music, prefs.movie, prefs.order == IN_ORDER, prefs.order, prefs.history,
        prefs.show_hidden, prefs.hide_system, prefs.double_rows, prefs.hide_empty,
        prefs.hide_readonly, prefs.hide_archive, prefs.hide_covers, prefs.language,
        prefs.screen_timeout, prefs.hide_extensions, prefs.hide_nds, prefs.hide_sizes,
        prefs.hide_thumbnails, prefs.lock_folder, prefs.start_recent, prefs.clock_style,
        prefs.clock_background, prefs.clock_twelve, prefs.clock_delay, prefs.compact_browser,
        prefs.hide_photo_info, prefs.hide_photo_controls, prefs.photo_corner, prefs.slide_seconds,
        prefs.keep_zoom, prefs.fast_pan, prefs.fast_drag, prefs.extra_buffer, prefs.resume_music,
        prefs.lid_music, prefs.gapless, prefs.meters, prefs.eq, prefs.boot_check, prefs.menu_click,
        prefs.repeat_setup, prefs.music_buttons, prefs.player_home, prefs.skin);
    if (n < 0 || (size_t)n >= sizeof(text) || strpbrk(prefs.skin, "\r\n"))
        return false;
    FILE *f = fopen(CFG, "rb");
    bool exists = f != NULL;
    if (!exists && errno != ENOENT)
        return false;
    if (exists) {
        static char previous[sizeof(text)];
        size_t bytes = fread(previous, 1, sizeof(previous), f);
        bool failed = ferror(f);
        if (fclose(f) || failed)
            return false;
        if (bytes == sizeof(previous))
            return false;
        if (bytes == (size_t)n && !memcmp(text, previous, bytes))
            return true;
        // Preserve the last good backup if the primary was interrupted.
        if (load(CFG, false) && !write_checked(OLD, previous, bytes))
            return false;
    }
    return write_checked(CFG, text, n);
}
