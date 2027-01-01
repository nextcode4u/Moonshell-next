#include "option_rows.h"
#include "order.h"
#include <stdio.h>

#define PAGE(a)                                                                                    \
    {                                                                                              \
        a, sizeof(a) / sizeof(*a)                                                                  \
    }
OptionPage option_page(bool compact, int tab)
{
    static const Label global[] = {UI_LANGUAGE, UI_CLASSIC,    UI_START_RECENT,
                                   UI_NAVIGATE, UI_BOOT_CHECK, UI_CLICK};
    static const Label list[] = {UI_EXTENSIONS, UI_NDS_FILES, UI_FILE_SIZE, UI_THUMBNAILS,
                                 UI_HIDDEN,     UI_SYSTEM,    UI_EMPTY,     UI_READONLY,
                                 UI_ARCHIVE,    UI_KEEP_ZOOM, UI_FAST_PAN,  UI_FAST_DRAG};
    static const Label clock[] = {UI_CLOCK_DELAY, UI_CLOCK_FORMAT, UI_CLOCK_STYLE, UI_CLOCK_BG};
    static const Label music[] = {UI_ORDER,       UI_ART,     UI_TIMEOUT, UI_SMOOTH,   UI_CONTINUE,
                                  UI_HEAR_CLOSED, UI_GAPLESS, UI_METERS,  UI_EQUALIZER};
    static const OptionPage full[] = {PAGE(global), PAGE(list), PAGE(clock), PAGE(music)};
    static const Label general[] = {UI_LANGUAGE, UI_ORDER,    UI_ART,     UI_HIDDEN, UI_SYSTEM,
                                    UI_EMPTY,    UI_READONLY, UI_ARCHIVE, UI_TIMEOUT};
    static const Label files[] = {UI_EXTENSIONS, UI_NDS_FILES, UI_FILE_SIZE,
                                  UI_THUMBNAILS, UI_NAVIGATE,  UI_START_RECENT,
                                  UI_KEEP_ZOOM,  UI_FAST_PAN,  UI_FAST_DRAG};
    static const Label display[] = {UI_CLOCK_DELAY, UI_CLOCK_FORMAT, UI_CLOCK_STYLE, UI_CLOCK_BG,
                                    UI_CLASSIC,     UI_BOOT_CHECK,   UI_CLICK};
    static const Label audio[] = {UI_SMOOTH,  UI_CONTINUE, UI_HEAR_CLOSED,
                                  UI_GAPLESS, UI_METERS,   UI_EQUALIZER};
    static const OptionPage small[] = {PAGE(general), PAGE(files), PAGE(display), PAGE(audio)};
    if (tab < 0 || tab >= 4)
        return (OptionPage){0};
    return compact ? small[tab] : full[tab];
}
#undef PAGE

static bool *flag(Preferences *p, Label id)
{
    switch (id) {
    case UI_SMOOTH:
        return &p->extra_buffer;
    case UI_CONTINUE:
        return &p->resume_music;
    case UI_HEAR_CLOSED:
        return &p->lid_music;
    case UI_GAPLESS:
        return &p->gapless;
    case UI_KEEP_ZOOM:
        return &p->keep_zoom;
    case UI_FAST_PAN:
        return &p->fast_pan;
    case UI_FAST_DRAG:
        return &p->fast_drag;
    case UI_BOOT_CHECK:
        return &p->boot_check;
    case UI_CLICK:
        return &p->menu_click;
    case UI_HIDDEN:
        return &p->show_hidden;
    case UI_START_RECENT:
        return &p->start_recent;
    case UI_ART:
        return &p->hide_covers;
    case UI_SYSTEM:
        return &p->hide_system;
    case UI_EMPTY:
        return &p->hide_empty;
    case UI_READONLY:
        return &p->hide_readonly;
    case UI_ARCHIVE:
        return &p->hide_archive;
    case UI_EXTENSIONS:
        return &p->hide_extensions;
    case UI_NDS_FILES:
        return &p->hide_nds;
    case UI_FILE_SIZE:
        return &p->hide_sizes;
    case UI_THUMBNAILS:
        return &p->hide_thumbnails;
    case UI_NAVIGATE:
        return &p->lock_folder;
    case UI_CLASSIC:
        return &p->compact_browser;
    default:
        return NULL;
    }
}

static unsigned cycle(unsigned current, unsigned n, bool reverse)
{
    return (current + (reverse ? n - 1 : 1)) % n;
}

void option_change(Preferences *p, Label id, bool reverse)
{
    bool *value = flag(p, id);
    if (value) {
        *value = !*value;
        return;
    }
    switch (id) {
    case UI_METERS:
        p->meters = cycle(p->meters, 3, reverse);
        break;
    case UI_EQUALIZER:
        p->eq = cycle(p->eq, 4, reverse);
        break;
    case UI_CLOCK_DELAY: {
        const unsigned delays[] = {0, 5, 10, 30, 60};
        unsigned i = 0;
        while (i < 4 && delays[i] != p->clock_delay)
            i++;
        p->clock_delay = delays[cycle(i, 5, reverse)];
        break;
    }
    case UI_CLOCK_FORMAT:
        p->clock_twelve = !p->clock_twelve;
        break;
    case UI_CLOCK_STYLE:
        p->clock_style = cycle(p->clock_style, 3, reverse);
        break;
    case UI_CLOCK_BG:
        p->clock_background = cycle(p->clock_background, 3, reverse);
        break;
    case UI_TIMEOUT:
        p->screen_timeout = 5 * cycle(p->screen_timeout / 5, 4, reverse);
        break;
    case UI_ORDER:
        p->order = cycle(p->order, ORDER_COUNT, reverse);
        break;
    case UI_LANGUAGE:
        p->language = cycle(p->language, LANGUAGES, reverse);
        break;
    default:
        break;
    }
}

const char *option_value(Preferences *p, Label id, char text[12], int *check)
{
    unsigned l = p->language;
    bool *value = flag(p, id);
    *check = -1;
    if (value) {
        *check = (id >= UI_SMOOTH && id <= UI_METERS) || id == UI_HIDDEN || id == UI_START_RECENT ||
                         id == UI_CLICK || id == UI_BOOT_CHECK || id == UI_KEEP_ZOOM ||
                         id == UI_FAST_PAN || id == UI_FAST_DRAG
                     ? *value
                     : !*value;
        return translated(l, *check ? UI_ON : UI_OFF);
    }
    switch (id) {
    case UI_METERS:
        return p->meters ? (p->meters == 1 ? "Peak" : "Wave") : translated(l, UI_OFF);
    case UI_EQUALIZER:
        return (const char *[]){"Flat", "Bass", "Treble", "Voice"}[p->eq % 4];
    case UI_CLOCK_DELAY:
    case UI_TIMEOUT: {
        unsigned seconds = id == UI_CLOCK_DELAY ? p->clock_delay : p->screen_timeout;
        snprintf(text, 12, "%u s", seconds);
        return seconds ? text : translated(l, UI_OFF);
    }
    case UI_CLOCK_FORMAT:
        return p->clock_twelve ? "12 h" : "24 h";
    case UI_CLOCK_STYLE:
        snprintf(text, 12, "%u/3", p->clock_style + 1);
        return text;
    case UI_CLOCK_BG:
        return translated(l,
                          ((Label[]){UI_FILE_SKIN, UI_TOP_WALL, UI_LOW_WALL})[p->clock_background]);
    case UI_ORDER:
        return translated(l, UI_ONCE + p->order);
    case UI_LANGUAGE:
        return translated(l, UI_NAME);
    default:
        return "";
    }
}

int option_tab_hit(int x, int y)
{
    if (x < 0 || x >= 256)
        return -1;
    if (y >= 28 && y < 55)
        return 0;
    if (y >= 55 && y < 82)
        return x < 75 ? 1 : x < 166 ? 2 : 3;
    return -1;
}

int option_row_hit(int y, int first, int count)
{
    if (y < OPTION_TOP || y >= OPTION_TOP + OPTION_PITCH * OPTION_ROWS)
        return -1;
    int item = first + (y - OPTION_TOP) / OPTION_PITCH;
    return item < count ? item : -1;
}
