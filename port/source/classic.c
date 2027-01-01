#include "classic.h"
#include "calendar.h"
#include "labels.h"
#include "reader.h"
#include "skin.h"
#include "browser_font.inc"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum FilePress classic_press(unsigned *frames, bool pressed, bool held, bool cancel)
{
    if (!*frames && !pressed)
        return PRESS_NONE;
    if (cancel) {
        *frames = 0;
        return PRESS_CANCEL;
    }
    if (held) {
        if (*frames < 40)
            ++*frames;
        return PRESS_WAIT;
    }
    enum FilePress action = *frames == 40 ? PRESS_OPTIONS : PRESS_OPEN;
    *frames = 0;
    return action;
}

int classic_follow(int scroll, int selection, int length, int pitch)
{
    if (selection < 0 || selection >= length || pitch <= 0)
        return 0;
    int top = selection * pitch;
    if (scroll > top)
        scroll = top;
    if (scroll < top + pitch - 192)
        scroll = top + pitch - 192;
    if (scroll > length * pitch - 192)
        scroll = length * pitch - 192;
    return scroll > 0 ? scroll : 0;
}

int classic_hit(int scroll, int y, int length, int pitch)
{
    if (y < 0 || y >= 192 || pitch <= 0 || scroll < 0)
        return -1;
    int index = (scroll + y) / pitch;
    return index < length ? index : -1;
}

int classic_menu_hit(int x, int y)
{
    if (x < 48 || x >= 208 || y < 36 || y >= 156)
        return -1;
    return (y - 36) / 24;
}

// UI labels use paired tile IDs. Filenames use UTF-8 and the active reader font.
static int line(uint16_t *dst, int x, int y, int limit, unsigned color, const char **ptr, bool ui)
{
    int start = x;
    const char *s = *ptr;
    while (*s) {
        const char *next = s;
        const uint16_t *bitmap = NULL;
        const unsigned char *tile = NULL;
        unsigned w = 8;
        if (ui && (unsigned char)*s >= 128 && s[1]) {
            unsigned id = ((unsigned char)s[0] - 128) * 128 + (unsigned char)s[1] - 128;
            tile = label_rows(id);
            next += 2;
        } else {
            unsigned c = label_char(&next);
            bitmap = reader_browser_glyph(c, &w);
            if (!bitmap) {
                if (c < 32 || c > 126)
                    c = '?';
                w = alphabet[c - 32][0];
                bitmap = alphabet[c - 32] + 1;
            }
        }
        if (x + (int)w > limit)
            break;
        if (dst) {
            for (int j = 0; j < 12; j++) {
                if ((unsigned)(y + j) >= 192)
                    continue;
                for (unsigned k = 0; k < w && k < 16; k++) {
                    bool set = tile ? j >= 2 && j < 10 && (tile[j - 2] & (128 >> k))
                                    : bitmap && (bitmap[j] & (1u << k));
                    if (set && (unsigned)(x + (int)k) < 256)
                        dst[(y + j) * 256 + x + k] = color;
                }
            }
        }
        x += w;
        s = next;
    }
    *ptr = s;
    return x - start;
}

static void center(uint16_t *dst, int x, int y, int w, unsigned ink, const char *s)
{
    const char *p = s;
    int len = line(NULL, 0, 0, w, 0, &p, true);
    line(dst, x + (w - len) / 2, y, x + w, ink, &s, true);
}

static bool light(const uint16_t *dst, int x, int y)
{
    unsigned sum = 0;
    for (int i = 0; i < 8; i++) {
        unsigned c = dst[y * 256 + x + i * 12];
        sum += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    }
    return sum > 8 * 62;
}

void classic_row(uint16_t *dst, int y, unsigned kind, bool large, bool selected, bool playing,
                 const char *name, unsigned bytes, bool sizes)
{
    bool pale = skin_classic_row(dst, y, kind, large, selected, playing);
    unsigned ink = skin_text(pale, kind == 0, selected);
    int x = large ? 36 : 20, mid = y + (large ? 11 : 3);
    int right = 240;
    if (sizes && kind) {
        char size[24];
        if (bytes < 1024)
            snprintf(size, sizeof size, "%uByte", bytes);
        else if (bytes < 1048576)
            snprintf(size, sizeof size, "%uKB", bytes >> 10);
        else
            snprintf(size, sizeof size, "%uMB", bytes >> 20);
        const char *s = size;
        int width = line(NULL, 0, 0, 68, ink, &s, false);
        s = size;
        if (!playing || width <= 29)
            line(dst, right - width, mid, right, ink, &s, false);
        right -= width + 5;
    }
    if (playing)
        right = 185;
    const char *end = name;
    if (large)
        line(NULL, x, 0, right, ink, &end, false);
    if (large && *end) {
        line(dst, x, y + 4, right, ink, &name, false);
        line(dst, x, y + 18, right, ink, &name, false);
    } else {
        line(dst, x, mid, right, ink, &name, false);
    }
}

// Separable 1:2:1 blur and half brightness. Keep only two source scanlines.
void classic_dim(uint16_t *dst)
{
    static uint16_t ring[2][256];
    for (int y = 0; y < 192; y++) {
        uint16_t *cur = ring[y & 1];
        memcpy(cur, dst + y * 256, sizeof ring[0]);
        const uint16_t *lines[] = {y ? ring[1 - (y & 1)] : cur, cur,
                                   y == 191 ? cur : dst + (y + 1) * 256};
        // The classic blur writes only the interior of a black target.
        if (!y || y == 191) {
            for (int x = 0; x < 256; x++)
                dst[y * 256 + x] = 0x8000;
            continue;
        }
        dst[y * 256] = dst[y * 256 + 255] = 0x8000;
        for (int x = 1; x < 255; x++) {
            int left = x - 1, right = x + 1;
            unsigned color = 0x8000;
            for (unsigned b = 0; b <= 10; b += 5) {
                unsigned sum = 0;
                for (int j = 0; j < 3; j++) {
                    const uint16_t *r = lines[j];
                    sum += (j == 1 ? 2 : 1) * (((r[left] >> b) & 31) + 2 * ((r[x] >> b) & 31) +
                                               ((r[right] >> b) & 31));
                }
                color |= (sum >> 5) << b;
            }
            dst[y * 256 + x] = color;
        }
    }
}

void classic_menu(uint16_t *dst, int selected, unsigned language, bool large)
{
    const Label items[] = {UI_MEMO, large ? UI_SINGLE : UI_DOUBLE, UI_OPTIONS,
                           skin_custom() ? UI_RESET_WALL : UI_CLOCK, UI_EXIT};
    classic_dim(dst);
    bool native = skin_system_menu(dst, selected);
    const char *title = "MoonShell-next";
    line(dst, 8, 6, 242, 0xffff, &title, false);
    for (int i = 0; i < 5; i++) {
        int y = 42 + i * 24;
        unsigned ink =
            skin_ink(i == selected ? INK_MENU_SELECTED : INK_MENU, light(dst, 76, y + 5));
        center(dst, 50, y, 156, ink, translated(language, items[i]));
    }
    if (skin_custom()) {
        const char *shortcut = "Y: ";
        int width = line(dst, 8, 171, 150, 0xffff, &shortcut, false);
        const char *clock = translated(language, UI_CLOCK);
        line(dst, 8 + width, 171, 150, 0xffff, &clock, true);
    }
    if (!native) {
        for (unsigned y = 163; y < 184; y++)
            for (unsigned x = 170; x < 246; x++)
                dst[y * 256 + x] = x == 170 || x == 245 || y == 163 || y == 183 ? 0xb18c : 0xfbdc;
        center(dst, 171, 168, 74, 0x8000, translated(language, UI_BACK_OUT));
    }
}

static void hint(uint16_t *dst, int y, const char *prefix, const char *label)
{
    unsigned ink = skin_ink(INK_HELP, light(dst, 8, y + 5));
    int width = line(dst, 8, y, 248, ink, &prefix, false);
    line(dst, 8 + width, y, 248, ink, &label, true);
}

void classic_help(uint16_t *dst, unsigned language, bool child, const char *path, const char *name,
                  const char *notice)
{
    skin_classic_wall(dst, false);
    unsigned ink = skin_ink(INK_HELP, light(dst, 8, 15));
    line(dst, 8, 9, 165, ink, &path, false);
    hint(dst, 38, "", translated(language, UI_OPEN));
    hint(dst, 53, "START: ", translated(language, child ? UI_EXIT : UI_SYSTEM_MENU));
    if (!child) {
        hint(dst, 68, "SELECT: ", translated(language, UI_QUICK));
        hint(dst, 82, "L + SELECT: ", translated(language, UI_RECENT));
        hint(dst, 96, "R + SELECT: ", translated(language, UI_APPS));
        hint(dst, 110, "SELECT + X: ", "2.10 resume.pls");
        hint(dst, 124, "SELECT + Y: ", translated(language, UI_SEARCH));
        hint(dst, 139, "X: ", translated(language, UI_HIDDEN));
        hint(dst, 152, "Y: ", translated(language, UI_SYSTEM));
    }
    if (notice)
        hint(dst, 174, "", notice);
    else
        line(dst, 8, 174, 248, skin_ink(INK_HELP, light(dst, 8, 179)), &name, false);
}

void classic_time(uint16_t *dst, int year, int month, int day, int hour, int minute, int second,
                  bool twelve, bool music)
{
    char date[32], time[32];
    snprintf(date, sizeof date, "%04d/%d/%d", year, month, day);
    snprintf(time, sizeof time, "%s%02u:%02d:%02d", twelve ? (hour < 12 ? "AM" : "PM") : "",
             clock_hour(hour, twelve), minute, second);
    if (!skin_classic_clock(dst, music, date, time)) {
        unsigned top = music ? 78 : 8;
        for (unsigned y = 0; y < 32; y++)
            for (unsigned x = 0; x < 80; x++) {
                unsigned u = x < 40 ? x : 79 - x, v = y < 16 ? y : 31 - y;
                if (u + v >= 3)
                    dst[(top + y) * 256 + 172 + x] = !u || !v || u + v == 3 ? 0xbd49 : 0xf79b;
            }
        center(dst, 172, music ? 80 : 10, 80, 0x8000, date);
        center(dst, 172, music ? 94 : 24, 80, 0x8000, time);
    }
}

void classic_captions(uint16_t *dst, const char *previous, const char *current,
                      const char *next, int offset)
{
    for (int i = 256 * 69; i < 256 * 192; i++)
        dst[i] = 0x8000 | ((dst[i] & 0x739c) >> 2);
    if (previous)
        line(dst, 8, 74, 248, 0xce73, &previous, false);
    if (current) {
        for (int row = 0; row < 3 && *current; row++)
            line(dst, 8, 95 + row * 14, 248, 0xffff, &current, false);
    }
    if (next)
        line(dst, 8, 146, 248, 0xce73, &next, false);
    char text[48];
    snprintf(text, sizeof text, "R + X/Y    %+d ms", offset);
    const char *p = text;
    line(dst, 8, 172, 248, 0xffc0, &p, false);
}

void classic_music(uint16_t *dst, unsigned language, const char *filename, const char *title,
                   const char *artist, unsigned seconds, unsigned total, unsigned rate,
                   unsigned volume, bool paused, bool all, bool timed, unsigned order)
{
    skin_classic_wall(dst, false);
    for (int i = 0; i < 256 * 68; i++)
        dst[i] = 0x8000 | ((dst[i] & 0x739c) >> 2);
    const char *name = *title ? title : filename;
    line(dst, 8, 3, 248, 0xffff, &name, false);
    line(dst, 8, 17, 248, 0xffff, &artist, false);
    char text[64];
    const char *s = text;
    snprintf(text, sizeof text, "%uHz", rate);
    line(dst, 8, 31, 124, 0xffff, &s, false);
    s = translated(language, UI_ONCE + order);
    line(dst, 131, 31, 248, 0xffff, &s, true);
    s = translated(language, paused ? UI_PAUSED : UI_ONE);
    line(dst, 8, 45, 120, 0xffff, &s, true);
    snprintf(text, sizeof text, "%u%%  %02u:%02u / %02u:%02u", volume * 100 / 127, seconds / 60,
             seconds % 60, total / 60, total % 60);
    s = text;
    int width = line(NULL, 0, 0, 126, 0, &s, false);
    s = text;
    line(dst, 248 - width, 45, 248, 0xffff, &s, false);
    unsigned fill = total && seconds < total ? (uint64_t)seconds * 240 / total : total ? 240 : 0;
    for (unsigned x = 0; x < 240; x++)
        for (int y = 61; y < 64; y++)
            dst[y * 256 + x + 8] = x < fill ? 0xffff : 0xa108;
    if (timed)
        return;
    hint(dst, 82, "A: ", translated(language, paused ? UI_PLAY : UI_PAUSE));
    hint(dst, 97, "B: ", translated(language, UI_STOP));
    hint(dst, 127, "X: ", translated(language, all ? UI_SONGS : UI_FILE_FOLDER));
    hint(dst, 142, "Y: ", translated(language, UI_CONTROLS));
    hint(dst, 157, "L + B: ", translated(language, UI_PREV));
    hint(dst, 172, "L + A: ", translated(language, UI_NEXT));
}

enum { QUICK_X = 54, QUICK_Y = 22, QUICK_W = 100, QUICK_ROW = 24 };

int classic_quick_hit(int x, int y)
{
    if (x < QUICK_X || x >= QUICK_X + QUICK_W || y < QUICK_Y + QUICK_ROW ||
        y >= QUICK_Y + 5 * QUICK_ROW)
        return -1;
    return (y - QUICK_Y) / QUICK_ROW - 1;
}

void classic_quick(uint16_t *screen, unsigned language, int selection)
{
    const Label commands[] = {UI_QUICK, UI_QUICK_APP, UI_QUICK_AUDIO, UI_SYSTEM_MENU, UI_OPTIONS};
    for (int row = 0; row < 5; row++) {
        int y = QUICK_Y + row * QUICK_ROW;
        bool selected = row && row - 1 == selection;
        for (int j = 0; j < QUICK_ROW; j++)
            for (int x = 0; x < QUICK_W; x++) {
                bool edge = !x || x == QUICK_W - 1 || (row == 4 && j == QUICK_ROW - 1);
                screen[(y + j) * 256 + QUICK_X + x] = edge || !row ? 0xffff
                                                      : selected   ? 0xf738
                                                                   : 0x8000;
            }
        center(screen, QUICK_X + 1, y + 6, QUICK_W - 2,
               !row       ? 0xbdef
               : selected ? 0x8000
                          : 0xffff,
               translated(language, commands[row]));
    }
}

void classic_memo(uint16_t *dst, unsigned language, int color, bool thick, const char *name,
                  const char *status)
{
    hint(dst, 6, "", translated(language, UI_MEMO));
    const char *keys[] = {"D", "L", "U", "R"};
    unsigned colors[] = {0x8000, 0x801f, 0x83e0, 0xfc00};
    for (int i = 0; i < 4; i++) {
        int x = 8 + i * 38;
        unsigned ink = skin_ink(INK_HELP, light(dst, x, 33));
        line(dst, x, 27, 240, ink, &keys[i], false);
        for (int j = 0; j < 12; j++)
            for (int k = 0; k < 18; k++)
                dst[(27 + j) * 256 + x + 10 + k] =
                    !j || !k || j == 11 || k == 17 ? (i == color ? 0xfc00 : 0xbdef) : colors[i];
    }
    const char *pen = thick ? "X [=]   Y  -" : "X  =    Y [-]";
    line(dst, 8, 45, 240, skin_ink(INK_HELP, light(dst, 8, 50)), &pen, false);
    hint(dst, 63, "A / B: ", translated(language, UI_SAVE_NOTE));
    hint(dst, 81, "SELECT: ", translated(language, UI_UNDO));
    hint(dst, 99, "L / R: ", translated(language, UI_ERASE));
    hint(dst, 130, "START x2: ", translated(language, UI_DISCARD));
    skin_memo_info(dst);
    line(dst, 8, 163, 250, 0xffff, &status, true);
    line(dst, 8, 177, 250, 0xffff, &name, false);
}

static void option_box(uint16_t *dst, int x, int y, int width, int height, unsigned color)
{
    for (int j = 0; j < height; j++)
        for (int i = 0; i < width; i++)
            dst[(y + j) * 256 + x + i] = color;
}

void classic_options(uint16_t *top, uint16_t *bottom, Preferences *p, int tab, int first,
                     int current, bool failed)
{
    unsigned lang = p->language;
    OptionPage group = option_page(false, tab);
    unsigned dark = 0x8000, white = 0xffff;
    const Label categories[] = {UI_GLOBAL, UI_LIST, UI_SAVER, UI_MUSIC_TAB};
    const int xs[] = {65, 14, 78, 169}, ys[] = {38, 60, 60, 60};
    const char *title = translated(lang, UI_OPTIONS);
    line(top, 7, 6, 244, light(top, 8, 11) ? dark : white, &title, true);
    hint(top, 38, "L / R: ", translated(lang, UI_CATEGORY));
    hint(top, 55, "", translated(lang, UI_CHANGE));
    hint(top, 72, "SELECT: ", translated(lang, UI_SAVE));
    hint(top, 89, "START: ", translated(lang, UI_CHECKS));
    const char *active = translated(lang, group.items[current]);
    line(top, 7, 128, 244, light(top, 8, 133) ? dark : white, &active, true);
    char text[12];
    int check;
    const char *value = option_value(p, group.items[current], text, &check);
    line(top, 7, 144, 244, light(top, 8, 149) ? dark : white, &value, true);
    if (failed)
        hint(top, 169, "", translated(lang, UI_SAVE_ERR));
    title = translated(lang, UI_OPTIONS);
    line(bottom, 32, 6, 242, light(bottom, 32, 11) ? dark : white, &title, true);
    const char *cat = translated(lang, UI_CATEGORY);
    line(bottom, 7, 38, 64, light(bottom, 7, 43) ? dark : white, &cat, true);
    for (int i = 0; i < 4; i++) {
        skin_choice(bottom, xs[i], ys[i], true, i == tab);
        const char *s = translated(lang, categories[i]);
        line(bottom, xs[i] + 17, ys[i],
             i == 1   ? 77
             : i == 2 ? 168
                      : 247,
             light(bottom, xs[i] > 160 ? 160 : xs[i], ys[i] + 5) ? dark : white, &s, true);
    }
    for (int i = first; i < group.count && i < first + OPTION_ROWS; i++) {
        int y = OPTION_TOP + (i - first) * OPTION_PITCH;
        if (current == i)
            option_box(bottom, 4, y, 237, 19, 0xf736);
        Label key = group.items[i];
        const char *name = translated(lang, key);
        const char *v = option_value(p, key, text, &check);
        if (check >= 0)
            skin_choice(bottom, lang == 8 ? 219 : 13, y + 3, false, check);
        int left = check >= 0 ? 32 : 12;
        int end = check >= 0 ? 239 : 155;
        if (lang == 8) {
            const char *measure = name;
            int w = line(NULL, 0, 0, end - left, dark, &measure, true);
            left = check >= 0 ? 214 - w : 234 - w;
            end = 236;
        }
        unsigned ink = light(bottom, 30, y + 9) ? dark : white;
        line(bottom, left, y + 4, end, ink, &name, true);
        if (check < 0)
            center(bottom, lang == 8 ? 7 : 156, y + 4, 82, ink, v);
    }
    if (group.count > OPTION_ROWS) {
        int size = 80 * OPTION_ROWS / group.count;
        option_box(bottom, 245, 88, 7, 80, 0xd6b5);
        option_box(bottom, 245, 88 + (80 - size) * first / (group.count - OPTION_ROWS), 7, size,
                   0xaca6);
    }
    for (int i = 0; i < 2; i++) {
        int x = 5 + 126 * i;
        option_box(bottom, x, 170, 120, 20, 0xad28);
        option_box(bottom, x + 1, 171, 118, 18, 0xf7bd);
        center(bottom, x + 1, 174, 118, dark, translated(lang, i ? UI_APPLY : UI_BACK_OUT));
    }
}

static const int setup_y[] = {18, 44, 86, 108, 148, 174};
int classic_setup_hit(int x, int y)
{
    if ((unsigned)x >= 256 || (unsigned)y >= 192)
        return -1;
    for (int i = 0; i < 6; i++)
        if (abs(y - setup_y[i]) <= 10 && (i != 5 || x >= 168))
            return i;
    return -1;
}

void classic_setup(uint16_t *top, uint16_t *bottom, const Preferences *p, int current, bool failed)
{
    const Label fields[] = {UI_BOOT_CHECK, UI_CLICK, UI_SINGLE, UI_DOUBLE, UI_SKIP_SETUP};
    const bool checked[] = {p->boot_check, p->menu_click, !p->double_rows, p->double_rows,
                            !p->repeat_setup};
    const char *name = "MoonShell-next";
    unsigned lang = p->language;
    line(top, 8, 6, 248, skin_ink(INK_HELP, light(top, 8, 12)), &name, false);
    hint(top, 38, "L/R: ", translated(lang, UI_LANGUAGE));
    hint(top, 54, "", translated(lang, UI_NAME));
    hint(top, 84, "", translated(lang, UI_CHANGE));
    hint(top, 100, "B: ", translated(lang, UI_BACK_OUT));
    hint(top, 132, "START / SELECT: ", translated(lang, UI_APPLY));
    if (failed)
        hint(top, 160, "", translated(lang, UI_SAVE_ERR));
    for (int i = 0; i < 5; i++) {
        bool radio = i == 2 || i == 3;
        int x = radio ? 17 : 8, y = setup_y[i] - 6;
        skin_choice(bottom, x, y, radio, checked[i]);
        unsigned color = skin_ink(INK_HELP, light(bottom, 30, y + 5));
        const char *label = translated(lang, fields[i]);
        line(bottom, x + 18, y, 250, color, &label, true);
    }
    hint(bottom, 60, "", translated(lang, UI_LIST));
    option_box(bottom, 174, 164, 72, 20, 0xb18c);
    option_box(bottom, 175, 165, 70, 18, 0xf79c);
    center(bottom, 175, 168, 70, 0x8000, "OK");
    option_box(bottom, current == 5 ? 169 : 2, setup_y[current] - 6, 3, 12, 0x83ff);
}

// Fallback corner controls for the built-in skin or missing overlay assets.
void classic_photo_icons(uint16_t *dst)
{
    memset(dst, 0, 256 * 192 * sizeof *dst);
    for (int i = 0; i < 4; i++) {
        int x = i & 1 ? 228 : 4, y = i < 2 ? 4 : 164;
        option_box(dst, x, y, 24, 24, 0x94a5);
        center(dst, x, y + 6, 24, 0xffff, ((const char *[]){"<", ">", "+", "..."})[i]);
    }
}

static void outline(uint16_t *dst, int x, int y, int limit, const char *text, bool ui)
{
    const char *s = text;
    line(dst, x + 1, y + 1, limit + 1, 0x8000, &s, ui);
    line(dst, x, y, limit, 0xffff, &text, ui);
}

void classic_photo_info(uint16_t *screen, unsigned language, const char *name, const char *status,
                        int width, int height, unsigned zoom, unsigned page, unsigned total,
                        bool preview, bool expanded, bool child, bool memo)
{
    char label[160];
    if (!child) {
        snprintf(label, sizeof label, "START: %s", translated(language, UI_SET_WALL));
        outline(screen, 6, 4, 130, label, true);
        snprintf(label, sizeof label, "SELECT: %s",
                 translated(language, memo ? UI_EDIT_NOTE : UI_OPTIONS));
        outline(screen, 132, 4, 252, label, true);
    }
    snprintf(label, sizeof label, "Y: 50%%   X: 200%%   A: 100%%   B: %s",
             translated(language, UI_BACK));
    outline(screen, 6, child ? 4 : 17, 250, label, true);
    if (status || preview)
        outline(screen, 6, 148, 250, status ? status : translated(language, UI_PREVIEW), true);
    snprintf(label, sizeof label, "%d x %d   %u%%%s", width, height, zoom,
             expanded ? "  Slot-2" : "");
    outline(screen, 6, 162, 250, label, false);
    snprintf(label, sizeof label, "%u/%u  %s", page, total, name);
    outline(screen, 6, 176, 250, label, false);
}

void classic_photo_options(uint16_t *screen, const Preferences *p, int current, bool failed)
{
    static const Label labels[] = {UI_IMAGE_INFO, UI_CONTROLS,  UI_KEEP_ZOOM, UI_FAST_PAN,
                                   UI_FAST_DRAG,  UI_START_POS, UI_AUTO_NEXT};
    const bool checks[] = {!p->hide_photo_info, !p->hide_photo_controls, p->keep_zoom, p->fast_pan,
                           p->fast_drag};
    const unsigned l = p->language;
    option_box(screen, 0, 0, 256, 192, 0xf79c);
    option_box(screen, 0, 0, 256, 20, 0xa928);
    center(screen, 0, 4, 256, 0xffff, translated(l, failed ? UI_SAVE_ERR : UI_FILE_IMAGE));
    for (int i = 0; i < 7; i++) {
        int y = 22 + i * 20;
        if (current == i)
            option_box(screen, 3, y, 250, 19, 0xeeb0);
        const char *s = translated(l, labels[i]);
        line(screen, 9, y + 3, 161, 0x8000, &s, true);
        if (i < 5)
            skin_choice(screen, 211, y + 2, false, checks[i]);
        else if (i == 5 && p->photo_corner) {
            unsigned corner = p->photo_corner - 1;
            for (unsigned j = 0; j < 4; j++) {
                int x = 206 + (j % 2) * 11, vy = y + 2 + (j / 2) * 8;
                option_box(screen, x, vy, 10, 7, 0xa108);
                option_box(screen, x + 1, vy + 1, 8, 5, j == corner ? 0x83ff : 0xffff);
            }
        } else {
            char seconds[16];
            snprintf(seconds, sizeof seconds, "%u s", p->slide_seconds);
            center(screen, 161, y + 3, 88, 0x8000,
                   i == 5             ? translated(l, UI_CENTER)
                   : p->slide_seconds ? seconds
                                      : translated(l, UI_OFF));
        }
    }
    for (int i = 0; i < 2; i++) {
        int x = 4 + 126 * i;
        option_box(screen, x, 166, 122, 24, 0xad28);
        option_box(screen, x + 1, 167, 120, 22, 0xffff);
        center(screen, x, 172, 122, 0x8000, translated(l, i ? UI_APPLY : UI_BACK_OUT));
    }
}

int classic_reader_hit(int x, int y)
{
    if (x < 8 || x >= 248 || y < 40 || y >= 160 || (y - 40) % 40 >= 34)
        return -1;
    return (y - 40) / 40;
}

void classic_reader_options(uint16_t *screen, unsigned language, unsigned selection)
{
    static const Label choices[] = {UI_ENCODING, UI_EDIT, UI_BACK};
    option_box(screen, 0, 0, 256, 192, 0xf79c);
    option_box(screen, 0, 0, 256, 24, 0xa928);
    center(screen, 0, 6, 256, 0xffff, translated(language, UI_READER));
    for (unsigned i = 0; i < 3; i++) {
        int y = 40 + i * 40;
        option_box(screen, 8, y, 240, 34, 0xa928);
        option_box(screen, 9, y + 1, 238, 32, selection == i ? 0xeeb0 : 0xffff);
        center(screen, 10, y + 11, 236, 0x8000, translated(language, choices[i]));
    }
}

void classic_subtitle(uint16_t *dst, const char *text)
{
    option_box(dst, 0, 161, 256, 31, 0x8842);
    for (int row = 0; row < 2 && *text; row++) {
        char buf[256];
        unsigned len = 0;
        while (*text == ' ')
            text++;
        while (text[len] && text[len] != '\n' && len < sizeof(buf) - 1)
            len++;
        memcpy(buf, text, len);
        buf[len] = 0;
        const char *end = buf;
        int width = line(NULL, 0, 0, 242, 0, &end, false);
        if (*end && row == 0) {
            const char *word = end;
            while (word > buf && *word != ' ')
                word--;
            if (word > buf) {
                buf[word - buf] = 0;
                end = buf;
                width = line(NULL, 0, 0, 242, 0, &end, false);
            }
        }
        const char *s = buf;
        line(dst, (256 - width) / 2, 164 + row * 13, 249, 0xffff, &s, false);
        text += end - buf;
        if (*text == '\n')
            text++;
    }
}
