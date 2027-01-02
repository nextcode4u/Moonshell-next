#include <nds.h>
#include <maxmod9.h>
#include <fat.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>
#include "folder.h"
#include "issue_text.h"
#include "filters.h"
#include "hidden.h"
#include "listing.h"
#include "playlist.h"
#include "stock_queue.h"
#include "capture.h"
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include "audio.h"
#include "car.h"
#include "midi.h"
#include "performance.h"
#include "tracker.h"
#include "aac.h"
#include "plugins.h"
#include "art.h"
#include "view.h"
#include "thumb.h"
#include "photo.h"
#include "movie.h"
#include "marks.h"
#include "wave.h"
#include "subtitle.h"
#include "skin.h"
#include "splash.h"
#include "calendar.h"
#include "classic.h"
#include "memo.h"
#include "../probe/alignment.h"
static bool memo_name(const char *name);
#include "wallpaper.h"
#include "settings.h"
#include "stable.h"
#include "order.h"
#include "history.h"
#include "labels.h"
static const char *tr(Label key) { return translated(prefs.language, key); }
#include "sleep_timer.h"
#include "music_keys.h"
#include "music_resume.h"
#include "music_scan.h"
#include "music_search.h"
#include "groups.h"
#include "catalog.h"
#include "mix.h"
#include "pocket.h"
#include "voice.h"
#include "media_info.h"
#include "spectrum.h"
extern Spectrum spectrum;
#include "chapters.h"
#include "captions.h"
#include <nds/system_counter.h>
#include "reader.h"
#include "editor.h"
#include "bookmark.h"
#include "launch.h"
#include "handoff.h"
#include "accessories.h"

static Entry *items;
static Names names_pool;
static char folder_caption[121];
static bool mixed, active_mix, completed, live_order, live_editor;
static Pocket session;
static uint16_t mix_order[MIX_CAPACITY];
static const char *self_path;
static unsigned chapter_stop, playing_length;
static bool jump_to(unsigned second);
static bool absolute_item(const char *name, char path[MEDIA_PATH]);
static unsigned cue_start[99], cue_count;
static char playlist_name[MEDIA_PATH];

static const char *display_name(const char *name)
{
    const char *slash = strrchr(name, '/');
    return slash ? slash + 1 : name;
}

static unsigned hidden_count, hidden_reasons, total_entries;
static bool scan_failed, touch_browser, swapped;
static Flick motion;
static int count, cursor, capacity;
// A queue stores indices into the current listing. It never duplicates paths.
static uint16_t *queue;
static int queue_count, queue_cursor;
static bool queue_dirty, queue_all;
static void restore_bottom(void);
static PrintConsole top, bottom;
static u16 *sub, *wall;
static bool cover, rescan, timed_text;
static int current_cue;
static unsigned cue_tick;
static TrackInfo current;
static int selected_row = -2;
static int planned_cursor = -1;
static bool folder_session, restoring;
static unsigned play_order(void)
{
    return folder_session ? IN_ORDER : prefs.order;
}

static void change_order(void)
{
    prefs.order = (play_order() + 1) % ORDER_COUNT;
    folder_session = false;
}

static void restore_top(void)
{
    videoSetMode(MODE_5_2D);
    int id = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 2, 0);
    bgSetPriority(id, 3);
    consoleInit(&top, 0, BgType_Text4bpp, BgSize_T_256x256, 12, 0, true, true);
    top.PrintChar = label_character;
    bgSetPriority(0, 0);
    wall = bgGetGfxPtr(id);
    skin_draw(wall, false, -1);
}
static const char *notice;
static const char *issue_notice;
static const char *problem(MediaIssue id)
{
    const char *text = issue_text(id, prefs.language);
    issue_notice = id == ISSUE_CANCEL ? NULL : text;
    return text;
}
static const char *skipped_page(unsigned index)
{
    static char detail[96];
    snprintf(detail, sizeof detail, "%s %u / %s", tr(UI_PAGE), index + 1, tr(UI_READ_ERROR));
    return detail;
}

static unsigned zoom, last_zoom, image_number, image_total;
static uint64_t next_slide;
static void slide_reset(void)
{
    next_slide = !prefs.compact_browser && prefs.slide_seconds
                     ? systemCounterGetTicks() + (uint64_t)prefs.slide_seconds * (BUS_CLOCK / 64)
                     : 0;
}
static bool preview_visible, error_visible;
static unsigned preview_idle;
static SleepTimer stop_timer;
static unsigned remaining_seconds(void)
{
    return sleep_remaining(&stop_timer, systemCounterGetTicks(), BUS_CLOCK / 64);
}

static enum Kind mode = FOLDER;
static bool large;
static int rows = PLAIN_ROWS, scroll_y, queue_y;
static int list_origin(void) { return prefs.compact_browser ? list_top(rows) : 0; }
static int touch_index(int y, int selected, int total, int scroll)
{
    if (!prefs.compact_browser)
        return classic_hit(scroll, y, total, list_pitch(rows));
    int index = selected / rows * rows + (y - list_top(rows)) / list_pitch(rows);
    return y >= list_top(rows) && index < total ? index : -1;
}
static int touch_scroll(int selection, int total, int y)
{
    return scroll_target_at(selection, total, rows, y, list_origin());
}
static void update_rows(void)
{
    if (prefs.compact_browser && !skin_rows(large))
        large = false;
    rows = !prefs.compact_browser ? (large ? DOUBLE_ROWS : 10)
         : skin_rows(large) ? (large ? DOUBLE_ROWS : SINGLE_ROWS) : PLAIN_ROWS;
    scroll_y = queue_y = 0;
    selected_row = -2;
}

static enum Kind kind(const char *path)
{
    const char *e = strrchr(path, '.');
    if (!e)
        return OTHER;
    if (!strcasecmp(e, ".nds"))
        return plugins.children ? OTHER : APP;
    if (plugins.internal_ipk && !strcasecmp(e, ".ipk"))
        return IMAGE;
    if (!plugins.children && handler_for(path))
        return EXTERNAL;
    if (!plugins.children && playlist_file(path))
        return MUSIC;
    if (!strcasecmp(e, ".skn"))
        return SKIN;
    if (!strcasecmp(e, ".dpg") || !strcasecmp(e, ".fv") || !strcasecmp(e, ".avi") ||
        (!strcasecmp(e,".mkv")||!strcasecmp(e,".webm")))
        return VIDEO;
    if (plugin_extension(e) || tracker_file(e) || !strcasecmp(e, ".mid") ||
        !strcasecmp(e, ".midi") || game_extension(e) || !strcasecmp(e, ".wma") ||
        !strcasecmp(e, ".asf") || !strcasecmp(e, ".opus") || !strcasecmp(e, ".tta") ||
        !strcasecmp(e, ".wv") || !strcasecmp(e, ".flac") || !strcasecmp(e, ".ogg") ||
        pcm_extension(e) || !strcasecmp(e, ".mp3") || !strcasecmp(e, ".mp2"))
        return MUSIC;
    if (!strcasecmp(e, ".ipk") || !strcasecmp(e, ".jpg") || !strcasecmp(e, ".jpeg") ||
        !strcasecmp(e, ".png") || !strcasecmp(e, ".bmp") || !strcasecmp(e, ".gif"))
        return IMAGE;
    if (!strcasecmp(e, ".txt") || !strcasecmp(e, ".md") || !strcasecmp(e, ".log"))
        return TEXT;
    return OTHER;
}

static int compare(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    if ((x->kind == FOLDER) != (y->kind == FOLDER))
        return x->kind == FOLDER ? -1 : 1;
    return file_order(x->name, y->name);
}

static bool list_append(Entry **list, int *used, int *limit, Names *pool, const char *name,
                        enum Kind k, unsigned bytes)
{
    if (*used == *limit) {
        if (*limit >= (isDSiMode() ? 32768 : 4096))
            return false;
        int n = *limit ? *limit * 2 : 64;
        Entry *p = realloc(*list, n * sizeof *p);
        if (!p)
            return false;
        *list = p;
        *limit = n;
    }
    char *copy = names_add(pool, name);
    if (!copy)
        return false;
    (*list)[(*used)++] = (Entry){copy, k, bytes};
    return true;
}

static bool append_item(const char *name, enum Kind k, unsigned bytes)
{
    if (list_append(&items, &count, &capacity, &names_pool, name, k, bytes))
        return true;
    notice = tr(UI_FULL);
    return false;
}

static void scan_folder(const char *select, bool explicit_target, bool reveal)
{
    uint64_t scan_start = systemCounterGetTicks();
    void *dir = folder_open();
    motion = (Flick){0};
    folder_caption[0] = 0;
    active_mix = false;
    mixed = false;
    cue_count = 0;
    playlist_name[0] = 0;
    thumb_reset();
    names_clear(&names_pool);
    if (capacity > 256) {
        free(items);
        items = NULL;
        capacity = 0;
    }
    scroll_y = queue_y = 0;
    count = cursor = 0;
    hidden_count = hidden_reasons = total_entries = 0;
    scan_failed = !dir;
    if (!dir) {
        notice = tr(UI_BAD_DIR);
        folder_profile(scan_start, 0, 0);
        return;
    }
    char cwd[1024];
    hidden_folder("");
    bool root = false;
    if (getcwd(cwd, sizeof cwd)) {
        const char *slash = strchr(cwd, '/');
        root = slash && !slash[1];
        folder_tail(folder_caption, cwd);
        hidden_folder(cwd);
    }
    for (;;) {
        FileInfo info;
        int result = folder_next(dir, &info);
        if (result <= 0) {
            if (result < 0) {
                notice = tr(UI_BAD_DIR);
                scan_failed = true;
            }
            break;
        }
        const char *name = info.name;
        bool direct = explicit_target && select && !strcasecmp(name, select);
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        total_entries++;
        bool private_name = *name == '.' || (root && !strcasecmp(name, "moonshell-next"));
        if (info.folder && !prefs.show_hidden && hidden_child(name))
            private_name = true;
        unsigned mask = file_filters(&info, &prefs, private_name);
        if (mask && !direct && plugins.children)
            continue;
        enum Kind k = info.folder ? FOLDER : kind(name);
        if (k == OTHER || (plugins.children && k == SKIN))
            continue;
        if (mask && !direct && !reveal) {
            hidden_count++;
            hidden_reasons |= mask;
            continue;
        }
        if (!append_item(name, k, info.bytes))
            break;
    }
    folder_close(dir);
    if (count)
        qsort(items, count, sizeof(*items), compare);
    folder_profile(scan_start, count, names_pool.blocks);
    if (select)
        for (int i = 0; i < count; i++)
            if (!strcasecmp(items[i].name, select)) {
                cursor = i;
                break;
            }
}

static void scan(const char *select) { scan_folder(select, false, false); }
static bool recover_folder(void)
{
    if (count || (!scan_failed && !hidden_count))
        return false;
    notice = NULL;
    scan_folder(NULL, false, !scan_failed && !plugins.children);
    return true;
}

// A playlist is an ordered view of local media. Stay in its parent directory
// so Back can restore the list selection without changing the working drive.
static void open_playlist(const char *name)
{
    char cwd[MEDIA_PATH], path[MEDIA_PATH];
    if (strlen(name) >= sizeof playlist_name || !getcwd(cwd, sizeof cwd)) {
        notice = tr(UI_BAD_PATH);
        return;
    }
    FILE *f = fopen(name, "rb");
    if (!f) {
        notice = tr(UI_READ_ERROR);
        return;
    }
    uint64_t start = systemCounterGetTicks();
    active_mix = false;
    strcpy(playlist_name, name);
    thumb_reset();
    names_clear(&names_pool);
    scroll_y = queue_y = 0;
    count = cursor = 0;
    hidden_count = hidden_reasons = total_entries = 0;
    scan_failed = false;
    folder_tail(folder_caption, playlist_name);
    motion = (Flick){0};
    int result;
    unsigned checked = 0;
    const char *ext = strrchr(playlist_name, '.');
    static PlaylistState state;
    state = (PlaylistState){.cue = ext && !strcasecmp(ext, ".cue"),
                            .pls = ext && !strcasecmp(ext, ".pls")};
    cue_count = 0;
    mixed = !state.cue && !state.pls;
    while ((result = playlist_entry(f, cwd, path, &state)) > 0) {
        // Give slow cards a cancellable load without polling on every file.
        if (!(++checked % 16) && !(REG_KEYINPUT & KEY_B)) {
            result = -2;
            break;
        }
        struct stat st;
        enum Kind type = kind(path);
        if ((type != MUSIC && !(mixed && type == VIDEO)) || stat(path, &st) ||
            !S_ISREG(st.st_mode) || st.st_size <= 0)
            continue;
        if (state.cue && cue_count >= 99) {
            notice = problem(ISSUE_CUE);
            break;
        }
        if (!append_item(path, type, st.st_size))
            break;
        if (state.cue)
            cue_start[cue_count++] = state.second;
    }
    fclose(f);
    if (!count || result < 0) {
        char original[MEDIA_PATH];
        strcpy(original, playlist_name);
        scan(original);
        notice = problem(result == -2 ? ISSUE_CANCEL : result < 0 ? ISSUE_READ : ISSUE_PLAYLIST);
    } else {
        total_entries = count;
        folder_profile(start, count, names_pool.blocks);
    }
}

static void refresh(void)
{
    if (*playlist_name)
        return;
    int old = cursor;
    char *name = count ? strdup(items[cursor].name) : NULL;
    scan(name);
    if (name && count && strcasecmp(name, items[cursor].name))
        cursor = old < count ? old : count - 1;
    free(name);
}

static void header(PrintConsole *screen, const char *title)
{
    consoleSelect(screen);
    consoleClear();
    consoleSetColor(screen, CONSOLE_LIGHT_CYAN);
    printf(" %s\n ------------------------------\n", title);
    consoleSetColor(screen, CONSOLE_WHITE);
}

static void label(const char *s, int limit)
{
    while (limit-- && *s) {
        unsigned ch = label_char(&s);
        putchar(ch < 127 ? ch : '?');
    }
}

static void back(void);
static void draw(void);

static void control_box(int x, int y, int w, int h, uint16_t color)
{
    for (int row = 0; row < h; row++) {
        int pad = row == 0 || row == h - 1 ? 3 : row == 1 || row == h - 2 ? 1 : 0;
        uint16_t *dst = sub + 256 * (row + y) + x;
        for (int i = pad; i < w - pad; i++)
            dst[i] = color;
    }
}

static void progress_label(unsigned sec, unsigned total)
{
    consoleSetCursor(&bottom, 1, 3);
    printf("%02u:%02u / %02u:%02u   Vol %3u", sec / 60, sec % 60, total / 60, total % 60, volume);
}
static void playback_progress(unsigned sec, unsigned total)
{
    progress_label(sec, total);
    control_box(8, 36, 240, 19, 0xaca4);
    unsigned fill = total ? (uint64_t)sec * 240 / total : 0;
    if (fill)
        control_box(8, 36, fill > 240 ? 240 : fill, 19, 0xeb24);
}

static int subtitle_delay, video_delay;
static bool subtitles;
static int loop_start = -1, loop_end = -1;
static unsigned video_message_frames;
static char video_message[60];
static void playback_controls(void)
{
    unsigned sec = mode == VIDEO ? audio_milliseconds() / 1000 : audio_seconds(),
             total = audio_length();
    playback_progress(sec, total);
    if (mode == MUSIC) {
        consoleSetCursor(&bottom, 1, 0);
        printf("%s", tr(UI_QUEUE));
    }
    const char *names[] = {mode == MUSIC ? tr(UI_PREV) : "-5 sec",
                           paused ? tr(UI_PLAY) : tr(UI_PAUSE),
                           mode == MUSIC ? tr(UI_NEXT) : "+5 sec",
                           "Vol -",
                           tr(UI_STOP),
                           "Vol +"};
    bool strip = mode == MUSIC && skin_music_ready();

    bool order_icon = false;
    if (strip) {
        skin_music(sub, paused);
        order_icon = skin_order(sub, play_order());
        names[4] = tr(UI_ONCE + play_order());
    }
    for (int i = strip ? 3 : 0; i < 6; i++) {
        if (i == 4 && order_icon)
            continue;
        int x = 8 + 80 * (i % 3), y = 60 + 36 * (i / 3);
        control_box(x, y, 76, 32, i == 1 ? 0xb183 : 0xb906);
        consoleSetCursor(&bottom, (x + 38 - 4 * label_cells(names[i])) / 8, (y + 12) / 8);
        printf("%s", names[i]);
    }
    if (strip) {
        consoleSetCursor(&bottom, 1, 16);
        printf("L %s", tr(UI_PREV));
        consoleSetCursor(&bottom, 21, 16);
        printf("R %s", tr(UI_NEXT));
    }
    consoleSetCursor(&bottom, 1, strip ? 18 : 17);
    printf("%s\n %s\n %s", tr(UI_TRANSPORT), tr(UI_SEEK), tr(UI_LEVEL));
    if (mode == MUSIC) {
        if (!strip)
            printf("\n L / R  %s / %s", tr(UI_PREV), tr(UI_NEXT));
        printf("\n X %s  %s", tr(UI_ORDER), tr(UI_ONCE + play_order()));
    }
    consoleSetCursor(&bottom, 1, 22);
    if (plugins.car_supply && mode == MUSIC)
        printf("SELECT  %s", (const char *[]){"L + R", "L", "R"}[output_side]);
    else if (stop_timer.choice) {
        unsigned left = remaining_seconds();
        printf("SELECT %-12s %02u:%02u", tr(UI_TIMER), left / 60, left % 60);
    } else
        printf("SELECT %-12s %s", tr(UI_TIMER), tr(UI_OFF));
}

// The movie owns the lower screen until a modal dialog or a new item
// invalidates selected_row. Leave static controls and text in VRAM.
enum { MOVIE_PANEL = -5 };
static void video_panel(void)
{
    static TransportState old;
    static unsigned timer, choice;
    static const char *shown;
    bool init = selected_row != MOVIE_PANEL;
    bool classic = skin_transport_ready();
    TransportState now = {audio_milliseconds() / 1000, audio_length(), volume, paused};
    unsigned left = stop_timer.choice ? remaining_seconds() : 0;
    const char *caption = video_message_frames ? video_message : subtitles ? subtitle_text() : NULL;
    bool time_changed =
        init || old.seconds != now.seconds || old.total != now.total || old.volume != now.volume;
    if (init) {
        selected_row = MOVIE_PANEL;
        shown = NULL;
        if (classic) {
            consoleSelect(&bottom);
            consoleClear();
            skin_transport(sub, now.seconds, now.total, volume, paused);
            control_box(4, 161, 248, 30, 0xaca4);
        } else {
            skin_draw(sub, true, -1);
            header(&bottom, tr(UI_CONTROLS));
            playback_controls();
        }
    } else {
        consoleSelect(&bottom);
        if (classic)
            skin_transport_update(sub, &old, &now);
        else {
            if (time_changed) {
                progress_label(now.seconds, now.total);
                unsigned a = old.total ? (uint64_t)old.seconds * 240 / old.total : 0;
                unsigned b = now.total ? (uint64_t)now.seconds * 240 / now.total : 0;
                if (a > 240)
                    a = 240;
                if (b > 240)
                    b = 240;
                if (a != b)
                    for (int y = 0; y < 19; y++) {
                        int pad = y == 0 || y == 18 ? 3 : y == 1 || y == 17 ? 1 : 0;
                        int from = (int)(a < b ? a : b) - pad, to = (int)(a > b ? a : b) - pad;
                        if (from < pad)
                            from = pad;
                        for (int x = from; x < to; x++)
                            sub[(36 + y) * 256 + 8 + x] = a < b ? 0xeb24 : 0xaca4;
                    }
            }
            if (old.paused != paused) {
                const char *title = tr(paused ? UI_PLAY : UI_PAUSE);
                for (unsigned i = 11; i < 21; i++)
                    bottom.fontBgMap[9 * 32 + i] = 0;
                consoleSetCursor(&bottom, (126 - 4 * label_cells(title)) / 8, 9);
                printf("%s", title);
            }
        }
    }
    bool restore = shown && !caption;
    if (restore)
        movie_footer(sub, true);
    if (!caption) {
        if (classic && (time_changed || restore)) {
            consoleSetCursor(&bottom, 1, 21);
            printf("%02u:%02u / %02u:%02u   Vol %3u", now.seconds / 60, now.seconds % 60,
                   now.total / 60, now.total % 60, volume);
        }
        if (init || restore || choice != stop_timer.choice || timer != left) {
            consoleSetCursor(&bottom, 1, 22);
            if (stop_timer.choice)
                printf("SELECT %-12s %02u:%02u", tr(UI_TIMER), left / 60, left % 60);
            else
                printf("SELECT %-12s %-5s", tr(UI_TIMER), tr(UI_OFF));
        }
    } else if (caption != shown || caption == video_message) {
        if (!shown) {
            movie_footer(sub, false);
            // The fallback clock is above the subtitle area. Clear only the
            // footer rows that can overlap the cue.
            for (unsigned row = classic ? 21 : 22; row <= 22; row++)
                for (unsigned x = 0; x < 32; x++)
                    bottom.fontBgMap[row * 32 + x] = 0;
        }
        classic_subtitle(sub, caption);
    }
    shown = caption;
    old = now;
    timer = left;
    choice = stop_timer.choice;
}

// Touch coordinates share the same card and progress bounds as the renderer.
static unsigned media_key(void)
{
    touchPosition p;
    touchRead(&p);
    bool classic = mode == VIDEO && skin_transport_ready();
    if (classic && p.py >= 48) {
        if (p.py >= 161)
            return KEY_SELECT;
        if (p.px >= 208 && p.px < 240 && p.py >= 56 && p.py < 152) {
            audio_volume((151 - p.py) * 127 / 95 - (int)volume);
            draw();
            return 0;
        }
        if (p.py < 112 && p.px >= 8 && p.px < 200)
            return p.px < 72 ? KEY_LEFT : p.px < 136 ? KEY_A : KEY_RIGHT;
        return p.py >= 112 && p.py < 160 && p.px >= 80 && p.px < 128 ? KEY_B : 0;
    }
    bool strip = mode == MUSIC && skin_music_ready();
    if (strip && p.py >= 56 && p.py < 96) {
        const unsigned key[] = {KEY_L, KEY_A, KEY_R, KEY_B};
        return key[p.px / 64];
    }
    if (strip && skin_order_ready(play_order()) && p.py >= 96 && p.py < 144 &&
        p.px >= 96 && p.px < 160)
        return KEY_X;
    if (!classic && (p.px < 8 || p.px >= 248))
        return 0;
    if (mode == MUSIC && p.py < 20)
        return KEY_Y;
    if (p.py >= 176)
        return KEY_SELECT;
    if (mode == MUSIC && p.py >= 168)
        return KEY_X;
    if (classic || (p.py >= 36 && p.py < 55)) {
        unsigned len = audio_length();
        if (!len)
            return 0;
        int delta =
            (int)((uint64_t)(classic ? p.px : p.px - 8) * (len - 1) / (classic ? 255 : 239)) -
            (int)audio_seconds();
        if (mode == MUSIC)
            audio_seek(delta);
        else if (!movie_seek(delta)) {
            back();
            notice = (REG_KEYINPUT & KEY_B) ? tr(UI_BAD_SEEK) : tr(UI_CANCEL);
        }
        draw();
        return 0;
    }
    if (p.py < 60 || p.py >= 128 || (p.py - 60) % 36 >= 32 || (p.px - 8) % 80 >= 76)
        return 0;
    const unsigned actions[] = {mode == MUSIC ? KEY_L : KEY_LEFT,
                                KEY_A,
                                mode == MUSIC ? KEY_R : KEY_RIGHT,
                                KEY_DOWN,
                                strip ? KEY_X : KEY_B,
                                KEY_UP};
    return actions[(p.py - 60) / 36 * 3 + (p.px - 8) / 80];
}

static void file_size(unsigned bytes)
{
    if (bytes < 1024)
        printf("%u B", bytes);
    else if (bytes < 1024 * 1024)
        printf("%u KiB", bytes / 1024);
    else
        printf("%u.%u MiB", bytes >> 20, ((bytes & 0xfffff) * 10) >> 20);
}

// Keep decoder diagnostics in English internally. Localize the display at
// one boundary so the host tests and codec API remain independent of UI state.
static const char *display_notice(const char *detail)
{
    if (!prefs.language || !detail)
        return detail;
    static const struct {
        const char *reason, *subject;
        Label action;
    } notices[] = {
        {"Not enough memory", "", UI_MEMORY},
        {"Cannot open audio", "", UI_MISSING},
        {"Unsupported or damaged audio", "", UI_FILE_AUDIO},
        {"Seek failed", "", UI_BAD_SEEK},
        {"Track unavailable", "", UI_MISSING},
        {"Audio read failed", "", UI_FILE_AUDIO},
        {"MIDI outside size limit", "MIDI", UI_LIMIT},
        {"MIDI exceeds one hour", "MIDI 1 h", UI_LIMIT},
        {"Invalid MIDI", "MIDI", UI_BAD},
        {"No MIDI preset", "MIDI", UI_MISSING},
        {"Add moonshell-next/bank.sf2", "bank.sf2", UI_MISSING},
        {"Cannot load SoundFont", "SoundFont", UI_FAILED},
        {"SoundFont outside size limit", "SoundFont", UI_LIMIT},
        {"Requires AAC-LC or 16-bit ALAC", "AAC/ALAC", UI_BAD},
        {"Game music limit is 512 KiB", "512 KiB", UI_LIMIT},
        {"Game music limit is 2 MiB", "2 MiB", UI_LIMIT},
        {"Cannot decode game music", "GME", UI_FAILED},
        {"Check PCM format or header", "PCM", UI_BAD},
        {"Check Ogg Vorbis stream", "Vorbis", UI_BAD},
        {"Cannot decode FLAC stream", "FLAC", UI_FAILED},
        {"Check DPG PCM audio", "DPG PCM", UI_BAD},
        {"Check DPG Vorbis audio", "DPG Vorbis", UI_BAD},
        {"Check DPG MPEG audio", "DPG MPEG", UI_BAD},
        {"Check AVI MP3 audio", "AVI MP3", UI_BAD},
        {"Missing MPEG bitrate", "MPEG", UI_BAD},
        {"MPEG audio needs 8-48 kHz", "8-48 kHz", UI_BAD},
        {"Audio file too short", "", UI_READ_ERROR},
        {"Requires lossless PCM WavPack", "WavPack", UI_BAD},
        {"Unsupported Opus stream", "Opus", UI_BAD},
        {"Opus read failed", "Opus", UI_FAILED},
        {"WavPack read failed", "WavPack", UI_FAILED},
        {"MP4 audio read failed", "MP4", UI_FAILED},
        {"Unsupported WMA stream", "WMA", UI_BAD},
        {"Requires 8/16/24-bit TTA1", "TTA1", UI_BAD},
        {"WMA decode failed", "WMA", UI_FAILED},
        {"AAC read failed", "AAC", UI_FAILED},
        {"Invalid MPEG audio", "MPEG", UI_BAD},
        {"Vorbis read failed", "Vorbis", UI_FAILED},
        {"Module read failed", "MOD", UI_FAILED},
        {"Invalid or oversized module", "MOD", UI_BAD},
        {"Sample rate changed", "Hz", UI_FAILED},
        {"Game audio failed", "GME", UI_FAILED},
        {"Storage unavailable", "", UI_STORAGE},
        {"Unsupported storage", "", UI_STORAGE},
        {"Invalid DPG", "DPG", UI_BAD},
        {"Invalid EXT0 file", "EXT0", UI_BAD},
        {"App unavailable", "", UI_MISSING},
        {"Unsupported NDS homebrew", "NDS", UI_BAD},
        {"Invalid loader layout", "NDS", UI_FAILED},
        {"Unsupported DLDI driver", "DLDI", UI_BAD},
        {"Cannot prepare extlink.dat", "extlink.dat", UI_FAILED},
        {"Launch failed", "NDS", UI_FAILED},
        {"Editor limit is 128 KiB", "128 KiB", UI_LIMIT},
        {"Editor requires ASCII text", "ASCII", UI_BAD},
        {"Keyboard unavailable", "", UI_BAD_TEXT},
    };
    for (unsigned i = 0; i < sizeof notices / sizeof *notices; i++)
        if (!strcmp(notices[i].reason, detail)) {
            static char msg[96];
            Label action = notices[i].action;
            if (action == UI_FILE_AUDIO || action == UI_STORAGE)
                snprintf(msg, sizeof msg, "%s / %s", tr(action), tr(UI_FAILED));
            else if (!*notices[i].subject)
                return tr(action);
            else
                snprintf(msg, sizeof msg, "%s / %s", notices[i].subject, tr(action));
            return msg;
        }
    return detail;
}
static bool folder_locked(void)
{
    if (!prefs.lock_folder)
        return false;
    static char msg[64];
    snprintf(msg, sizeof msg, "%s: %s", tr(UI_NAVIGATE), tr(UI_OFF));
    notice = msg;
    return true;
}

static bool show_file_error(void)
{
    static const Label errors[] = {UI_BAD_DIR, UI_BAD_PATH, UI_READ_ERROR, UI_MISSING,
                                   UI_BAD_PHOTO, UI_BAD_TEXT, UI_BAD_SKIN, UI_FULL, UI_FAILED};
    if (!notice)
        return false;
    bool error = notice == issue_notice || notice == audio_error;
    for (unsigned i = 0; i < sizeof errors / sizeof *errors; i++)
        if (notice == tr(errors[i]))
            error = true;
    if (!error)
        return false;
    uint16_t ink;
    if (!skin_error(wall, &ink))
        return false;
    BG_PALETTE[16 + 15] = ink;
    consoleSetColor(&top, 1);
    // Each non-ASCII label cell is encoded by a pair of tile bytes.
    unsigned line = 17;
    for (const char *text = display_notice(notice); *text && line < 22; line += 2) {
        consoleSetCursor(&top, 2, line);
        int count = 0, split = 0;
        for (int i = 0; i < 21 && text[count]; i++) {
            if (text[count] == ' ')
                split = count;
            count += (unsigned char)text[count] >= 128 && text[count + 1] ? 2 : 1;
        }
        if (text[count] && split)
            count = split;
        printf("%.*s", count, text);
        text += count;
        while (*text == ' ')
            text++;
    }
    consoleSetColor(&top, CONSOLE_WHITE);
    return true;
}

static void print_notice(void)
{
    const char *text = display_notice(notice);
    unsigned n = 0;
    for (unsigned i = 0; i < 30 && text[n]; i++)
        n += ((unsigned char)text[n] >= 128 && text[n + 1]) ? 2 : 1;
    printf("%.*s", (int)n, text);
}

static void browser_display(bool upper)
{
    if (swapped == upper)
        return;
    if (upper)
        lcdMainOnBottom();
    else
        lcdMainOnTop();
    swapped = upper;
}

static void file_clock(void)
{
    if (mode != FOLDER || preview_visible || error_visible)
        return;
    static struct tm saved;
    static uint64_t last;
    uint64_t ticks = systemCounterGetTicks();
    if (!last || ticks - last >= BUS_CLOCK / 64) {
        time_t now = time(NULL);
        struct tm *local = localtime(&now);
        if (!local)
            return;
        saved = *local;
        last = ticks;
    }
    if (!prefs.compact_browser && count) {
        classic_time(wall, saved.tm_year+1900, saved.tm_mon+1, saved.tm_mday,
                     saved.tm_hour, saved.tm_min, saved.tm_sec, prefs.clock_twelve, false);
        return;
    }
    skin_browser_time(wall, saved.tm_year + 1900, saved.tm_mon + 1, saved.tm_mday,
                       saved.tm_hour, saved.tm_min, prefs.clock_twelve);
}

static void classic_list(bool songs)
{
    int length = songs ? queue_count : count;
    int selected = songs ? queue_cursor : cursor;
    int pitch = list_pitch(rows);
    int *scroll = songs ? &queue_y : &scroll_y;
    *scroll = classic_follow(*scroll, selected, length, pitch);
    consoleSelect(&bottom);
    consoleClear();
    skin_classic_wall(sub, true);
    for (int i = *scroll / pitch; i < length && i*pitch - *scroll < 192; i++) {
        int index = songs ? queue[i] : i;
        Entry *entry = &items[index];
        static char caption[MEDIA_PATH];
        const char *text = row_caption(display_name(entry->name),
            prefs.hide_extensions && entry->kind != FOLDER, caption, sizeof caption);
        classic_row(sub, i*pitch - *scroll, entry->kind, large, i == selected,
                    songs && index == cursor, text, entry->bytes, !prefs.hide_sizes);
        if (!songs && !prefs.hide_thumbnails)
            thumb_row(sub, i*pitch - *scroll, large, index);
    }
    skin_scroll_at(sub, length, rows, *scroll, 0);
    selected_row = -2;
}

static void image_overview(void)
{
    picture_overview(sub);
    if (!prefs.compact_browser && count && (!prefs.hide_photo_info || notice))
        classic_photo_info(sub, prefs.language, display_name(items[cursor].name),
                           notice ? display_notice(notice) : NULL, picture_width(),
                           picture_height(), picture_percent(),
                           picture_count ? picture_index + 1 : image_number,
                           picture_count ? picture_count : image_total, photo_preview,
                           picture_expanded(), plugins.children, memo_name(items[cursor].name));
}

static void draw(void)
{
    if (mode == IMAGE && !prefs.compact_browser) {
        browser_display(true);
        consoleSelect(&bottom);
        consoleClear();
        image_overview();
        selected_row = -2;
        return;
    }
    browser_display(mode == FOLDER && plugins.swap_browser && !touch_browser);
    if (mode == TEXT) {
        header(&top, tr(UI_READER));
        skin_panel(wall, PAGE_WALL);
        uint16_t ink = skin_ink(INK_READER, false);
        BG_PALETTE[16 + 15] = ink;
        consoleSetColor(&top, 1);
        ReaderResult result = reader_render(wall, ink);
        if (result != READER_OK)
            notice = tr(result == READER_ERROR ? UI_READ_ERROR : UI_NEXT_LIMIT);
        consoleSetColor(&top, CONSOLE_WHITE);
    }
    preview_idle = 0;
    if (mode == FOLDER && (preview_visible || error_visible)) {
        error_visible = false;
        skin_draw(wall, false, -1);
        preview_visible = false;
    }
    if (mode == FOLDER && !prefs.compact_browser && count) {
        consoleSelect(&top);
        consoleClear();
        classic_help(wall, prefs.language, plugins.children, folder_caption,
                     display_name(items[cursor].name), notice ? display_notice(notice) : NULL);
        error_visible = show_file_error();
        if (!error_visible)
            file_clock();
        classic_list(false);
        return;
    }
    if (mode == MUSIC && queue && !prefs.compact_browser && !cover && !tracks && !midi_length()) {
        consoleSelect(&top);
        consoleClear();
        classic_music(wall, prefs.language, display_name(items[cursor].name), current.title,
                      current.artist, audio_seconds(), audio_length(), rate, volume, paused, queue_all, timed_text,
                      play_order());
        time_t now = time(NULL);
        struct tm *local = localtime(&now);
        if (local && !timed_text)
            classic_time(wall, local->tm_year+1900, local->tm_mon+1, local->tm_mday,
                         local->tm_hour, local->tm_min, local->tm_sec, prefs.clock_twelve, true);
        if (timed_text) {
            current_cue = captions_at(audio_milliseconds());
            classic_captions(wall, caption_line(current_cue - 1), caption_line(current_cue),
                             caption_line(current_cue + 1), captions_adjust(0));
        }
        if (queue_dirty)
            classic_list(true);
        queue_dirty = false;
        return;
    }
    if (mode == VIDEO) {
        video_panel();
        return;
    }
    if (mode == MUSIC || mode == FOLDER) {
        header(&top, mode == MUSIC ? tr(UI_NOW) : "Moonshell-next");
        static bool painted;
        if (painted && mode == FOLDER)
            skin_draw(wall, false, -1);
        painted = false;
        if (count) {
            const char *name =
                mode == MUSIC && current.title[0] ? current.title : display_name(items[cursor].name);
            printf("\n ");
            painted = label_bitmap(wall, 8, 24, 12, 2, 0xffff, name);
            if (!painted)
                label(name, mode == MUSIC ? 60 : 90);
            if (mode == MUSIC && current.artist[0]) {
                consoleSetCursor(&top, 1, 6);
                if (!label_bitmap(wall, 8, 48, 12, 1, 0xffff, current.artist))
                    label(current.artist, 30);
            }
        }
        if (mode == MUSIC) {
            char info[32], event[32];
            if (midi_status(info, event)) {
                consoleSetCursor(&top, 1, 6);
                printf("%s", info);
                consoleSetCursor(&top, 1, 7);
                printf("%s", event);
            }
            if (tracks) {
                consoleSetCursor(&top, 1, 7);
                printf("%s %u / %u", tr(UI_FILE_AUDIO), track + 1, tracks);
            }
            consoleSetCursor(&top, 1, 9);
            unsigned sec = audio_seconds(), len = audio_length();
            printf("%s  %02u:%02u / %02u:%02u\n\n %u Hz   Vol %u\n\n %s",
                   tr(paused ? UI_PAUSED : UI_ONE), sec / 60, sec % 60, len / 60, len % 60, rate,
                   volume, tr(UI_ONCE + play_order()));
        } else {
            consoleSetCursor(&top, 1, 8);
            if (count) {
                Entry *item = &items[cursor];
                printf("%s", tr(UI_FILE_FOLDER + item->kind));
                if (item->kind != FOLDER && !prefs.hide_sizes) {
                    printf("  ");
                    file_size(item->bytes);
                }
            }
            error_visible = show_file_error();
            if (!error_visible)
                file_clock();
            consoleSetCursor(&top, 1, 10);
            printf("%s   %d / %d", isDSiMode() ? "DSi" : "DS", count ? cursor + 1 : 0, count);
            consoleSetCursor(&top, 1, 12);
            printf("%s %d / %d", tr(UI_PAGE), count ? cursor / rows + 1 : 0,
                   (count + rows - 1) / rows);
        }
        if (mode == FOLDER && !error_visible) {
            consoleSetCursor(&top, 1, 16);
            consoleSetColor(&top, CONSOLE_LIGHT_CYAN);
            if (plugins.children || *playlist_name)
                printf("%s\n START %s", tr(UI_OPEN), tr(UI_EXIT));
            else
                printf("%s\n X %s: %s  START %s\n SELECT %s  Y %s:%s\n", tr(UI_OPEN), tr(UI_HID),
                       tr(prefs.show_hidden ? UI_ON : UI_OFF), tr(UI_EXIT), tr(UI_OPTIONS),
                       tr(UI_SYS), tr(prefs.hide_system ? UI_OFF : UI_ON));
            if (!plugins.children) {
                consoleSetCursor(&top, 1, 19);
                printf("R+SELECT %s", tr(UI_APPS));
            }
            if (notice) {
                consoleSetCursor(&top, 1, 21);
                consoleSetColor(&top, CONSOLE_YELLOW);
                print_notice();
            }
        }
    }
    if (queue && !queue_dirty)
        return;
    queue_dirty = false;
    if (queue && queue_count && !prefs.compact_browser) {
        classic_list(true);
        return;
    }
    bool listing = mode == FOLDER || queue;
    int selection = queue ? queue_cursor : cursor;
    int length = queue ? queue_count : count;
    int row = (rows == PLAIN_ROWS && listing && length) ? 4 + selection % rows : -1;
    // Erase the old overview on zoom changes, without repainting the skin on every pan.
    static unsigned previous_zoom;
    unsigned current_zoom = mode == IMAGE ? zoom : 0;
    if (row != selected_row || listing || previous_zoom != current_zoom) {
        previous_zoom = current_zoom;
        skin_draw(sub, true, row);
        selected_row = listing && rows != PLAIN_ROWS ? -3 : row;
    }
    header(&bottom, queue     ? tr(queue_all ? UI_BROWSER : UI_SONGS)
                    : listing ? tr(UI_BROWSER)
                              : tr(UI_CONTROLS));
    if (listing) {
        if (!queue) {
            consoleSetCursor(&bottom, 0, 0);
            if (!plugins.children)
                printf("[%s]          ", tr(UI_RECENT));
            consoleSetCursor(&bottom, 14, 0);
            printf("[%s]", tr(UI_CLOCK));
            consoleSetCursor(&bottom, 0, 2);
        }
        if (!queue && !plugins.children && skin_rows(false) && skin_rows(true)) {
            consoleSetCursor(&bottom, 21, 0);
            printf("[%s]", large ? tr(UI_DOUBLE) : tr(UI_SINGLE));
            consoleSetCursor(&bottom, 0, 2);
        }
        if (rows == DOUBLE_ROWS) {
            consoleSetCursor(&bottom, 0, 1);
            printf("                               ");
        }
        consoleSetCursor(&bottom, queue ? 1 : 0, rows == DOUBLE_ROWS ? 1 : 2);
        if (queue) {
            printf("X %s  B %s", tr(queue_all ? UI_SONGS : UI_FILE_FOLDER), tr(UI_BACK));
        } else
            label(folder_caption, 30);
        if (!length) {
            consoleSetCursor(&bottom, 1, 5);
            if (!queue && scan_failed)
                printf("%s\n\n A %s", tr(UI_BAD_DIR), tr(UI_RESCAN));
            else if (!queue && hidden_count && !plugins.children) {
                static const Label reasons[] = {UI_HIDDEN, UI_SYSTEM, UI_EMPTY, UI_READONLY, UI_ARCHIVE, UI_NDS_FILES};
                printf("%s %u", tr(UI_FILTERED), hidden_count);
                for (unsigned i = 0; i < sizeof reasons / sizeof *reasons; i++)
                    if (hidden_reasons & (1u << i))
                        printf("\n %s: %s", tr(reasons[i]), tr(UI_OFF));
                consoleSetCursor(&bottom, 1, 13);
                consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
                printf("A %s\n SELECT %s", tr(UI_SHOW_ONCE), tr(UI_OPTIONS));
            } else
                printf("%s", tr(!queue && !total_entries ? UI_EMPTY_DIR : UI_NONE));
        }
        for (int i = selection / rows * rows; i < length && i < selection / rows * rows + rows;
             i++) {
            int item = queue ? queue[i] : i;
            static char short_name[MEDIA_PATH];
            const char *caption = row_caption(display_name(items[item].name),
                prefs.hide_extensions && items[item].kind != FOLDER, short_name, sizeof short_name);
            if (rows != PLAIN_ROWS) {
                bool light = skin_item(sub, i % rows, items[item].kind, large, i == selection);
                uint16_t color = skin_text(light, items[item].kind == FOLDER, i == selection);
                // Six independent palette slots keep previously drawn rows readable.
                int slot = 1 + 3 * light + (i == selection ? 2 : items[item].kind == FOLDER);
                BG_PALETTE_SUB[slot * 16 + 15] = color;
                consoleSetColor(&bottom, slot);
                bool marked = queue && item == cursor && skin_playing(sub, i % rows, large);
                int y = list_top(rows) + (i % rows) * list_pitch(rows);
                int line = (y + (large ? 8 : 5) + 4) / 8;
                consoleSetCursor(&bottom, large ? 5 : 3, line);
                if (!label_bitmap(sub, large ? 40 : 24, y + (large ? 5 : 3), 12,
                                  1, color, caption))
                    label(caption, large ? 24 : 26);
                if (queue && item == cursor && !marked) {
                    consoleSetCursor(&bottom, 29, line);
                    printf("*");
                }
                if (large) {
                    consoleSetCursor(&bottom, 5, (y + 24) / 8);
                    printf("%s", tr(UI_FILE_FOLDER + items[item].kind));
                    if (items[item].kind != FOLDER && !prefs.hide_sizes) {
                        consoleSetCursor(&bottom, 19, (y + 24) / 8);
                        file_size(items[item].bytes);
                    }
                }
                continue;
            }
            consoleSetCursor(&bottom, 0, 4 + i % rows);
            consoleSetColor(&bottom, i == selection ? CONSOLE_YELLOW : CONSOLE_WHITE);
            printf("%c %s ",
                   queue && item == cursor ? '*'
                   : i == selection        ? '>'
                                           : ' ',
                   (const char *[]){"DIR", "MUS", "IMG", "TXT", "DPG", "SKN", "NDS",
                                    "EXT"}[items[item].kind]);
            if (!label_bitmap(sub, 48, 32 + (i % rows) * 8, 8, 1, i == selection ? 0x83ff : 0xffff,
                              caption))
                label(caption, 23);
        }
        skin_scroll(sub, length, rows, selection);
    } else if (mode == MUSIC) {
        playback_controls();
    } else if (mode == IMAGE)
        printf("\n A %s\n D-pad %s\n B %s", tr(UI_ZOOM), tr(UI_PAN), tr(UI_BACK));
    else if (!prefs.compact_browser)
        printf("\n %s %u  %u%%\n %s\n %s\n A %s\n X/L %s\n Y/R %s\n SELECT %s\n B %s",
               tr(UI_PAGE), page + 1, reader_percent(), reader_encoding(), tr(UI_TURN), tr(UI_NEXT),
               tr(UI_MARK), tr(UI_GOTO), tr(UI_OPTIONS), tr(UI_BACK));
    else if (plugins.children)
        printf("\n %s %u\n %s\n X %s: %s\n Y %s\n SELECT %s\n B %s", tr(UI_PAGE), page + 1,
               tr(UI_TURN), tr(UI_ENCODING), reader_encoding(), tr(UI_MARK), tr(UI_GOTO),
               tr(UI_BACK));
    else
        printf("\n %s %u\n %s\n X %s: %s\n A %s\n Y %s\n SELECT %s\n B %s", tr(UI_PAGE), page + 1,
               tr(UI_TURN), tr(UI_ENCODING), reader_encoding(), tr(UI_EDIT), tr(UI_MARK),
               tr(UI_GOTO), tr(UI_BACK));
    if (mode == IMAGE) {
        printf("\n X 200%%  Y 50%%");
        if (!prefs.compact_browser && !plugins.children)
            printf("\n START %s", tr(UI_SET_WALL));
        if (!prefs.compact_browser && !plugins.children && count && memo_name(items[cursor].name))
            printf("\n SELECT %s", tr(UI_EDIT_NOTE));
        if (zoom)
            printf("\n %u%%", zoom);
        if (picture_count)
            printf("\n L/R IPK %u/%u%s", picture_index + 1, picture_count,
                   picture_expanded() ? " Slot-2" : "");
    }
    if (mode == IMAGE && zoom)
        picture_overview(sub);
    if (mode == IMAGE && photo_preview)
        printf("\n\n %s", tr(UI_PREVIEW));
    if (mode == TEXT && prefs.compact_browser)
        printf("\n L %s\n R %s", tr(UI_MARK), tr(UI_GOTO));
    if ((mode == TEXT || mode == IMAGE) && notice) {
        printf("\n\n ");
        print_notice();
    }
}

static MusicKeys music_keys_state;
static bool blank_music;

static void wake_list(void)
{
    if (blank_music) {
        setBrightness(3, 0);
        powerOn(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
        blank_music = false;
    }
    music_keys_state = (MusicKeys){0};
}

static void close_queue(void)
{
    wake_list();
    if (!prefs.compact_browser && !cover && mode == MUSIC)
        skin_draw(wall, false, -1);
    free(queue);
    queue = NULL;
    queue_count = queue_cursor = 0;
    selected_row = -2;
}

static bool is_song(int i)
{
    return (mixed && items[i].kind == VIDEO) ||
           (items[i].kind == MUSIC && !playlist_file(items[i].name));
}

static void browse_music(bool all)
{
    if (!queue) {
        queue = malloc(count * sizeof(*queue));
        if (!queue) {
            notice = tr(UI_FULL);
            return;
        }
    }
    queue_all = all;
    queue_count = 0;
    for (int i = 0; i < count; i++) {
        if (!all && !is_song(i))
            continue;
        if (i == cursor)
            queue_cursor = queue_count;
        queue[queue_count++] = i;
    }
    queue_dirty = true;
}

static bool dark;
static uint64_t idle_start;

static void wake_controls(void)
{
    if (dark) {
        powerOn(PM_BACKLIGHT_BOTTOM);
        setBrightness(2, 0);
        dark = false;
    }
    idle_start = 0;
}

static unsigned filter_idle(unsigned keys)
{
    if (!prefs.screen_timeout || (mode != MUSIC && mode != VIDEO) || queue || paused) {
        wake_controls();
        return keys;
    }
    if (keys || keysHeld()) {
        bool was_dark = dark;
        wake_controls();
        // A touch wakes the controls without also seeking or stopping.
        return was_dark ? keys & ~KEY_TOUCH : keys;
    }
    uint64_t now = systemCounterGetTicks();
    if (!idle_start)
        idle_start = now;
    if (!dark && now - idle_start >= (uint64_t)prefs.screen_timeout * (BUS_CLOCK / 64)) {
        setBrightness(2, -16);
        powerOff(PM_BACKLIGHT_BOTTOM);
        dark = true;
    }
    return keys;
}

static void stereo_meters(void)
{
    if (!prefs.meters || !queue || prefs.compact_browser || cover || tracks || midi_length() ||
        timed_text || blank_music)
        return;
    if (prefs.meters == 2) {
        for (unsigned c = 0; c < 2; c++) {
            int prior = 0;
            for (unsigned x = 0; x < 116; x++) {
                int current = paused ? 0 : audio_trace(c, x);
                for (int y = -5; y <= 5; y++) {
                    bool segment = (prior <= y && y <= current) || (current <= y && y <= prior);
                    uint16_t color = segment ? (c ? 0x83ff : 0xffe0) : 0x9084;
                    int at = (162 + 14 * (int)c - y) * 256 + 10 + x * 2;
                    wall[at] = wall[at + 1] = color;
                }
                prior = current;
            }
        }
        return;
    }
    for (int c = 0; c < 2; c++) {
        unsigned value = paused ? 0 : audio_peak(c);
        for (int j = 0; j < 29; j++) {
            unsigned ink = j * 1130u >= value ? 0x9ce7 : j < 21 ? 0xafe0 : j < 26 ? 0x83ff : 0x801f;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 6; x++)
                    wall[(158 + 14 * c + y) * 256 + 10 + 8 * j + x] = ink;
        }
    }
}

static unsigned gain_mode;
static void apply_gain(void) { live_mix.gain = gain_mode ? current.gain[gain_mode - 1] : 0; }
static bool mixer_open;
static unsigned mix_row;
static const char *profile_message;
static unsigned unlock;
static bool locked;
static unsigned scope_style;
static int follow = -1;
static void close_scope(void)
{
    spectrum.active = false;
    follow = -1;
    queue_dirty = true;
    selected_row = -2;
    consoleSelect(&bottom);
    consoleClear();
}
static void scope_panel(unsigned k, unsigned tick)
{
    if (k & KEY_B) {
        close_scope();
        draw();
        return;
    }
    if (k & KEY_START) {
        close_scope();
        locked = true;
        unlock = 0;
        return;
    }
    if (k & KEY_X)
        scope_style = (scope_style + 1) % 3;
    if (k & KEY_A)
        audio_pause();
    if (k & KEY_Y)
        follow = -1;
    int cue = captions_at(audio_milliseconds());
    if (timed_text && (k & (KEY_UP | KEY_DOWN))) {
        if (follow < 0)
            follow = cue < 0 ? 0 : cue;
        if ((k & KEY_DOWN) && caption_line(follow + 1))
            follow++;
        if ((k & KEY_UP) && follow > 0)
            follow--;
    }
    if (timed_text && (k & (KEY_LEFT | KEY_RIGHT)))
        captions_adjust(k & KEY_LEFT ? -100 : 100);
    if (!k && tick % 6)
        return;
    if (k || !tick) {
        dmaFillHalfWords(0x9041, sub, 256 * 192 * 2);
        header(&bottom, "Now playing");
        consoleSetCursor(&bottom, 1, 3);
        label(display_name(items[cursor].name), 28);
        consoleSetCursor(&bottom, 1, 19);
        printf("A Pause   X Style  B Back\n START Screen off   Hold START\n to unlock");
    }
    consoleSelect(&bottom);
    if (timed_text) {
        for (int j = -2; j <= 2; j++) {
            int line = (follow < 0 ? cue : follow) + j;
            const char *text = caption_line(line);
            consoleSetCursor(&bottom, 1, 5 + j + 2);
            printf("                              ");
            consoleSetCursor(&bottom, 1, 5 + j + 2);
            consoleSetColor(&bottom, !j ? CONSOLE_YELLOW : CONSOLE_WHITE);
            if (text)
                label(text, 28);
        }
        consoleSetColor(&bottom, CONSOLE_WHITE);
        consoleSetCursor(&bottom, 1, 10);
        printf("Y Follow  L/R pad %+d ms   ", captions_adjust(0));
    } else {
        consoleSetCursor(&bottom, 1, 6);
        printf("%02u:%02u / %02u:%02u   %s   ", audio_seconds() / 60, audio_seconds() % 60,
               audio_length() / 60, audio_length() % 60, paused ? "Paused" : "Play");
    }
    spectrum_update(&spectrum, paused);
    for (unsigned i = 0; i < BANDS; i++) {
        unsigned height = spectrum.heights[i];
        for (unsigned y = 0; y < 60; y++) {
            bool lit = scope_style == 1   ? y < height && y % 5 != 4
                       : scope_style == 2 ? (y > 30 - height / 2 && y < 30 + height / 2)
                                          : y < height;
            uint16_t color = lit ? RGB15(5 + i, 29 - y / 5, 30 - i) | 0x8000 : 0x9c83;
            if (scope_style != 2 && y + 1 == spectrum.peaks[i])
                color = 0xffff;
            for (unsigned j = 0; j < 12; j++)
                sub[(149 - y) * 256 + 10 + 15 * i + j] = color;
        }
    }
}

static void mixer_panel(unsigned k, unsigned tick)
{
    LiveMix *m = &live_mix;
    if (k)
        profile_message = NULL;
    if (k & KEY_Y) {
        bool running = !paused;
        if (running)
            audio_pause();
        profile_message = settings_save() ? "Saved" : "Save error";
        if (running)
            audio_pause();
    }
    const char *names[] = {"Low",  "Mid",      "High",       "Balance",
                           "Mono", "Map ABXY", "ReplayGain", "Pocket lock"};
    if (k & KEY_UP)
        mix_row = (mix_row + 7) % 8;
    if (k & KEY_DOWN)
        mix_row = (mix_row + 1) % 8;
    if (k & KEY_X) {
        *m = (LiveMix){.meter = true};
        prefs.music_buttons = 0;
        gain_mode = 0;
        planned_cursor = -1;
    }
    if (k & (KEY_LEFT | KEY_RIGHT | KEY_A)) {
        if (mix_row < 4) {
            int *p = mix_row == 3 ? &m->balance : &m->band[mix_row];
            *p += k & KEY_LEFT ? -1 : 1;
            if (*p > 8)
                *p = 8;
            if (*p < -8)
                *p = -8;
        } else if (mix_row == 4)
            m->mono = !m->mono;
        else if (mix_row == 5)
            prefs.music_buttons = (prefs.music_buttons + ((k & KEY_LEFT) ? 23 : 1)) % 24;
        else if (mix_row == 6) {
            gain_mode = (gain_mode + (k & KEY_LEFT ? 2 : 1)) % 3;
            if (gain_mode)
                audio_plan(NULL, -1);
            planned_cursor = -1;
            apply_gain();
        } else if (k & KEY_A) {
            locked = true;
            unlock = 0;
        }
    }
    if (locked || (k & KEY_B)) {
        mixer_open = m->meter = false;
        queue_dirty = true;
        selected_row = -2;
        draw();
        return;
    }
    if (!k && tick % 10)
        return;
    if (!tick) {
        dmaFillHalfWords(0x8000, sub, 256 * 192 * 2);
        header(&bottom, "Sound / live statistics");
    }
    consoleSelect(&bottom);
    consoleSetCursor(&bottom, 0, 2);
    int reserve = audio_reserve();
    if (reserve < 0)
        printf(" Read-ahead off");
    else
        printf(" Reserve %4d / 4096", reserve);
    printf("\n Refills %u   Late %u\n", timing.refills, timing.late);
    for (unsigned i = 0; i < 8; i++) {
        printf(" %c %-12s ", i == mix_row ? '>' : ' ', names[i]);
        if (i < 4)
            printf("%+d", i == 3 ? m->balance : m->band[i]);
        else if (i == 5)
            printf("%s", music_layout(prefs.music_buttons));
        else if (i == 6)
            printf("%-7s %s",
                   gain_mode == 1   ? "Track"
                   : gain_mode == 2 ? "Album"
                                    : "Off",
                   gain_mode && !m->gain ? "no tag" : "      ");
        else
            printf("%-3s", i == 7 ? "A" : m->mono ? "On" : "Off");
        putchar('\n');
    }
    for (int i = 0; i < 3; i++) {
        printf(" %-5s ", names[i]);
        unsigned n = m->peak[i] / 1400;
        if (n > 23)
            n = 23;
        for (unsigned j = 0; j < 23; j++)
            putchar(j < n ? '=' : ' ');
        putchar('\n');
        m->peak[i] = m->peak[i] * 3 / 4;
    }
    printf("\n Left/right Adjust\n X Reset  B Back  Y Save keys\n Hold START 1s to unlock\n %-18s",
           profile_message ? profile_message : "");
}

static void log_playback(bool done)
{
    if (!count || plugins.children || prefs.lock_folder || audio_error || tracks ||
        (!prefs.history && !active_mix && !live_order))
        return;
    char full[MEDIA_PATH];
    const char *name = items[cursor].name;
    if (!*playlist_name && !absolute_item(name, full))
        return;
    const char *path = strchr(*playlist_name ? name : full, '/');
    if (!path)
        return;
    unsigned sec = audio_seconds();
    if (active_mix || live_order)
        pocket_mark(&session, live_order ? session.index : mix_order[cursor], done ? 0 : sec);
    if (prefs.history)
        pocket_record(&session, path, sec, playing_length, done);
}
static void back(void)
{
    if (mode == MUSIC || mode == VIDEO) {
        log_playback(completed);
        if (live_order)
            active_mix = false;
        live_order = live_editor = false;
        completed = false;
    }
    spectrum.active = false;
    follow = -1;
    mixer_open = live_mix.meter = false;
    wake_list();
    wake_controls();
    if (queue)
        close_queue();
    if (mode == MUSIC) {
        planned_cursor = -1;
        folder_session = false;
        if (plugins.car_supply || prefs.lid_music)
            enableSleep();
        captions_close();
        timed_text = false;
        prefs.music = volume;
        skin_draw(wall, false, -1);
        cover = false;
    }
    if (mode == VIDEO) {
        selected_row = -2;
        subtitle_close();
        prefs.movie = volume;
    }
    if (mode == MUSIC || mode == VIDEO)
        audio_close();
    if ((mode == MUSIC || mode == VIDEO) && !pocket_store(&session))
        notice = problem(ISSUE_QUEUE);
    if (mode != FOLDER && prefs.history && count) {
        char cwd[MEDIA_PATH], path[MEDIA_PATH];
        const char *root = getcwd(cwd, sizeof cwd) ? strchr(cwd, '/') : NULL;
        if (root) {
            int n = *playlist_name ? snprintf(path, sizeof path, "%s", items[cursor].name)
                                   : snprintf(path, sizeof path, "%s%s%s", root,
                                              root[strlen(root) - 1] == '/' ? "" : "/", items[cursor].name);
            if (n < 0 || n >= (int)sizeof path || !history_add(path))
                notice = tr(UI_RECENT_ERROR);
        }
    }
    if (mode == TEXT) {
        reader_close();
        if (rescan) {
            char *original = strdup(items[cursor].name);
            scan(original);
            free(original);
            rescan = false;
        }
        skin_draw(wall, false, -1);
    }
    if (mode == IMAGE || mode == VIDEO) {
        if (mode == VIDEO)
            movie_close();
        else {
            browser_display(false);
            next_slide = 0;
            picture_close();
        }
        restore_top();
    }
    mode = FOLDER;
}

// True only when the user requests the built-in IPK viewer for this opening.
static bool confirm_app(const char *application, const char *media)
{
    skin_draw(sub, true, -1);
    selected_row = -2;
    header(&bottom, tr(UI_ASK_APP));
    printf("\n ");
    label(application, 89);
    if (media) {
        printf("\n\n ");
        label(media, 89);
    }
    const char *ext = media ? strrchr(media, '.') : NULL;
    bool ipk = ext && !strcasecmp(ext, ".ipk");
    if (ipk) {
        consoleSetCursor(&bottom, 3, 14);
        printf("X %s", tr(UI_NATIVE_IPK));
    }
    skin_confirm(sub);
    consoleSetCursor(&bottom, 4, 20);
    printf("A %s", tr(UI_RUN));
    consoleSetCursor(&bottom, 20, 20);
    printf("B %s", tr(UI_BACK_OUT));
    while (true) {
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown();
        if (k & (KEY_START | KEY_B))
            return false;
        if (ipk && (k & KEY_X))
            return true;
        if (k & KEY_TOUCH) {
            touchPosition touch;
            touchRead(&touch);
            int hit = skin_confirm_hit(touch.px, touch.py);
            if (!hit)
                continue;
            skin_confirm_press(sub, hit);
            int active = hit;
            while (keysHeld() & KEY_TOUCH) {
                swiWaitForVBlank();
                scanKeys();
                if (!(keysHeld() & KEY_TOUCH))
                    break;
                touchRead(&touch);
                int next = skin_confirm_hit(touch.px, touch.py) == hit ? hit : 0;
                if (next != active)
                    skin_confirm_press(sub, active = next);
            }
            skin_confirm(sub);
            if (active < 0)
                return false;
            if (active > 0)
                k = KEY_A;
        }
        if (k & KEY_A) {
            notice = handoff(application, media);
            return false;
        }
    }
}
static bool absolute_item(const char *name, char path[MEDIA_PATH])
{
    char folder[MEDIA_PATH];
    if (!getcwd(folder, sizeof folder))
        return false;
    int n = snprintf(path, MEDIA_PATH, "%s%s%s", folder,
                     folder[strlen(folder) - 1] == '/' ? "" : "/", name);
    return n > 0 && n < MEDIA_PATH;
}
static bool launch_app(const char *path, const char *media)
{
    char app[MEDIA_PATH], cwd[MEDIA_PATH];
    if (!getcwd(cwd, sizeof cwd) || !strchr(cwd, '/')) {
        notice = "Storage unavailable";
        return false;
    }
    *strchr(cwd, '/') = 0;
    int n = snprintf(app, sizeof app, "%s%s", cwd, path);
    if (n <= 0 || n >= MEDIA_PATH) {
        notice = tr(UI_BAD_PATH);
        return false;
    }
    return confirm_app(app, media);
}
static void accessory_list(void)
{
    selected_row = -2;
    int current = 0, total = 0;
    while (accessory(total))
        total++;
    skin_panel(wall, APP_TOP);
    for (;;) {
        header(&top, tr(UI_APPS));
        if (total) {
            printf(" %d / %d\n\n ", current + 1, total);
            label(strrchr(accessory(current), '/') + 1, 90);
            printf("\n\n ");
            label(accessory(current), 185);
        }
        skin_panel(sub, APP_WALL);
        header(&bottom, tr(UI_APPS));
        if (!total) {
            BG_PALETTE_SUB[16 + 15] = skin_ink(INK_APP_EMPTY, false);
            consoleSetColor(&bottom, 1);
            printf(" %s", tr(UI_NONE));
        }
        int start = current / 4 * 4;
        for (int row = 0; row < 4 && start + row < total; row++) {
            int i = start + row;
            bool light = skin_app_row(sub, row, i == current);
            const char *name = strrchr(accessory(i), '/') + 1;
            consoleSetCursor(&bottom, 2, 4 + row * 4 + (row >= 2));
            uint16_t ink = skin_ink(INK_APP, light);
            BG_PALETTE_SUB[(row + 1) * 16 + 15] = ink;
            consoleSetColor(&bottom, row + 1);
            putchar(i == current ? '>' : ' ');
            if (!label_bitmap(sub, 32, 35 + row * 34, 12, 1, ink, name))
                label(name, 26);
        }
        consoleSetColor(&bottom, CONSOLE_WHITE);
        consoleSetCursor(&bottom, 1, 21);
        printf("A %s  B %s", tr(UI_RUN), tr(UI_BACK));
        if (total > 4)
            printf("\n < L   %d/%d   R >", start / 4 + 1, (total + 3) / 4);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!k);
        if (k & (KEY_B | KEY_SELECT))
            return;
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            if (p.py >= 176 && total > 4)
                k = p.px < 128 ? KEY_L : KEY_R;
            else if (p.py < 24 || p.py >= 160)
                return;
            else {
                int i = start + (p.py - 24) / 34;
                if (i >= total)
                    continue;
                if (current != i) {
                    current = i;
                    continue;
                }
                k = KEY_A;
            }
        }
        if ((k & KEY_UP) && current)
            current--;
        if ((k & KEY_DOWN) && current + 1 < total)
            current++;
        if ((k & (KEY_L | KEY_LEFT)) && start)
            current = start - 4;
        if ((k & (KEY_R | KEY_RIGHT)) && start + 4 < total)
            current = start + 4;
        if (k & KEY_A && total) {
            launch_app(accessory(current), NULL);
            return;
        }
    }
}
static void accessories(void)
{
    accessory_list();
    skin_draw(wall, false, -1);
}

static void open_item_at(unsigned image_zoom)
{
    if (!count)
        return;
    Entry item = items[cursor];
    if (item.kind == MUSIC && playlist_file(item.name)) {
        open_playlist(item.name);
        return;
    }
    if (item.kind == FOLDER) {
        if (folder_locked())
            return;
        if (chdir(item.name))
            notice = tr(UI_BAD_DIR);
        else
            scan(NULL);
        return;
    }
    if (item.kind == EXTERNAL) {
        char data[MEDIA_PATH];
        const char *app = handler_for(item.name);
        if (!app || !absolute_item(item.name, data)) {
            notice = tr(UI_MISSING);
            return;
        }
        if (!launch_app(app, data))
            return;
        item.kind = IMAGE;
    }
    if (item.kind == APP) {
        char path[MEDIA_PATH];
        if (!absolute_item(item.name, path))
            notice = tr(UI_BAD_PATH);
        else
            confirm_app(path, NULL);
        return;
    }
    if (item.kind == SKIN) {
        if (!skin_load(item.name)) {
            notice = tr(UI_BAD_SKIN);
            return;
        }
        restore_top();
        selected_row = -2;
        update_rows();
        char cwd[1024];
        const char *root = getcwd(cwd, sizeof(cwd)) ? strchr(cwd, '/') : NULL;
        int length = root ? snprintf(prefs.skin, sizeof(prefs.skin), "%s%s%s", root,
                                     root[strlen(root) - 1] == '/' ? "" : "/", item.name)
                          : -1;
        if (length < 0 || (size_t)length >= sizeof(prefs.skin)) {
            prefs.skin[0] = 0;
            notice = tr(UI_BAD_PATH);
        } else
            notice = tr(UI_APPLIED);
        return;
    }
    volume = item.kind == VIDEO ? prefs.movie : prefs.music;
    if (item.kind == VIDEO) {
        if (!movie_open(item.name)) {
            restore_top();
            notice = problem(movie_issue);
            return;
        }
        subtitles = subtitle_open(item.name);
        video_delay = subtitle_delay = video_message_frames = 0;
        if (!audio_open(item.name)) {
            subtitle_close();
            movie_close();
            restore_top();
            notice = audio_error;
            return;
        }
    }
    if (item.kind == MUSIC) {
        skin_draw(wall, false, -1);
        bool mp4 = aac_file(strrchr(item.name, '.'));
        if (mp4)
            current = (TrackInfo){0};
        cover = !mp4 && art_show(item.name, wall, &current, !prefs.hide_covers);
        apply_gain();
        if (!audio_music_open(item.name, restoring)) {
            if (cover)
                skin_draw(wall, false, -1);
            cover = false;
            notice = audio_error;
            return;
        }
        if (cue_count && (unsigned)cursor < cue_count && cue_start[cursor]) {
            if (cue_start[cursor] >= audio_length()) {
                audio_close();
                notice = tr(UI_BAD_SEEK);
                return;
            }
            audio_seek(cue_start[cursor]);
        }
        MovieSample sample;
        if (mp4 && !restoring && (!*playlist_name || mixed) &&
            strcasecmp(strrchr(item.name, '.'), ".m4a") && aac_picture(0, &sample) &&
            movie_open(item.name)) {
            item.kind = VIDEO;
            subtitles = subtitle_open(item.name);
            video_delay = subtitle_delay = video_message_frames = 0;
            audio_volume((int)prefs.movie - (int)volume);
        } else {
            if (mp4)
                cover = art_show(item.name, wall, &current, !prefs.hide_covers);
            if (!prefs.compact_browser && !cover && !tracks && !midi_length())
                timed_text = captions_open(item.name);
        }
    }
    if (item.kind == IMAGE && !picture_open(item.name, image_zoom)) {
        notice = problem(picture_issue);
        return;
    }
    if (item.kind == IMAGE && picture_index)
        notice = skipped_page(0);
    if (item.kind == TEXT && !reader_open(item.name)) {
        notice = problem(reader_issue);
        return;
    }
    heap_sample();
    loop_start = loop_end = -1;
    chapter_stop = 0;
    mode = item.kind;
    if (mode == VIDEO)
        selected_row = -2;
    if (mode == MUSIC || mode == VIDEO)
        playing_length = audio_length();
    if (active_mix && (mode == MUSIC || mode == VIDEO))
        folder_session = true;
    if (mode == MUSIC && (plugins.car_supply || prefs.lid_music))
        disableSleep();
    if (mode == MUSIC && (plugins.folder_player ||
        (!plugins.player_choice && !prefs.compact_browser && !cover && !tracks && !midi_length())))
        browse_music(true);
    if (mode == TEXT && plugins.edit_text && !plugins.children) {
        consoleSelect(&top);
        skin_draw(wall, false, -1);
        notice = edit_copy(item.name, &rescan, wall);
        restore_bottom();
    }
    if (mode == IMAGE) {
        last_zoom = zoom = image_zoom;
        image_number = image_total = 0;
        for (int i = 0; i < count; i++)
            if (items[i].kind == IMAGE) {
                image_total++;
                if (i <= cursor)
                    image_number++;
            }
        slide_reset();
    }
    page = 0;
}

static void open_item(void)
{
    open_item_at(prefs.keep_zoom ? last_zoom : 0);
}

static void queue_input(unsigned k)
{
    if (k & KEY_X) {
        browse_music(!queue_all);
        return;
    }
    if (k & (KEY_B | KEY_Y)) {
        close_queue();
        if (!prefs.compact_browser && (k & KEY_B))
            back();
        return;
    }
    if (k & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        if (touch.py < list_origin()) {
            close_queue();
            return;
        }
        if (touch.px >= 242 && (queue_count > rows || !prefs.compact_browser)) {
            queue_cursor = touch_scroll(queue_cursor, queue_count, touch.py);
            queue_dirty = true;
            return;
        }
        int index = touch_index(touch.py, queue_cursor, queue_count, queue_y);
        if (index < 0)
            return;
        if (index == queue_cursor)
            k = KEY_A;
        else
            queue_cursor = index;
    }
    if (k & KEY_A) {
        int index = queue[queue_cursor];
        if (index == cursor && !prefs.compact_browser) {
            audio_pause();
            return;
        }
        close_queue();
        if (index != cursor) {
            bool all = queue_all, ordered = folder_session;
            back();
            cursor = index;
            open_item();
            folder_session = ordered && (mode == MUSIC || (mixed && mode == VIDEO));
            if (mode == MUSIC && !queue)
                browse_music(all);
        }
        return;
    }
    if (k & KEY_DOWN)
        queue_cursor++;
    if (k & KEY_UP)
        queue_cursor--;
    if (k & (KEY_L | KEY_LEFT))
        queue_cursor -= rows;
    if (k & (KEY_R | KEY_RIGHT))
        queue_cursor += rows;
    if (queue_cursor < 0)
        queue_cursor = 0;
    if (queue_cursor >= queue_count)
        queue_cursor = queue_count - 1;
    queue_dirty = true;
}

static unsigned planned_order;
static void plan_music(void)
{
    if (live_order || chapter_stop || gain_mode || cue_count || loop_start >= 0 || !prefs.gapless ||
        !count || (planned_cursor == cursor && planned_order == play_order()))
        return;
    planned_cursor = cursor;
    planned_order = play_order();
    const char *ext = strrchr(items[cursor].name, '.');
    if (!ext || (!pcm_extension(ext) && strcasecmp(ext, ".mp3") && strcasecmp(ext, ".flac") &&
                 strcasecmp(ext, ".opus") && strcasecmp(ext, ".ogg")))
        return;
    int next = planned_order == SHUFFLE
                   ? -1
                   : next_song(cursor, count, 1, planned_order, false, 0, is_song);
    const char *suffix = next < 0 ? NULL : strrchr(items[next].name, '.');
    audio_plan(suffix && !strcasecmp(suffix, ext) ? items[next].name : NULL, next);
}

static void joined_song(int next)
{
    loop_start = loop_end = -1;
    if (next < 0 || next >= count)
        return;
    log_playback(true);
    playing_length = audio_length();
    cursor = next;
    planned_cursor = -1;
    memset(&current, 0, sizeof current);
    skin_draw(wall, false, -1);
    cover = art_show(items[cursor].name, wall, &current, !prefs.hide_covers);
    apply_gain();
    captions_close();
    timed_text = (spectrum.active || (!cover && !prefs.compact_browser)) &&
                 captions_open(items[cursor].name);
    follow = -1;
    if (queue)
        browse_music(queue_all);
    draw();
    if (live_editor) {
        live_editor = false;
        queue_dirty = true;
        draw();
    }
    if (spectrum.active)
        scope_panel(0, 0);
}

// Edit the persistent queue independently of the browser list. Leave its
// allocation and cursor alone until the current decoder finishes.
static void play_mix(unsigned row, bool resume);
static void live_close(void)
{
    live_editor = false;
    queue_dirty = true;
    selected_row = -2;
    music_keys_state = (MusicKeys){0};
    consoleSelect(&bottom);
    consoleClear();
}
static void live_queue_input(unsigned keys, unsigned tick)
{
    static unsigned row;
    static const char *message;
    if (!tick) {
        row = session.index;
        message = NULL;
    }
    Mix *q = &session.queue;
    if (keys & KEY_B) {
        live_close();
        draw();
        return;
    }
    if (keys) {
        message = NULL;
        if (keys & KEY_A)
            audio_pause();
        if (q->count) {
            if (keys & KEY_UP)
                row = row ? row - 1 : q->count - 1;
            if (keys & KEY_DOWN)
                row = (row + 1) % q->count;
            if (keys & (KEY_LEFT | KEY_RIGHT | KEY_X)) {
                if (!live_order)
                    message = "Use R+A or R+B on a song";
                else if (row <= session.index)
                    message = "Choose an upcoming track";
                else if (keys & KEY_X) {
                    pocket_remove(&session, row);
                    if (row >= q->count)
                        row--;
                } else {
                    unsigned to = (keys & KEY_LEFT) ? row - 1 : row + 1;
                    if (to > session.index && to < q->count) {
                        pocket_move(&session, row, to);
                        row = to;
                    }
                }
            }
        }
        if (keys & KEY_Y) {
            if (!paused)
                message = "Pause before saving";
            else {
                if (live_order)
                    pocket_mark(&session, session.index, audio_seconds());
                message = pocket_store(&session) ? "Saved" : issue_text(ISSUE_QUEUE, prefs.language);
            }
        }
    }
    if (!keys && tick % 30)
        return;
    // Refresh the top screen without repainting the underlying browser.
    queue_dirty = false;
    draw();
    if (!tick || keys) {
        dmaFillHalfWords(0x9041, sub, 256 * 192 * 2);
        header(&bottom, "Up next");
        for (unsigned i = row / 6 * 6; i < q->count && i < row / 6 * 6 + 6; i++) {
            unsigned y = 4 + i % 6 * 2;
            if (i == row)
                control_box(4, y * 8 - 3, 248, 14, 0x94e2);
            consoleSetCursor(&bottom, 1, y);
            consoleSetColor(&bottom, i == row ? CONSOLE_LIGHT_CYAN : CONSOLE_WHITE);
            printf("%c ", (live_order || active_mix) && i == session.index ? '*' : ' ');
            label(display_name(q->path[i]), 27);
        }
        consoleSetColor(&bottom, CONSOLE_WHITE);
        if (!q->count) {
            consoleSetCursor(&bottom, 1, 6);
            printf("Empty. Back to list with B.\n R+A Play next   R+B Append");
        }
        consoleSetCursor(&bottom, 1, 16);
        if (message)
            label(message, 29);
        else if (q->count)
            printf("%u of %u", row + 1, q->count);
        consoleSetCursor(&bottom, 1, 18);
        printf("A Pause   B Back\n Left/right Move   X Remove\n Y Save when paused");
    }
    consoleSelect(&bottom);
    consoleSetCursor(&bottom, 1, 2);
    printf("%-7s %u:%02u  ", paused ? "Paused" : "Playing", audio_seconds() / 60,
           audio_seconds() % 60);
}
static bool enqueue_selection(bool next)
{
    int chosen = queue[queue_cursor];
    if (!is_song(chosen) || cue_count || tracks || !is_song(cursor))
        return false;
    char cwd[MEDIA_PATH];
    if (!getcwd(cwd, sizeof cwd))
        return false;
    int index = live_order ? (int)session.index : active_mix ? (int)mix_order[cursor] : -1;
    if (!pocket_enqueue_live(&session, cwd, items[cursor].name, index, items[chosen].name, next))
        return false;
    audio_plan(NULL, -1);
    planned_cursor = -1;
    folder_session = live_order = true;
    return true;
}

static void skip(int step, bool manual)
{
    if (live_order) {
        if (!step)
            return;
        int index = (int)session.index + step;
        // The queue can contain missing tracks from another card layout.
        while (index >= 0 && (unsigned)index < session.queue.count) {
            struct stat st;
            const char *path = session.queue.path[index];
            enum Kind type = kind(path);
            if ((type == MUSIC || type == VIDEO) && !playlist_file(path) && !stat(path, &st) &&
                S_ISREG(st.st_mode) && st.st_size > 0)
                break;
            index += step;
        }
        if (index >= 0 && (unsigned)index < session.queue.count) {
            back();
            play_mix(index, false);
        } else if (!manual)
            back();
        return;
    }

    if (!manual && play_order() == REPEAT_ONE && tracks && game_step(0)) {
        completed = false;
        return;
    }
    if ((manual || play_order() != SHUFFLE) && game_step(step)) {
        completed = false;
        return;
    }
    int next =
        next_song(cursor, count, step, manual && plugins.manual_order ? IN_ORDER : play_order(),
                  manual, (unsigned)systemCounterGetTicks(), is_song);
    if (next >= 0) {
        bool ordered = folder_session;
        back();
        cursor = next;
        open_item();
        folder_session = ordered && (mode == MUSIC || (mixed && mode == VIDEO));
    } else if (!manual)
        back();
}

static void music_list_input(unsigned k)
{
    const unsigned shoulders = KEY_L | KEY_R;
    unsigned held = keysHeld(), side = held & shoulders;
    bool chord = (k | held) & ~shoulders;
    int step = 0;
    enum MusicAction action = music_keys(&music_keys_state, systemCounterGetTicks() * 1000 / (BUS_CLOCK / 64),
                                        k & KEY_L ? -1 : k & KEY_R ? 1 : 0,
                                        side == KEY_L ? -1 : side == KEY_R ? 1 : 0,
                                        chord || side == shoulders, &step);
    bool both = side == shoulders && (k & shoulders);
    // A held arrow should only repeat when navigating the list.
    if (side)
        k &= keysDown();
    k &= ~shoulders;
    if (both) {
        action = MUSIC_PAUSE;
    } else if (side == KEY_L && k) {
        if (k & (KEY_A | KEY_RIGHT | KEY_B)) {
            step = k & KEY_B ? -1 : 1;
            action = MUSIC_TRACK;
        } else if (k & KEY_UP)
            action = MUSIC_PAUSE;
        else if (k & KEY_DOWN)
            change_order();
        else if (k & KEY_LEFT)
            close_queue();
        else
            return;
    } else if (side == KEY_R && k) {
        if (timed_text && (k & (KEY_X | KEY_Y)))
            captions_adjust(k & KEY_X ? 100 : -100);
        else if (k & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) {
            unsigned percent = k & (KEY_UP | KEY_DOWN) ? 5 : 1;
            int seconds = ((uint64_t)audio_length() * percent + 99) / 100;
            audio_seek(k & (KEY_LEFT | KEY_UP) ? -seconds : seconds);
        } else
            return;
    } else if (k)
        queue_input(k);
    else if (action == MUSIC_NONE)
        return;

    switch (action) {
    case MUSIC_PAGE:
        queue_input(step < 0 ? KEY_LEFT : KEY_RIGHT);
        break;
    case MUSIC_TRACK: {
        bool all = queue_all;
        skip(step, true);
        if (mode == MUSIC && (!queue || all != queue_all))
            browse_music(all);
        break;
    }
    case MUSIC_SEEK:
        audio_seek(step * 5);
        break;
    case MUSIC_PAUSE:
        audio_pause();
        break;
    case MUSIC_BLANK:
        blank_music = true;
        setBrightness(3, -16);
        powerOff(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
        return;
    case MUSIC_NONE:
        break;
    }
    draw();
}

static void calendar_view(const struct tm *now, int delta, unsigned style, bool automatic)
{
    int month_id = (now->tm_year + 1900) * 12 + now->tm_mon + delta;
    int year = month_id / 12, month = month_id % 12 + 1;
    int first = calendar_start(year, month);
    skin_draw(sub, true, -1);
    header(&bottom, tr(UI_CLOCK));
    consoleSetCursor(&bottom, 2, 2);
    printf("<      %04d / %02d        >", year, month);
    consoleSetCursor(&bottom, 2, 4);
    printf("%s", tr(UI_WEEK));
    for (int day = 1; day <= calendar_days(year, month); day++) {
        int index = first + day - 1;
        bool today = !delta && day == now->tm_mday;
        consoleSetColor(&bottom, today ? CONSOLE_YELLOW : CONSOLE_WHITE);
        consoleSetCursor(&bottom, 1 + 4 * (index % 7), 6 + 2 * (index / 7));
        printf(today ? "[%02d]" : " %02d ", day);
    }
    consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
    consoleSetCursor(&bottom, 1, 19);
    if (automatic) {
        printf("A / B  %s", tr(UI_BACK));
        return;
    }
    printf("L/R %s  %u/3", tr(UI_CLOCK), style + 1);
    consoleSetCursor(&bottom, 1, 21);
    printf("A %s    B %s", tr(UI_TODAY), tr(UI_BACK));
}
static bool standby_clock(bool automatic, uint64_t since)
{
    unsigned style = prefs.clock_style;
    browser_display(false);
    int last = -1, delta = 0;
    unsigned ticks = 0;
    for (;;) {
        if (ticks++ % 60 == 0) {
            time_t now = time(NULL);
            struct tm *local = localtime(&now);
            if (!local)
                break;
            int minute = local->tm_hour * 60 + local->tm_min;
            if (minute != last) {
                last = minute;
                consoleSelect(&top);
                consoleClear();
                if (!skin_clock_display(wall, local->tm_hour, local->tm_min, style,
                                        prefs.clock_background, prefs.clock_twelve)) {
                    skin_draw(wall, prefs.clock_background == 2, -1);
                    consoleSetColor(&top, CONSOLE_WHITE);
                    consoleSetCursor(&top, prefs.clock_twelve ? 12 : 13, 11);
                    printf("%02u:%02d%s", clock_hour(local->tm_hour, prefs.clock_twelve),
                           local->tm_min, prefs.clock_twelve ? (local->tm_hour < 12 ? " AM" : " PM") : "");
                }
                calendar_view(local, delta, style, automatic);
            }
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned key = keysDown();
        if (automatic) {
            if (key || keysHeld()) {
                do {
                    swiWaitForVBlank();
                    scanKeys();
                } while (keysHeld());
                break;
            }
            if (browser_expired(&since, systemCounterGetTicks(), BUS_CLOCK / 64,
                                plugins.idle_seconds, false))
                return false;
            continue;
        }
        if (key & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            if (p.py >= 12 && p.py < 32)
                key = p.px < 128 ? KEY_LEFT : KEY_RIGHT;
            else if (p.py >= 144 && p.py < 164)
                key = p.px < 128 ? KEY_L : KEY_R;
            else if (p.py >= 164 && p.px < 128)
                key = KEY_A;
            else
                key = KEY_B;
        }
        if (!key)
            continue;
        if (key & (KEY_L | KEY_R))
            style = (style + (key & KEY_L ? 2 : 1)) % 3;
        else if (key & KEY_A)
            delta = 0;
        else if (key & KEY_LEFT) {
            if (delta > -1200)
                delta--;
        } else if (key & KEY_RIGHT) {
            if (delta < 1200)
                delta++;
        } else
            break;
        ticks = 0;
        last = -1;
    }
    if (!automatic)
        prefs.clock_style = style;
    selected_row = -2;
    skin_draw(wall, false, -1);
    return true;
}

static unsigned swipe(unsigned keys)
{
    static bool active, moved, locating;
    static int x, y, last_x, last_y;
    static enum PhotoAction corner;
    // A shoulder tap changes pages on release. Holding it while dragging
    // uses the top overview without changing pages underneath the pen.
    static unsigned shoulder;
    if (mode == IMAGE && !prefs.compact_browser) {
        unsigned pressed = keys & (KEY_L | KEY_R);
        if (pressed) {
            shoulder = pressed == (KEY_L | KEY_R) ? 0 : pressed;
            keys &= ~(KEY_L | KEY_R);
        }
        if (keys || (keysHeld() & KEY_TOUCH))
            shoulder = 0;
        else if (shoulder && !(keysHeld() & shoulder)) {
            keys = shoulder;
            shoulder = 0;
        }
    } else
        shoulder = 0;
    if ((mode != IMAGE && mode != TEXT) || (keys & ~KEY_TOUCH)) {
        active = false;
        return keys;
    }
    if (keysHeld() & KEY_TOUCH) {
        touchPosition pos;
        touchRead(&pos);
        if (keys & KEY_TOUCH) {
            x = last_x = pos.px;
            y = last_y = pos.py;
            active = true;
            moved = false;
            corner = mode == IMAGE && !prefs.compact_browser && !prefs.hide_photo_controls &&
                             !(keysHeld() & (KEY_L | KEY_R))
                         ? photo_corner(x, y)
                         : PHOTO_NONE;
            locating = !corner && mode == IMAGE && zoom &&
                       (prefs.compact_browser || (keysHeld() & (KEY_L | KEY_R))) &&
                       picture_locate(zoom, x, y, true);
            if (locating)
                image_overview();
        }
        if (active && !moved && (abs(pos.px - x) > 6 || abs(pos.py - y) > 6)) {
            moved = true;
            // Include the initial movement that distinguished a drag from a tap.
            if (!locating) {
                last_x = x;
                last_y = y;
            }
        }
        if (active && !corner && (moved || locating) && zoom && mode == IMAGE &&
            (last_x != pos.px || last_y != pos.py)) {
            if (locating)
                picture_locate(zoom, pos.px, pos.py, false);
            else {
                int speed = prefs.fast_drag ? 2 : 1;
                picture_draw(zoom, (last_x - pos.px) * speed, (last_y - pos.py) * speed);
            }
            image_overview();
        }
        last_x = pos.px;
        last_y = pos.py;
        return 0;
    }
    if (!active)
        return keys;
    active = false;
    if (mode == IMAGE && corner) {
        if (photo_corner(last_x, last_y) != corner)
            return 0;
        if (corner == PHOTO_PREV)
            return KEY_L;
        if (corner == PHOTO_NEXT)
            return KEY_R;
        if (corner == PHOTO_SETTINGS)
            return plugins.children ? 0 : KEY_SELECT;
        unsigned next = photo_next_zoom(zoom);
        return next == 50 ? KEY_Y : next == 200 ? KEY_X : KEY_A;
    }
    if (mode == IMAGE)
        return moved || locating ? 0 : KEY_A;
    int dx = last_x - x, dy = last_y - y;
    if (!moved)
        return x < 128 ? KEY_LEFT : KEY_RIGHT;
    int delta = abs(dx) > abs(dy) ? dx : dy;
    return abs(delta) < 16 ? 0 : delta < 0 ? KEY_RIGHT : KEY_LEFT;
}

static void launch_path(const char *path);
static void recents(bool startup)
{
    static History history;
    int current = 0;
    history.count = 0;
    bool ok = !prefs.history || history_read(&history), confirm = false, dirty = true;
    if (startup && (!ok || !history.count))
        return;
    browser_display(false);
    selected_row = -2;
    for (;;) {
        if (dirty) {
            skin_draw(sub, true, -1);
            header(&bottom, tr(UI_RECENT));
            consoleSetCursor(&bottom, 1, 2);
            printf("X %s  %s", tr(UI_RECENT), tr(prefs.history ? UI_ON : UI_OFF));
            if (!ok)
                printf("\n %s", tr(UI_RECENT_ERROR));
            else if (!history.count || !prefs.history)
                printf("\n %s", tr(UI_NONE));
            else
                for (unsigned i = 0; i < history.count; i++) {
                    consoleSetCursor(&bottom, 1, 4 + i * 2);
                    consoleSetColor(&bottom, (int)i == current ? CONSOLE_YELLOW : CONSOLE_WHITE);
                    const char *name = strrchr(history.files[i], '/') + 1;
                    uint16_t ink = (int)i == current ? 0x83ff : 0xffff;
                    if (!label_bitmap(sub, 8, 32 + 16 * i, 12, 1, ink, name))
                        label(name, 29);
                }
            consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
            consoleSetCursor(&bottom, 1, 20);
            printf("Y %s   B %s", tr(UI_CLEAR), tr(UI_BACK));
            if (confirm)
                printf("\n Y %s?", tr(UI_CLEAR));
            dirty = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (!k)
            continue;
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            if (p.py < 32)
                k = KEY_X;
            else if (p.py >= 156)
                k = p.px < 128 ? KEY_Y : KEY_B;
            else {
                int i = (p.py - 32) / 16;
                if (i >= (int)history.count)
                    continue;
                current = i;
                k = KEY_A;
            }
        }
        if (k & KEY_B)
            return;
        dirty = true;
        if (k & KEY_Y) {
            if (!confirm) {
                confirm = true;
                continue;
            }
            ok = history_clear() && history_read(&history);
            while (session.count)
                pocket_forget(&session, session.count - 1);
            if (!pocket_store(&session))
                ok = false;
            current = 0;
        }
        confirm = false;
        if (k & KEY_X) {
            prefs.history = !prefs.history;
            if (!settings_save()) {
                prefs.history = !prefs.history;
                notice = tr(UI_RECENT_ERROR);
                return;
            }
            current = 0;
            history.count = 0;
            ok = !prefs.history || history_read(&history);
        }
        if (!prefs.history || !ok || !history.count)
            continue;
        if ((k & KEY_UP) && current > 0)
            current--;
        if ((k & KEY_DOWN) && current + 1 < (int)history.count)
            current++;
        if (k & KEY_A) {
            const char *path = history.files[current];
            enum Kind type = kind(path);
            if (type == MUSIC || type == VIDEO || type == TEXT || type == IMAGE)
                launch_path(path);
            else
                notice = tr(UI_RECENT_ERROR);
            return;
        }
    }
}

static bool choose_encoding(void);

// Open the relevant controls before playback. Do not start the editor or
// apply a new volume when the user backs out of the long-press menu.
static void held_item(void)
{
    enum Kind kind = items[cursor].kind;
    selected_row = -2;
    if (kind == TEXT) {
        if (!reader_open(items[cursor].name)) {
            notice = problem(reader_issue);
            return;
        }
        if (!choose_encoding()) {
            reader_close();
            return;
        }
        mode = TEXT;
        return;
    }
    const char *choices[] = {tr(UI_ZOOM), "50%", "100%", "200%"};
    int n = 4, choice = 0;
    if (kind == VIDEO) {
        choices[0] = tr(UI_PLAY);
        choices[1] = tr(UI_PAUSED);
        n = 2;
    }
    skin_draw(sub, true, -1);
    for (;;) {
        header(&bottom, tr(kind == VIDEO ? UI_FILE_VIDEO : UI_FILE_IMAGE));
        for (int i=0; i<n; i++) {
            consoleSetCursor(&bottom, 1, 4 + i * 4);
            consoleSetColor(&bottom, choice == i ? CONSOLE_YELLOW : CONSOLE_WHITE);
            printf("%c %s", choice == i ? '>' : ' ', choices[i]);
        }
        consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
        consoleSetCursor(&bottom, 1, 21);
        printf("A %s   B %s", tr(UI_RUN), tr(UI_BACK));
        unsigned key;
        do {
            swiWaitForVBlank();
            scanKeys();
            key = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!key);
        if (key & (KEY_B | KEY_START))
            return;
        if (key & KEY_TOUCH) {
            touchPosition pos;
            touchRead(&pos);
            if (pos.py >= 152) {
                if (pos.px >= 112)
                    return;
                break;
            }
            int row = ((int)pos.py - 20) / 32;
            if (pos.py < 20 || row >= n)
                continue;
            choice = row;
            key = KEY_A;
        }
        if (key & KEY_UP)
            choice = (choice+n-1)%n;
        if (key & KEY_DOWN)
            choice = (choice+1)%n;
        if (key & KEY_A)
            break;
    }
    open_item_at((unsigned[]){0, 50, 100, 200}[choice]);
    if (mode == VIDEO && choice && !paused)
        audio_pause();
}

static bool pen(unsigned keys)
{
    static unsigned hold;
    static int candidate;
    static bool active, drag, scrolling;
    static int x, y, last, previous, velocity;
    if (mode != FOLDER || (keys & ~KEY_TOUCH)) {
        skin_press(-1);
        active = false;
        return false;
    }
    if (keysHeld() & KEY_TOUCH) {
        touchPosition p;
        touchRead(&p);
        if (!active) {
            if (!(keys & KEY_TOUCH))
                return false;
            x = p.px;
            previous = y = last = p.py;
            velocity = 0;
            hold = 0;
            candidate = -1;
            if (y >= list_origin() && !plugins.children) {
                int index = touch_index(y, cursor, count, scroll_y);
                if (index >= 0 &&
                    (items[index].kind == TEXT || items[index].kind == IMAGE || items[index].kind == VIDEO))
                    candidate = index;
            }
            active = true;
            scrolling = x >= 242 && y >= list_origin() && (count > rows || (!prefs.compact_browser && count));
            drag = scrolling;
            if (scrolling) {
                skin_press(y);
                cursor = touch_scroll(cursor, count, y);
                return true;
            }
            return false;
        }
        if (scrolling) {
            if (y < list_origin() + 14 || y >= 178)
                return false;
            int target = touch_scroll(cursor, count,
                                       p.py < list_origin() + 14 ? list_origin() + 14
                                       : p.py > 177 ? 177
                                                    : p.py);
            if (target == cursor)
                return false;
            cursor = target;
            return true;
        }
        int dy = previous - p.py;
        previous = p.py;
        if (dy > 32)
            dy = 32;
        if (dy < -32)
            dy = -32;
        velocity = (velocity + dy * 8) / 2;
        if (abs(p.py - y) > 5 || abs(p.px - x) > 5)
            drag = true;
        if (!drag && candidate >= 0 && hold < 40) {
            if (!(++hold % 5)) {
                draw();
                skin_hold(sub, x, y, hold / 5 - 1);
            }
        }
        if (drag && hold) {
            hold = 0;
            draw();
        }
        if (!drag || !count || y < list_origin() || y >= 192)
            return false;
        int height = list_pitch(rows);
        int steps = (last - p.py) / height;
        if (!steps)
            return false;
        last -= steps * height;
        int old = cursor;
        cursor += steps;
        if (cursor < 0)
            cursor = 0;
        if (cursor >= count)
            cursor = count - 1;
        return old != cursor;
    }
    if (!active)
        return false;
    active = false;
    if (scrolling) {
        skin_press(-1);
        return true;
    }
    if (drag) {
        if (y >= list_origin() && count && abs(velocity) >= 40)
            motion = (Flick){velocity, 0};
        return false;
    }
    if ((prefs.compact_browser || !count) && y < 16 && x < 112 && !plugins.children) {
        recents(false);
        return true;
    }
    if ((prefs.compact_browser || !count) && y < 16 && x >= 112 && x < 168) {
        standby_clock(false, 0);
        return true;
    }
    if ((prefs.compact_browser || !count) && y < 16 && !plugins.children && x >= 168 && skin_rows(false) && skin_rows(true)) {
        large = !large;
        prefs.double_rows = large;
        update_rows();
        return true;
    }
    if (y >= 16 && y < list_origin() && !plugins.children) {
        accessories();
        return true;
    }
    if (y < list_origin())
        return false;
    if (!count && ((scan_failed && y >= 48 && y < 72) ||
                   (hidden_count && y >= 96 && y < 112)))
        return recover_folder();
    int index = touch_index(y, cursor, count, scroll_y);
    if (index < 0)
        return false;
    notice = NULL;
    if (index == candidate && hold == 40) {
        cursor = index;
        draw();
        held_item();
    } else if (index == cursor)
        open_item();
    else
        cursor = index;
    return true;
}

static void bookmark_slots(bool save)
{
    BookmarkPreview marks[4] = {0};
    const char *name = items[cursor].name;
    for (int i = 0; i < 4; i++)
        bookmark_preview(name, i, &marks[i]);
    int current = 0;
    selected_row = -2;
    for (;;) {
        const BookmarkPreview *mark = &marks[current];
        skin_panel(wall, BOOK_PREVIEW);
        if (mark->number) {
            char heading[32];
            snprintf(heading, sizeof heading, "%.12s %u  %s", mark->classic ? "BKM #" : tr(UI_PAGE),
                     mark->number, encoding_name(mark->enc));
            header(&top, heading);
            uint16_t ink = skin_ink(INK_READER, false);
            BG_PALETTE[16 + 15] = ink;
            consoleSetColor(&top, 1);
            if (!reader_preview(wall, ink, mark->offset, mark->enc))
                header(&top, tr(UI_READ_ERROR));
            consoleSetColor(&top, CONSOLE_WHITE);
        } else {
            header(&top, tr(UI_NO_MARK));
        }
        skin_panel(sub, save ? SAVE_WALL : LOAD_WALL);
        consoleSelect(&bottom);
        consoleClear();
        BG_PALETTE_SUB[16 + 15] = skin_ink(INK_BOOK_TITLE, false);
        consoleSetColor(&bottom, 1);
        printf(" %s", tr(save ? UI_MARK : UI_GOTO));
        for (int i = 0; i < 4; i++) {
            bool light = skin_slot(sub, i, i == current);
            BG_PALETTE_SUB[(i + 2) * 16 + 15] =
                skin_ink(marks[i].number ? INK_BOOK_PAGE : INK_BOOK_EMPTY, light);
            consoleSetColor(&bottom, i + 2);
            consoleSetCursor(&bottom, 6, 4 + (44 * i + 4) / 8);
            printf("%c %d   ", i == current ? '>' : ' ', i + 1);
            if (marks[i].number)
                printf("%s %u", marks[i].classic ? "BKM #" : tr(UI_PAGE), marks[i].number);
            else
                printf("---");
        }
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown();
        } while (!k);
        if (k & KEY_B)
            return;
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            if (p.py < 16)
                return;
            int i = (p.py - 16) / 44;
            if (i >= 4)
                continue;
            if (i == current)
                k = KEY_A;
            current = i;
        }
        if (k & KEY_UP)
            current = (current + 3) % 4;
        if (k & KEY_DOWN)
            current = (current + 1) % 4;
        if (k & KEY_A) {
            if (save)
                notice = tr(bookmark_store(name, current) ? UI_MARK_OK : UI_MARK_ERR);
            else
                notice = tr(bookmark_fetch(name, current, NULL) ? UI_MARK_LOAD : UI_NO_MARK);
            return;
        }
    }
}
static bool choose_encoding(void)
{
    _Static_assert(ENCODINGS == 12, "encoding picker has two columns of six");
    selected_row = -2;
    skin_draw(sub, true, -1);
    int current = encoding;
    bool failed = false, dirty = true;
    while (true) {
        if (dirty) {
            header(&bottom, tr(UI_ENCODING));
            for (int i = 0; i < ENCODINGS; i++) {
                skin_radio(sub, i, i == (int)encoding);
                consoleSetCursor(&bottom, 2 + i / 6 * 16, 3 + (i % 6) * 2);
                consoleSetColor(&bottom, i == current ? CONSOLE_YELLOW : CONSOLE_WHITE);
                printf("%c %s", i == current ? '>' : ' ', encoding_name(i));
            }
            consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
            consoleSetCursor(&bottom, 1, 17);
            printf("%s", tr(UI_CHANGE));
            if (failed)
                printf("\n /moonshell-next/unicode/\n %s", tr(UI_MAP));
            dirty = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (!k)
            continue;
        if (k & (KEY_B | KEY_X))
            return false;
        if (k & KEY_UP)
            current = (current + ENCODINGS - 1) % ENCODINGS;
        if (k & KEY_DOWN)
            current = (current + 1) % ENCODINGS;
        if (k & (KEY_LEFT | KEY_RIGHT))
            current = (current + 6) % ENCODINGS;
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            int i = skin_radio_hit(p.px, p.py);
            if (i >= 0 && i < ENCODINGS) {
                current = i;
                k = KEY_A;
            } else if (p.py >= 128)
                return false;
        }
        failed = false;
        dirty = true;
        if (k & KEY_A) {
            if (current == (int)encoding || reader_select((Encoding)current))
                return true;
            failed = true;
        }
    }
}

static void reader_options(void)
{
    unsigned selection = 0;
    selected_row = -2;
    consoleSelect(&bottom);
    consoleClear();
    for (;;) {
        classic_reader_options(sub, prefs.language, selection);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown();
        } while (!k);
        if (k & KEY_TOUCH) {
            touchPosition t;
            touchRead(&t);
            int row = classic_reader_hit(t.px, t.py);
            if (row < 0)
                continue;
            selection = row;
            k = KEY_A;
        }
        if (k & (KEY_SELECT | KEY_B))
            return;
        if (k & (KEY_UP | KEY_DOWN))
            selection = (selection + (k & KEY_UP ? 2 : 1)) % 3;
        if (!(k & KEY_A))
            continue;
        if (selection == 0)
            choose_encoding();
        else if (selection == 1 && !plugins.children) {
            consoleSelect(&top);
            skin_draw(wall, false, -1);
            notice = edit_copy(items[cursor].name, &rescan, wall);
            restore_bottom();
        }
        return;
    }
}

static void show_report(void)
{
    skin_draw(sub, true, -1);
    performance_view(&bottom);
    skin_options(sub, true);
}

static void menu_click(bool enabled)
{
    if (!enabled)
        return;
    static const int8_t tick[64] __attribute__((aligned(32))) = {
        0,   30,  58,  70,  46, 13, -29, -56, -68, -45, -15, 19,  42,  51,  37, 12,
        -13, -31, -41, -27, -9, 8,  21,  29,  22,  8,   -5,  -16, -21, -15, -5, 4,
        12,  14,  9,   4,   -3, -6, -8,  -6,  -2,  1,   3,   4,   3,   1};
    DC_FlushRange(tick, sizeof tick);
    soundPlaySample(tick, SoundFormat_8Bit, sizeof tick, 8192, 25, 64, false, 0);
}

static void initial_setup(void)
{
    static Preferences draft;
    draft = prefs;
    uint16_t *background = malloc(2 * 256 * 192 * sizeof *background);
    if (background) {
        for (unsigned i = 0; i < 2; i++)
            if (!skin_page(background + 256 * 192 * i, i))
                skin_draw(background + 256 * 192 * i, i, -1);
    }
    consoleSelect(&top);
    consoleClear();
    consoleSelect(&bottom);
    consoleClear();
    int current = 5;
    bool failed = false;
    for (;;) {
        if (background) {
            memcpy(wall, background, 256 * 192 * 2);
            memcpy(sub, background + 256 * 192, 256 * 192 * 2);
        } else {
            skin_draw(wall, false, -1);
            skin_draw(sub, true, -1);
        }
        classic_setup(wall, sub, &draft, current, failed);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!k);
        if (k & KEY_B)
            break;
        if (k & KEY_TOUCH) {
            touchPosition pos;
            touchRead(&pos);
            int hit = classic_setup_hit(pos.px, pos.py);
            if (hit < 0)
                continue;
            current = hit;
            k = KEY_A;
        }
        if (k & KEY_UP)
            current = (current + 5) % 6;
        if (k & KEY_DOWN)
            current = (current + 1) % 6;
        if (k & (KEY_L | KEY_R))
            option_change(&draft, UI_LANGUAGE, k & KEY_L);
        if (k & (KEY_SELECT | KEY_START) || ((k & KEY_A) && current == 5)) {
            Preferences old = prefs;
            prefs = draft;
            if (settings_save())
                break;
            prefs = old;
            failed = true;
            continue;
        }
        if (k & (KEY_A | KEY_LEFT | KEY_RIGHT)) {
            if (current == 0)
                draft.boot_check = !draft.boot_check;
            if (current == 1)
                draft.menu_click = !draft.menu_click;
            if (current == 2 || current == 3)
                draft.double_rows = current == 3;
            if (current == 4)
                draft.repeat_setup = !draft.repeat_setup;
        }
        menu_click(draft.menu_click);
    }
    free(background);
    reader_language(prefs.language);
    skin_draw(wall, false, -1);
    selected_row = -2;
}

static void options(void)
{
    static Preferences draft;
    draft = prefs;
    const bool compact = prefs.compact_browser;
    const int tabs = 4;
    int tab = 0, current = 0, first = 0;
    bool redraw = true, failed = false, dragging = false;
    uint16_t *background = NULL;
    if (!compact) {
        // Cache both panels only while the settings screen is open.
        background = malloc(2 * 256 * 192 * sizeof(uint16_t));
        if (background) {
            if (!skin_page(background, CUSTOM_TOP))
                skin_draw(background, false, -1);
            if (!skin_page(background + 256 * 192, CUSTOM_BOTTOM)) {
                for (int i = 0; i < 256 * 192; i++)
                    background[256 * 192 + i] = i < 256 * 24 ? 0xa529 : 0xf79c;
            }
        }
    }
    if (compact) {
        skin_options(wall, false);
        skin_options(sub, true);
    }
    selected_row = -2;
    for (;;) {
        OptionPage group = option_page(compact, tab);
        const Label *labels = group.items;
        int total = group.count;
        int offset = total <= 7 ? 2 : 0;
        if (current < first)
            first = current;
        if (current >= first + OPTION_ROWS)
            first = current - OPTION_ROWS + 1;
        if (redraw && !compact) {
            consoleSelect(&top);
            consoleClear();
            consoleSelect(&bottom);
            consoleClear();
            if (background) {
                memcpy(wall, background, 256 * 192 * 2);
                memcpy(sub, background + 256 * 192, 256 * 192 * 2);
            } else {
                skin_draw(wall, false, -1);
                for (int i = 0; i < 256 * 192; i++)
                    sub[i] = i < 256 * 24 ? 0xa529 : 0xf79c;
            }
            classic_options(wall, sub, &draft, tab, first, current, failed);
            redraw = false;
        }
        if (redraw) {
            header(&bottom, translated(draft.language, UI_OPTIONS));
            consoleSetCursor(&bottom, 21, 0);
            printf("L/R  %u/4", tab + 1);
            for (int i = 0; i < total; i++) {
                const char *name = translated(draft.language, labels[i]);
                char text[12];
                int check;
                const char *value = option_value(&draft, labels[i], text, &check);
                if (check >= 0)
                    skin_check(sub, offset + i, check);
                int line = 2 + 2 * (offset + i);
                bool rtl = draft.language == 8;
                consoleSetColor(&bottom, current == i ? CONSOLE_YELLOW : CONSOLE_WHITE);
                if (current == i) {
                    consoleSetCursor(&bottom, rtl ? 31 : 1, line);
                    putchar(rtl ? '<' : '>');
                }
                int end = check >= 0 ? 28 : 31;
                consoleSetCursor(&bottom, rtl ? end - label_cells(name) : 3, line);
                printf("%s", name);
                consoleSetCursor(&bottom, rtl ? 2 : end - label_cells(value), line);
                printf("%s", value);
            }
            consoleSetColor(&bottom, CONSOLE_LIGHT_CYAN);
            consoleSetCursor(&bottom, 1, 20);
            printf("%s\n SELECT %s", translated(draft.language, UI_CHANGE),
                   translated(draft.language, UI_SAVE));
            printf(failed ? "\n %s" : "\n START %s",
                   translated(draft.language, failed ? UI_SAVE_ERR : UI_CHECKS));
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (dragging) {
            if (!(keysHeld() & KEY_TOUCH))
                dragging = false;
            else {
                touchPosition pt;
                touchRead(&pt);
                int next = pt.py < 88 ? 0 : pt.py >= 168 ? total - 1 : (pt.py - 88) * total / 80;
                if (next != current) {
                    current = next;
                    redraw = true;
                }
                continue;
            }
        }
        if (!k)
            continue;
        redraw = true;
        if (k & KEY_START) {
            show_report();
            continue;
        }
        if (k & KEY_B)
            break;
        if (k & KEY_TOUCH) {
            touchPosition pt;
            touchRead(&pt);
            if (!compact) {
                int target = option_tab_hit(pt.px, pt.py);
                if (target >= 0) {
                    tab = target;
                    first = current = 0;
                    continue;
                }
                if (pt.py >= 170) {
                    if (pt.px < 128)
                        break;
                    k = KEY_SELECT;
                } else if (pt.px >= 242 && total > OPTION_ROWS && pt.py >= 88 && pt.py < 168) {
                    current = (pt.py - 88) * total / 80;
                    dragging = true;
                    continue;
                } else {
                    int hit = option_row_hit(pt.py, first, total);
                    if (hit < 0)
                        continue;
                    current = hit;
                    k = KEY_A;
                }
            } else {
                if (pt.py >= 176 && !failed) {
                    show_report();
                    continue;
                }
                if (pt.py < 12)
                    k = KEY_R;
                else if (pt.py >= 168 && pt.py < 176)
                    k = KEY_SELECT;
                else if (pt.py >= 12 + offset * 16 && pt.py < 12 + 16 * (total + offset)) {
                    current = (pt.py - 12) / 16 - offset;
                    k = KEY_A;
                }
            }
        }
        if (k & (KEY_L | KEY_R)) {
            tab = (tab + ((k & KEY_L) ? tabs - 1 : 1)) % tabs;
            current = first = 0;
            if (compact)
                skin_options(sub, true);
            continue;
        }
        if (k & KEY_SELECT) {
            Preferences saved = prefs;
            prefs = draft;
            if (!settings_save()) {
                prefs = saved;
                failed = true;
                continue;
            }
            reader_language(prefs.language);
            if (prefs.compact_browser != saved.compact_browser) {
                large = prefs.double_rows;
                update_rows();
            }
            notice = tr(UI_SAVED);
            if (saved.show_hidden != prefs.show_hidden || saved.hide_system != prefs.hide_system ||
                saved.hide_empty != prefs.hide_empty || saved.hide_archive != prefs.hide_archive ||
                saved.hide_readonly != prefs.hide_readonly || saved.hide_nds != prefs.hide_nds)
                refresh();
            break;
        }
        if (k & KEY_UP)
            current = (current + total - 1) % total;
        if (k & KEY_DOWN)
            current = (current + 1) % total;
        if (k & (KEY_A | KEY_LEFT | KEY_RIGHT))
            option_change(&draft, labels[current], (k & KEY_LEFT) != 0);
        menu_click(draft.menu_click);
    }
    free(background);
}

static void picture_options(void)
{
    Preferences next = prefs;
    int row = 0;
    bool failed = false;
    browser_display(false);
    consoleSelect(&bottom);
    consoleClear();
    for (;;) {
        classic_photo_options(sub, &next, row, failed);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!k);
        if (k & KEY_TOUCH) {
            touchPosition t;
            touchRead(&t);
            if (t.py >= 166)
                k = t.px < 128 ? KEY_B : KEY_SELECT;
            else if (t.py >= 22 && t.py < 162) {
                row = (t.py - 22) / 20;
                k = KEY_A;
            } else
                continue;
        }
        if (k & KEY_B)
            break;
        if (k & (KEY_START | KEY_SELECT)) {
            Preferences saved = prefs;
            prefs = next;
            if (settings_save()) {
                if (saved.hide_photo_controls != prefs.hide_photo_controls)
                    picture_controls();
                if (saved.photo_corner != prefs.photo_corner)
                    picture_reposition(zoom);
                break;
            }
            prefs = saved;
            failed = true;
            continue;
        }
        if (k & KEY_UP)
            row = (row + 6) % 7;
        if (k & KEY_DOWN)
            row = (row + 1) % 7;
        if (k & (KEY_A | KEY_LEFT | KEY_RIGHT)) {
            if (row == 0)
                next.hide_photo_info = !next.hide_photo_info;
            if (row == 1)
                next.hide_photo_controls = !next.hide_photo_controls;
            if (row == 2)
                next.keep_zoom = !next.keep_zoom;
            if (row == 3)
                next.fast_pan = !next.fast_pan;
            if (row == 4)
                next.fast_drag = !next.fast_drag;
            if (row == 5)
                next.photo_corner = (next.photo_corner + (k & KEY_LEFT ? 4 : 1)) % 5;
            if (row == 6) {
                unsigned intervals[] = {0, 10, 30, 60};
                unsigned i = 0;
                while (i < 3 && intervals[i] != next.slide_seconds)
                    i++;
                next.slide_seconds = intervals[(i + (k & KEY_LEFT ? 3 : 1)) % 4];
            }
        }
        menu_click(next.menu_click);
    }
    slide_reset();
}

static void wall_progress(unsigned pixels) { skin_wall_progress(sub, pixels); }

static void wallpaper_prompt(bool reset)
{
    header(&bottom, tr(reset ? UI_RESET_WALL : UI_SET_WALL));
    skin_draw(sub, true, -1);
    selected_row = -2;
    skin_confirm(sub);
    consoleSetCursor(&bottom, 4, 20);
    printf("A OK");
    consoleSetCursor(&bottom, 20, 20);
    printf("B %s", tr(UI_BACK_OUT));
    unsigned layout = 0, pastel = 0;
    bool redraw = !reset;
    for (;;) {
        if (redraw) {
            control_box(8, 32, 240, 40, 0xaca4);
            control_box(8, 80, 240, 48, 0xaca4);
            consoleSetCursor(&bottom, 2, 6);
            printf("Y  %-14s%-10s", tr(layout ? UI_SPAN_WALL : UI_REPEAT_WALL),
                   layout == 2 ? "+ 72 px" : "");
            consoleSetCursor(&bottom, 2, 11);
            printf("X  %s", tr(UI_PASTEL));
            consoleSetCursor(&bottom, 2, 13);
            printf("[%c] %-9s [%c] %-8s", pastel & 1 ? 'x' : ' ', tr(UI_TOP_WALL),
                   pastel & 2 ? 'x' : ' ', tr(UI_LOW_WALL));
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned keys = keysDown();
        if (keys & (KEY_START | KEY_B))
            return;
        if (keys & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            if (!reset && p.px >= 8 && p.px < 248) {
                if (p.py >= 32 && p.py < 72)
                    keys = KEY_Y;
                if (p.py >= 96 && p.py < 128) {
                    pastel ^= p.px < 128 ? 1 : 2;
                    redraw = true;
                    continue;
                }
                if (p.py >= 80 && p.py < 96)
                    keys = KEY_X;
            }
            int hit = skin_confirm_hit(p.px, p.py);
            if (hit < 0)
                return;
            if (hit > 0)
                keys = KEY_A;
        }
        if (!reset && (keys & (KEY_X | KEY_Y))) {
            if (keys & KEY_Y)
                layout = (layout + 1) % 3;
            if (keys & KEY_X)
                pastel = (pastel + 1) % 4;
            redraw = true;
            continue;
        }
        if (keys & KEY_A) {
            if (!reset) {
                wall_progress(0);
                wallpaper_progress(wall_progress);
            }
            bool saved = reset ? wallpaper_set(NULL) : picture_wallpaper(layout, pastel);
            wallpaper_progress(NULL);
            skin_wallpaper(wallpaper_get());
            notice = saved ? tr(UI_SAVED_OK) : problem(ISSUE_WALL);
            return;
        }
    }
}

static bool memo_name(const char *name)
{
    const char *ext = strrchr(name, '.');
    return ext && !strcasecmp(ext, ".bmp") &&
           (!strncasecmp(name, "MoonMemo_", 9) || !strncasecmp(name, "FishMemo_", 9));
}

static void memo_editor(const char *source)
{
    MemoPage *page = malloc(sizeof *page), *previous = malloc(sizeof *previous);
    if (!page || !previous) {
        notice = tr(UI_MEMORY);
        goto done;
    }
    memo_blank(page);
    if (source) {
        FILE *in = fopen(source, "rb");
        bool loaded = in && memo_read(page, in);
        if (in)
            fclose(in);
        if (!loaded) {
            notice = tr(UI_BAD_PHOTO);
            goto done;
        }
    }
    char stamp[21] = "0000-00-00_00-00-00", name[MEMO_NAME];
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if (local)
        strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", local);
    snprintf(name, sizeof name, "MoonMemo_%s.bmp", stamp);
    consoleSelect(&top);
    consoleClear();
    consoleSelect(&bottom);
    consoleClear();
    MemoBrush *brush = malloc(sizeof *brush);
    uint16_t *background = malloc(256 * 192 * sizeof *background);
    if (background && !skin_page(background, MEMO_TOP))
        skin_draw(background, false, -1);
    bool first = !source && skin_page(sub, MEMO_BOTTOM);
    if (!first)
        memcpy(sub, page->pixels, sizeof page->pixels);
    bool undo = false, drawing = false, thick = false, confirm = false, redraw = true;
    int x = 0, y = 0, color = 0;
    const uint16_t palette[] = {0x8000, 0x801f, 0x83e0, 0xfc00};
    Label status = source ? UI_SAVE_COPY : UI_MEMO;
    for (;;) {
        if (redraw) {
            if (background)
                memcpy(wall, background, 256 * 192 * sizeof *background);
            else
                skin_draw(wall, false, -1);
            classic_memo(wall, prefs.language, color, thick, name, tr(status));
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown(), held = keysHeld();
        if (held & KEY_TOUCH) {
            touchPosition point;
            touchRead(&point);
            if (point.px >= MEMO_W || point.py >= MEMO_H)
                continue;
            if (!drawing) {
                if (first) {
                    memcpy(sub, page->pixels, sizeof page->pixels);
                    first = false;
                }
                memcpy(previous, page, sizeof *page);
                if (brush)
                    memo_begin(brush, held & (KEY_L | KEY_R) ? 0xffff : palette[color], thick);
                undo = drawing = true;
                x = point.px;
                y = point.py;
                confirm = false;
                status = UI_SAVE_COPY;
            }
            bool erase = held & (KEY_L | KEY_R);
            if (brush)
                memo_drag(brush, previous, page, sub, x, y, point.px, point.py);
            else
                memo_stroke(page, sub, x, y, point.px, point.py, erase ? 0xffff : palette[color],
                            erase   ? 5
                            : thick ? 2
                                    : 0);
            x = point.px;
            y = point.py;
            continue;
        }
        if (drawing) {
            drawing = false;
            redraw = true;
        }
        if (!k)
            continue;
        if (k & KEY_START) {
            if (!page->dirty || confirm)
                break;
            confirm = redraw = true;
            status = UI_DISCARD;
            continue;
        }
        confirm = false;
        status = page->dirty || source ? UI_SAVE_COPY : UI_MEMO;
        if (k & KEY_SELECT && undo) {
            MemoPage *swap = page;
            page = previous;
            previous = swap;
            memcpy(sub, page->pixels, sizeof page->pixels);
        }
        if (k & KEY_DOWN)
            color = 0;
        if (k & KEY_LEFT)
            color = 1;
        if (k & KEY_UP)
            color = 2;
        if (k & KEY_RIGHT)
            color = 3;
        if (k & KEY_X)
            thick = true;
        if (k & KEY_Y)
            thick = false;
        if (k & (KEY_A | KEY_B)) {
            if (!page->dirty || memo_empty(page))
                break;
            if (memo_save(page, stamp, name)) {
                scan(name);
                notice = tr(UI_SAVED_OK);
                break;
            }
            status = UI_FAILED;
        }
        redraw = true;
    }
    free(brush);
    free(background);
done:
    free(page);
    free(previous);
    selected_row=-2;
}

static bool system_menu(void)
{
    int selected = -1;
    browser_display(false);
    classic_dim(wall);
    for (;;) {
        classic_list(false);
        classic_menu(sub, selected, prefs.language, large);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!k);
        if (k & (KEY_B | KEY_START))
            return false;
        if (k & KEY_Y) {
            standby_clock(false, 0);
            return false;
        }
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            int hit = classic_menu_hit(p.px, p.py);
            if (hit < 0)
                return false;
            classic_list(false);
            classic_menu(sub, hit, prefs.language, large);
            while (keysHeld() & KEY_TOUCH) {
                swiWaitForVBlank();
                scanKeys();
                if (keysHeld() & KEY_TOUCH) {
                    touchRead(&p);
                    if (classic_menu_hit(p.px, p.py) != hit)
                        hit = -1;
                }
            }
            if (hit < 0)
                continue;
            selected = hit;
            k = KEY_A;
        }
        if (k & KEY_DOWN)
            selected = (selected + 1) % 5;
        if (k & KEY_UP)
            selected = selected <= 0 ? 4 : selected - 1;
        if (!(k & KEY_A) || selected < 0)
            continue;
        if (selected == 0)
            memo_editor(NULL);
        else if (selected == 1) {
            prefs.double_rows = large = !large;
            update_rows();
            if (!settings_save())
                notice = problem(ISSUE_SETTINGS);
        } else if (selected == 2)
            options();
        else if (selected == 3) {
            if (skin_custom())
                wallpaper_prompt(true);
            else
                standby_clock(false, 0);
        }
        else
            return true;
        return false;
    }
}

// Return true only for an explicit Exit choice in the nested system menu.
static bool quick_menu(void)
{
    int selected = 0;
    browser_display(false);
    classic_list(false);
    classic_dim(sub);
    for (;;) {
        classic_quick(sub, prefs.language, selected);
        unsigned k;
        do {
            swiWaitForVBlank();
            scanKeys();
            k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        } while (!k);
        if (k & KEY_B)
            return false;
        if (k & KEY_TOUCH) {
            touchPosition p;
            touchRead(&p);
            int hit = classic_quick_hit(p.px, p.py);
            if (hit < 0)
                return false;
            classic_quick(sub, prefs.language, hit);
            while (keysHeld() & KEY_TOUCH) {
                swiWaitForVBlank();
                scanKeys();
                if (keysHeld() & KEY_TOUCH) {
                    touchRead(&p);
                    if (classic_quick_hit(p.px, p.py) != hit)
                        hit = -1;
                }
            }
            if (hit < 0)
                continue;
            selected = hit;
            k = KEY_A;
        }
        if (k & KEY_UP)
            selected = (selected + 3) % 4;
        if (k & KEY_DOWN)
            selected = (selected + 1) % 4;
        if (k & KEY_START)
            return system_menu();
        if (k & KEY_SELECT) {
            selected = 3;
            k = KEY_A;
        }
        if (!(k & KEY_A))
            continue;
        if (selected == 0)
            accessories();
        else if (selected == 1) {
            int song = cursor;
            if (count && items[song].kind != MUSIC) {
                for (song = 0; song < count && !is_song(song); song++)
                    ;
            }
            if (!count || song >= count) {
                notice = tr(UI_NONE);
                return false;
            }
            cursor = song;
            open_item();
            if (mode == MUSIC && queue)
                close_queue();
        } else if (selected == 2)
            return system_menu();
        else {
            options();
            skin_draw(wall, false, -1);
        }
        return false;
    }
}

static const char *capture_error(int code, MediaIssue fallback)
{
    return problem(code == ENOSPC ? ISSUE_SPACE : code == EROFS ? ISSUE_LOCKED : fallback);
}
static const char *capture_browser(void)
{
    static char path[64];
    const char *folder = "/moonshell-next/screenshots";
    if ((mkdir("/moonshell-next", 0777) && errno != EEXIST) ||
        (mkdir(folder, 0777) && errno != EEXIST))
        return capture_error(errno, ISSUE_DIRECTORY);
    static unsigned next = 1;
    CaptureLayer layers[] = {{wall, top.fontBgMap, top.fontBgGfx, BG_PALETTE},
                             {sub, bottom.fontBgMap, bottom.fontBgGfx, BG_PALETTE_SUB}};
    while (next <= 9999) {
        snprintf(path, sizeof path, "%s/MS%04u.bmp", folder, next++);
        FILE *out = fopen(path, "wbx");
        if (!out) {
            if (errno == EEXIST)
                continue;
            return capture_error(errno, ISSUE_CAPTURE);
        }
        errno = 0;
        bool ok = capture_write(out, layers);
        int code = ok ? 0 : errno;
        if (fclose(out) || !ok) {
            if (!code)
                code = errno;
            remove(path);
            return capture_error(code, ISSUE_CAPTURE);
        }
        return strrchr(path, '/') + 1;
    }
    return problem(ISSUE_SLOTS);
}

static struct {
    Entry *list;
    int count, capacity;
    Names pool;
    char root[16];
    bool active;
    unsigned sorting;
    unsigned displayed;
    bool search;
    StockQueue stock;
    FILE *record;
    int selected;
} library;

static bool music_add(const char *path, unsigned bytes)
{
    if (kind(path) != MUSIC || playlist_file(path))
        return true;
    if (!list_append(&library.list, &library.count, &library.capacity, &library.pool, path, MUSIC,
                     bytes))
        return false;
    if (!library.search)
        music_heap_add(library.list, library.count);
    return true;
}

static void play_list_shortcut(bool whole_card)
{
    if (whole_card) {
        if (*playlist_name || folder_locked() || library.active)
            return;
        char cwd[MEDIA_PATH];
        if (!getcwd(cwd, sizeof cwd) || !strchr(cwd, '/')) {
            notice = tr(UI_BAD_PATH);
            return;
        }
        strchr(cwd, '/')[1] = 0;
        if (strlen(cwd) >= sizeof library.root || music_begin(cwd) != SCAN_BUSY) {
            notice = tr(UI_BAD_DIR);
            return;
        }
        strcpy(library.root, cwd);
        library.active = true;
        notice = tr(UI_SCAN);
        return;
    }
    for (int i = 0; i < count; i++) {
        if (is_song(i)) {
            cursor = i;
            open_item();
            folder_session = mode == MUSIC;
            return;
        }
    }
    notice = tr(UI_NONE);
}

static void begin_stock_queue(void)
{
    if (*playlist_name || library.active || folder_locked())
        return;
    FILE *f = fopen("/moonshl2/internal/resume.pls", "rb");
    if (!stock_begin(&library.stock, f)) {
        if (f)
            fclose(f);
        notice = tr(UI_NONE);
        return;
    }
    library.record = f;
    library.active = true;
    library.selected = -1;
    strcpy(library.root, "resume.pls");
    notice = tr(UI_SCAN);
}

static enum ScanResult stock_step(void)
{
    char path[MEDIA_PATH];
    int state = stock_next(&library.stock, path);
    if (state <= 0)
        return state < 0 ? SCAN_FAILED : SCAN_OK;
    struct stat st;
    if (kind(path) != MUSIC || playlist_file(path) || stat(path, &st) || !S_ISREG(st.st_mode) ||
        st.st_size <= 0)
        return SCAN_BUSY;
    if (library.selected < 0 && !strcasecmp(library.stock.current, path))
        library.selected = library.count;
    return list_append(&library.list, &library.count, &library.capacity, &library.pool, path, MUSIC,
                       st.st_size)
               ? SCAN_BUSY
               : SCAN_LIMIT;
}

static void load_stock_song(void)
{
    if (library.selected < 0)
        return;
    cursor = library.selected;
    restoring = true;
    open_item();
    restoring = false;
    if (mode != MUSIC)
        return;
    unsigned second = audio_stock_seconds(library.stock.position);
    if (second && second < audio_length())
        audio_seek(second);
    if (audio_error) {
        notice = audio_error;
        back();
    }
}

// Keep the current browser alive until a complete card list is ready.
static bool library_tick(unsigned k)
{
    if (!library.active)
        return false;
    bool cancel = k & ~(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT);
    if (!cancel && (keysHeld() || k || motion.speed))
        return false;
    enum ScanResult result = SCAN_BUSY;
    uint64_t start = systemCounterGetTicks();
    for (int i = 0; !cancel && i < (library.sorting ? 96 : 12) && result == SCAN_BUSY; i++) {
        if (library.record) {
            result = stock_step();
        } else if (library.sorting) {
            music_heap_finish(library.list, library.sorting);
            if (--library.sorting == 1)
                result = SCAN_OK;
        } else {
            result = music_step(&prefs, 1, music_add);
            if (result == SCAN_OK && library.count > 1) {
                library.sorting = library.count;
                result = SCAN_BUSY;
            }
        }
        if (systemCounterGetTicks() - start >= (BUS_CLOCK / 64) / 500)
            break;
    }
    if (!cancel && result == SCAN_BUSY) {
        if ((unsigned)library.count / 128 != library.displayed) {
            static char status[80];
            library.displayed = library.count / 128;
            snprintf(status, sizeof status, "%s %d   B %s", tr(UI_FILE_AUDIO), library.count,
                     tr(UI_BACK_OUT));
            notice = status;
            draw();
        }
        return false;
    }
    bool stock = library.record != NULL;
    if (stock)
        fclose(library.record);
    else
        music_cancel();
    if (!cancel && result == SCAN_OK && library.count) {
        active_mix = false;
        mixed = false;
        cue_count = 0;
        snprintf(playlist_name, sizeof playlist_name, "%s", count ? items[cursor].name : ".");
        thumb_reset();
        names_clear(&names_pool);
        free(items);
        items = library.list;
        names_pool = library.pool;
        capacity = library.capacity;
        count = total_entries = library.count;
        cursor = scroll_y = queue_y = hidden_count = hidden_reasons = 0;
        scan_failed = false;
        selected_row = -2;
        folder_tail(folder_caption, library.root);
        notice = NULL;
        if (stock)
            load_stock_song();
        else
            play_list_shortcut(false);
    } else {
        names_clear(&library.pool);
        free(library.list);
        notice = tr(cancel                  ? UI_BACK_OUT
                    : result == SCAN_LIMIT  ? UI_FULL
                    : result == SCAN_FAILED ? UI_BAD_DIR
                                            : UI_NONE);
    }
    memset(&library, 0, sizeof library);
    draw();
    return !cancel || (k & KEY_B);
}

static void edit_mix(void)
{
    int row = 0, len = 0;
    char name[25] = {0}, saved[48];
    bool naming = false, redraw = true;
    const char *message = NULL;
    for (;;) {
        if (redraw) {
            header(&top, "M3U8");
            printf(" %u / %d", session.queue.count, MIX_CAPACITY);
            for (int i = row / 7 * 7; i < (int)session.queue.count && i < row / 7 * 7 + 7; i++) {
                consoleSetCursor(&top, 1, 4 + (i % 7) * 2);
                consoleSetColor(&top, i == row ? CONSOLE_YELLOW : CONSOLE_WHITE);
                putchar(i == row ? '>' : ' ');
                label(display_name(session.queue.path[i]), 28);
            }
            consoleSetColor(&top, CONSOLE_WHITE);
            consoleSetCursor(&top, 1, 18);
            if (message)
                label(message, 28);
            consoleSetCursor(&top, 1, 19);
            if (naming)
                printf("%s_.m3u8\n START Save    B Cancel", name);
            else
                printf("Left/right Move   X Remove\n START Save as    B Back");
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        int key = keyboardUpdate();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (!k && key == -1)
            continue;
        message = NULL;
        redraw = true;
        if (k & KEY_B) {
            if (!naming)
                return;
            naming = false;
            continue;
        }
        if (naming) {
            if (k & KEY_START || key == '\n') {
                if (mix_save(&session.queue, name, saved)) {
                    message = saved;
                    naming = false;
                } else
                    message = issue_text(ISSUE_EXPORT, prefs.language);
            } else if (key == DVK_BACKSPACE && len)
                name[--len] = 0;
            else if (key >= 32 && key < 127 && len < 24) {
                name[len++] = key;
                name[len] = 0;
            }
            continue;
        }
        if (!session.queue.count)
            continue;
        if (k & KEY_START)
            naming = true;
        if (k & KEY_X) {
            pocket_remove(&session, row);
            if (row && row >= (int)session.queue.count)
                row--;
        } else if (k & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
            int dest = row + ((k & (KEY_UP | KEY_LEFT)) ? -1 : 1);
            if (dest >= 0 && dest < (int)session.queue.count) {
                if (k & (KEY_LEFT | KEY_RIGHT))
                    pocket_move(&session, row, dest);
                row = dest;
            }
        }
    }
}

static void end_search_scan(void)
{
    music_cancel();
    names_clear(&library.pool);
    free(library.list);
    memset(&library, 0, sizeof library);
}

static void search_music(void)
{
    char cwd[MEDIA_PATH];
    if (!getcwd(cwd, sizeof cwd) || !strchr(cwd, '/')) {
        notice = tr(UI_BAD_PATH);
        return;
    }
    int limit = isDSiMode() ? 32768 : 4096;
    uint16_t *hits = malloc(limit * sizeof(*hits));
    if (!hits) {
        notice = tr(UI_FULL);
        return;
    }
    skin_draw(wall, false, -1);
    classic_dim(wall);
    videoSetModeSub(MODE_0_2D);
    int chosen = -1;
    bool card = false, saved = false;
    unsigned field = 0;
    const char *labels[] = {"Path", "Artist", "Album", "Genre", "Title"};
    Groups groups = {0};
    unsigned selected = 0, seen = 0;
    bool sorted = false;
    char prior[25] = {0};
    int prior_row = 0;
    if (keyboardDemoInit()) {
        keyboardShow();
        char query[25] = {0};
        int at = 0, n = 0, row = 0, len = 0;
        bool dirty = true;
        enum ScanResult state = SCAN_OK;
        const char *status = NULL;
        for (;;) {
            if (state == SCAN_BUSY) {
                uint64_t start = systemCounterGetTicks();
                for (int i = 0; i < 12 && state == SCAN_BUSY; i++) {
                    state = music_step(&prefs, 1, music_add);
                    if (systemCounterGetTicks() - start >= (BUS_CLOCK / 64) / 500)
                        break;
                }
                if (state != SCAN_BUSY) {
                    if (state != SCAN_OK)
                        status = tr(state == SCAN_LIMIT ? UI_FULL : UI_BAD_DIR);
                    dirty = true;
                }
            }
            Entry *source = card ? library.list : items;
            int total = card ? library.count : count;
            bool grouping = field > 0 && field < 4;
            if (grouping && !groups.ids && !groups_init(&groups, limit)) {
                status = tr(UI_FULL);
                field = 0;
                grouping = false;
            }
            bool buckets = grouping && !selected;
            if (at < total) {
                int end = at + 96 < total ? at + 96 : total;
                int was = n, before = at;
                bool read = false;
                for (; at < end; at++) {
                    const Entry *entry = source + at;
                    if (entry->kind != MUSIC || playlist_file(entry->name) || at >= limit)
                        continue;
                    const char *value = entry->name;
                    unsigned group = grouping ? groups.ids[at] : 0;
                    if (field && !group) {
                        if (read)
                            break;
                        read = true;
                        static TrackInfo tags;
                        tags_read(value, &tags, false);
                        static char album[ALBUM_LABEL];
                        if (field == 2)
                            album_label(&tags, album);
                        value = field == 1   ? tags.artist
                                : field == 2 ? album
                                : field == 3 ? tags.genre
                                             : tags.title;
                        if (grouping)
                            groups.order[at] = field == 2
                                                   ? ((uint32_t)(tags.disc ? tags.disc : 1) << 16) |
                                                         (tags.number ? tags.number : 65535)
                                                   : 0;
                        if (grouping)
                            group = groups_note(&groups, at, value);
                    }
                    if (buckets) {
                        if (group > seen) {
                            seen = group;
                            if (music_matches(groups.groups[group - 1].label, query))
                                hits[n++] = group - 1;
                        }
                    } else if (grouping) {
                        if (group == selected && music_matches(entry->name, query))
                            hits[n++] = at;
                    } else if (*value && music_matches(value, query))
                        hits[n++] = at;
                }
                if ((was < 7 && n != was) || at / 128 != before / 128 ||
                    (state != SCAN_BUSY && at == total))
                    dirty = true;
            }
            if (!sorted && selected && dirty && at == total && state != SCAN_BUSY && n > 1) {
                sorted = true;
                uint16_t keep = hits[row];
                groups_sort(&groups, source, hits, n);
                if (row)
                    for (int i = 0; i < n; i++)
                        if (hits[i] == keep) {
                            row = i;
                            break;
                        }
            }
            if (buckets && prior_row && n > prior_row) {
                row = prior_row;
                prior_row = 0;
                dirty = true;
            }
            if (dirty) {
                header(&top, tr(UI_SEARCH));
                printf(" >%s_\n %s %d/%d%s", query, card ? "Card" : "List", n, total,
                       state == SCAN_BUSY || at < total ? " ..." : "");
                for (int i = row / 6 * 6; i < n && i < row / 6 * 6 + 6; i++) {
                    consoleSetCursor(&top, 1, 5 + 2 * (i % 6));
                    consoleSetColor(&top, row == i ? CONSOLE_YELLOW : CONSOLE_WHITE);
                    putchar(i == row ? '>' : ' ');
                    if (buckets) {
                        const MusicGroup *g = groups.groups + hits[i];
                        printf("%5u ", g->tracks);
                        label(g->label, 22);
                    } else
                        label(display_name(source[hits[i]].name), 28);
                }
                consoleSetColor(&top, CONSOLE_WHITE);
                consoleSetCursor(&top, 1, 17);
                if (status)
                    label(status, 29);
                else if (groups.full)
                    label(tr(UI_FULL), 29);
                else if (selected)
                    label(groups.groups[selected - 1].label, 29);
                else if (n)
                    label(buckets ? groups.groups[hits[row]].label : source[hits[row]].name, 29);
                consoleSetCursor(&top, 1, 19);
                printf("A %s  B Back  X Clear\n Y Add (%u)   START Mix\n R %s  L %s",
                       buckets ? "Open" : "Play", session.queue.count, card ? "List" : "Card",
                       labels[field]);
                dirty = false;
            }
            swiWaitForVBlank();
            scanKeys();
            int key = keyboardUpdate();
            unsigned k =
                keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT));
            if (!k && key == -1)
                continue;
            status = NULL;
            if (k & KEY_B) {
                if (!selected)
                    break;
                selected = seen = 0;
                strcpy(query, prior);
                len = strlen(query);
                at = n = row = 0;
                dirty = true;
                continue;
            }
            if (k & KEY_L) {
                groups_free(&groups);
                selected = seen = 0;
                prior_row = 0;
                field = (field + 1) % 5;
                at = n = row = 0;
                dirty = true;
                continue;
            }
            if (k & KEY_R) {
                if (!card) {
                    if (prefs.lock_folder) {
                        status = tr(UI_OFF);
                        dirty = true;
                        continue;
                    }
                    size_t root = strchr(cwd, '/') - cwd + 1;
                    if (root >= sizeof library.root)
                        break;
                    memcpy(library.root, cwd, root);
                    library.root[root] = 0;
                    library.search = true;
                    state = music_begin(library.root);
                    if (state != SCAN_BUSY) {
                        status = tr(UI_BAD_DIR);
                        end_search_scan();
                        dirty = true;
                        continue;
                    }
                    card = true;
                } else {
                    end_search_scan();
                    state = SCAN_OK;
                    card = false;
                }
                groups_free(&groups);
                selected = seen = 0;
                prior_row = 0;
                at = n = row = 0;
                dirty = true;
                continue;
            }
            if (k & KEY_Y && n) {
                if (prefs.lock_folder) {
                    status = tr(UI_OFF);
                    dirty = true;
                    continue;
                }
                if (buckets) {
                    if (at < total || state == SCAN_BUSY)
                        status = "Wait for scan to finish";
                    else {
                        unsigned old = session.queue.count;
                        status = "+ M3U8";
                        uint16_t order[MIX_CAPACITY];
                        unsigned members = 0;
                        for (int i = 0; i < total && i < limit; i++)
                            if (groups.ids[i] == hits[row] + 1) {
                                if (members >= MIX_CAPACITY - old) {
                                    members = 0;
                                    status = tr(UI_FULL);
                                    break;
                                }
                                order[members++] = i;
                            }
                        groups_sort(&groups, source, order, members);
                        for (unsigned i = 0; i < members; i++)
                            if (!pocket_append(&session, cwd, source[order[i]].name, false)) {
                                while (session.queue.count > old)
                                    pocket_remove(&session, session.queue.count - 1);
                                status = tr(UI_FULL);
                                break;
                            }
                    }
                } else
                    status = pocket_append(&session, cwd, source[hits[row]].name, false)
                                 ? "+ M3U8"
                                 : tr(UI_FULL);
                dirty = true;
                continue;
            }
            if (k & KEY_START) {
                if (prefs.lock_folder) {
                    status = tr(UI_OFF);
                    dirty = true;
                    continue;
                }
                edit_mix();
                saved = true;
                dirty = true;
                continue;
            }
            if ((k & KEY_A || key == '\n') && n) {
                if (buckets) {
                    sorted = false;
                    selected = hits[row] + 1;
                    strcpy(prior, query);
                    prior_row = row;
                    query[0] = 0;
                    len = at = n = row = 0;
                    dirty = true;
                    continue;
                }
                chosen = hits[row];
                break;
            }
            if (k & KEY_X)
                len = 0;
            else if (key == DVK_BACKSPACE && len)
                len--;
            else if (key >= 32 && key < 127 && len < 24)
                query[len++] = key;
            else {
                if (!n || !(k & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)))
                    continue;
                row += (k & KEY_UP) ? -1 : (k & KEY_DOWN) ? 1 : (k & KEY_LEFT) ? -6 : 6;
                if (row < 0)
                    row = 0;
                if (row >= n)
                    row = n - 1;
                dirty = true;
                continue;
            }
            query[len] = 0;
            sorted = false;
            seen = 0;
            prior_row = 0;
            at = n = row = 0;
            dirty = true;
        }
        keyboardHide();
        keyboardExit();
    }
    groups_free(&groups);
    free(hits);
    if (session.changed) {
        active_mix = false;
        if (!pocket_store(&session))
            notice = problem(ISSUE_QUEUE);
    }
    restore_bottom();
    skin_draw(wall, false, -1);
    selected_row = -2;
    if (card && chosen >= 0) {
        char selected[MEDIA_PATH];
        strcpy(selected, library.list[chosen].name);
        end_search_scan();
        launch_path(selected);
    } else {
        if (card)
            end_search_scan();
        if (chosen >= 0) {
            cursor = chosen;
            open_item();
        } else if (saved)
            refresh();
    }
}

static void browser(unsigned keys)
{
    if (plugins.children)
        keys &= ~(KEY_X | KEY_Y | KEY_SELECT);
    if (!plugins.children && !prefs.compact_browser && (keys & KEY_A) && (keysHeld() & KEY_R)) {
        play_list_shortcut(keysHeld() & KEY_L);
        return;
    }
    if (keys & KEY_B) {
        char path[MEDIA_PATH];
        if (*playlist_name) {
            strcpy(path, playlist_name);
            scan(path);
            return;
        }
        if (folder_locked() || !getcwd(path, sizeof(path)))
            return;
        char *name = strrchr(path, '/');
        if (name && name[1] && !chdir(".."))
            scan(name + 1);
    } else if (keys & KEY_SELECT) {
        if (keysHeld() & KEY_R)
            accessories();
        else if (keysHeld() & KEY_L)
            recents(false);
        else {
            options();
            skin_draw(wall, false, -1);
        }
    } else if (*playlist_name && (keys & (KEY_X | KEY_Y))) {
        return;
    } else if (keys & KEY_Y) {
        prefs.hide_system = !prefs.hide_system;
        refresh();
    } else if (keys & KEY_X) {
        prefs.show_hidden = !prefs.show_hidden;
        refresh();
    } else if (!count && (keys & KEY_A)) {
        recover_folder();
    } else if (count) {
        if (keys & KEY_A) {
            open_item();
            return;
        }
        if (keys & KEY_UP)
            cursor--;
        if (keys & KEY_DOWN)
            cursor++;
        if (keys & (KEY_L | KEY_LEFT))
            cursor -= rows;
        if (keys & (KEY_R | KEY_RIGHT))
            cursor += rows;
        if (cursor < 0)
            cursor = 0;
        if (cursor >= count)
            cursor = count - 1;
    }
}

static void launch_path(const char *path)
{
    char resolved[MEDIA_PATH], folder[MEDIA_PATH];
    const char *name;
    const char *leaf = strrchr(path, '/');
    leaf = leaf ? leaf + 1 : path;
    // Only honor an explicit handoff. A stale extlink.dat on the card must
    // never choose a file during a normal launch.
    if (!strcasecmp(leaf, "extlink.dat")) {
        FILE *f = fopen(path, "rb");
        bool ok = ext0_read(f, resolved);
        if (f)
            fclose(f);
        if (!ok) {
            notice = "Invalid EXT0 file";
            scan(NULL);
            return;
        }
        path = resolved;
    }
    if (!split_media_path(path, folder, &name)) {
        notice = tr(UI_BAD_PATH);
        scan(NULL);
        return;
    }
    if (*folder && chdir(folder)) {
        notice = tr(UI_BAD_DIR);
        scan(NULL);
        return;
    }
    scan_folder(name, true, false);
    if (count && items[cursor].kind != FOLDER && !strcasecmp(items[cursor].name, name))
        open_item();
    else
        notice = tr(UI_MISSING);
}

static bool allowed_library(void) { return !plugins.children && !prefs.lock_folder; }

static bool add_item(int index, bool next)
{
    char cwd[MEDIA_PATH];
    if (!allowed_library() || index < 0 || index >= count ||
        (!is_song(index) && items[index].kind != VIDEO) || !getcwd(cwd, sizeof cwd))
        return false;
    if (!pocket_append(&session, cwd, items[index].name, next))
        return false;
    active_mix = false;
    return true;
}

static void play_mix(unsigned row, bool resume)
{
    if (!allowed_library() || row >= session.queue.count)
        return;
    Entry *entries = NULL;
    Names pool = {0};
    int used = 0, limit = 0, selected = -1;
    for (unsigned i = 0; i < session.queue.count; i++) {
        const char *path = session.queue.path[i];
        enum Kind type = kind(path);
        struct stat st;
        if ((i % 16) == 0 && !(REG_KEYINPUT & KEY_B)) {
            notice = tr(UI_CANCEL);
            goto fail;
        }
        if ((type != MUSIC && type != VIDEO) || playlist_file(path) || stat(path, &st) ||
            !S_ISREG(st.st_mode) || st.st_size <= 0) {
            if (i == row) {
                notice = tr(UI_MISSING);
                goto fail;
            }
            continue;
        }
        if (i == row)
            selected = used;
        mix_order[used] = i;
        if (!list_append(&entries, &used, &limit, &pool, path, type, st.st_size)) {
            notice = tr(UI_FULL);
            goto fail;
        }
    }
    if (selected < 0) {
        notice = tr(UI_MISSING);
        goto fail;
    }
    unsigned second = resume && row == session.index &&
                              pocket_valid(session.queue.path[row], session.bytes, session.stamp)
                          ? session.second
                          : 0;
    thumb_reset();
    names_clear(&names_pool);
    free(items);
    names_pool = pool;
    items = entries;
    count = total_entries = used;
    capacity = limit;
    cursor = selected;
    scroll_y = queue_y = 0;
    selected_row = -2;
    scan_failed = false;
    cue_count = 0;
    mixed = active_mix = true;
    hidden_count = hidden_reasons = 0;
    strcpy(playlist_name, ".");
    strcpy(folder_caption, "Up next");
    open_item();
    folder_session = mode == MUSIC || mode == VIDEO;
    if (folder_session && second && second < audio_length()) {
        if (!paused)
            audio_pause();
        if (!jump_to(second)) {
            back();
            notice = tr(UI_BAD_SEEK);
        }
    }
    return;
fail:
    active_mix = false;
    names_clear(&pool);
    free(entries);
}

static Catalog catalog;
static bool index_audio(const char *path, unsigned size)
{
    return kind(path) != MUSIC || playlist_file(path) || catalog_visit(&catalog, path, size);
}
static int by_added(const void *a, const void *b)
{
    uint32_t x = catalog.song[*(const uint16_t *)a].added,
             y = catalog.song[*(const uint16_t *)b].added;
    return x < y ? 1 : x > y ? -1 : 0;
}
static void album_art(const char *path, int x, int y)
{
    for (int i = -1; i <= 72; i++)
        for (int j = -1; j <= 72; j++)
            wall[(y + i) * 256 + x + j] = x == 92 ? 0xfec6 : 0x9ca5;
    for (int i = 0; i < 72; i++)
        for (int j = 0; j < 72; j++)
            wall[(y + i) * 256 + x + j] = 0x9041;
    bool has = !prefs.hide_covers && art_tile(path, wall, x, y);
    if (!has) {
        for (int i = 0; i < 72; i++)
            for (int j = 0; j < 72; j++) {
                int radius = (i - 36) * (i - 36) + (j - 36) * (j - 36);
                wall[(y + i) * 256 + x + j] = radius < 30     ? 0x8000
                                              : radius < 150  ? 0xef27
                                              : radius < 1000 ? (radius % 73 < 22 ? 0xaca4 : 0xa483)
                                                              : 0xb108;
            }
    }
}
static void album_shelf(bool newest)
{
    if (!allowed_library())
        return;
    char cwd[MEDIA_PATH];
    if (!getcwd(cwd, sizeof cwd) || !strchr(cwd, '/'))
        return;
    strchr(cwd, '/')[1] = 0;
    Groups albums = {0};
    Entry *entries = NULL;
    uint16_t *ids = NULL, *first = NULL;
    char chosen[MEDIA_PATH] = {0};
    unsigned max = isDSiMode() ? 12000 : 1800;
    bool cached = false;
    if (!catalog_begin(&catalog, max)) {
        notice = tr(UI_FULL);
        goto finish;
    }
    header(&top, "Music library");
    header(&bottom, "Looking for music");
    printf(" B Cancel");
    enum ScanResult state = music_begin(cwd);
    unsigned tick = 0;
    while (state == SCAN_BUSY) {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_B) {
            music_cancel();
            goto finish;
        }
        unsigned parsed = catalog.parsed;
        for (unsigned j = 0; j < 24 && state == SCAN_BUSY && parsed == catalog.parsed; j++)
            state = music_step(&prefs, 1, index_audio);
        if (!(tick++ % 8)) {
            consoleSetCursor(&bottom, 1, 6);
            printf("%u tracks   %u cached", catalog.used, catalog.matched);
        }
    }
    cached = catalog_finish(&catalog, state == SCAN_OK) && state == SCAN_OK;
    if (!catalog.used) {
        notice = tr(UI_NONE);
        goto finish;
    }
    if (!groups_init(&albums, max) || !(entries = calloc(catalog.count, sizeof *entries)) ||
        !(ids = malloc(catalog.count * sizeof *ids)) ||
        !(first = malloc(catalog.count * sizeof *first))) {
        notice = tr(UI_FULL);
        goto finish;
    }
    for (unsigned i = 0; i < catalog.count; i++) {
        Song *s = catalog.song + i;
        if (!s->seen)
            continue;
        entries[i].name = s->path;
        albums.order[i] = s->order;
        unsigned id = groups_note(&albums, i, s->album);
        if (id && albums.groups[id - 1].tracks == 1)
            first[id - 1] = i;
    }
    unsigned row = 0, group = 0, prior = 0, n = 0;
    const char *message = cached && !albums.full ? NULL : "Partial or unsaved index";
    bool redraw = true, reset = true;
    for (;;) {
        if (reset) {
            n = 0;
            if (newest || group) {
                for (unsigned i = 0; i < catalog.count; i++)
                    if (catalog.song[i].seen && (newest || albums.ids[i] == group))
                        ids[n++] = i;
                if (newest)
                    qsort(ids, n, sizeof *ids, by_added);
                else
                    groups_sort(&albums, entries, ids, n);
            } else
                n = albums.count;
            if (!n)
                break;
            reset = false;
            redraw = true;
        }
        bool tracks_view = newest || group;
        if (redraw) {
            skin_draw(wall, false, -1);
            classic_dim(wall);
            skin_draw(sub, true, -1);
            classic_dim(sub);
            const char *title = newest ? "Recently added" : group ? "Album tracks" : "Album shelf";
            header(&top, title);
            const char *path = entries[tracks_view ? ids[row] : first[row]].name;
            consoleSetCursor(&top, 1, 3);
            label(tracks_view ? display_name(path) : albums.groups[row].label, 29);
            if (!tracks_view) {
                for (int j = -1; j <= 1; j++) {
                    int at = (int)row + j;
                    if (at >= 0 && (unsigned)at < n)
                        album_art(entries[first[at]].name, 92 + 81 * j, 43);
                }
            } else
                album_art(path, 92, 43);
            consoleSetCursor(&top, 1, 17);
            printf("%u / %u   %u cached", row + 1, n, catalog.matched);
            consoleSetCursor(&top, 1, 19);
            label(tracks_view ? path : display_name(path), 29);
            header(&bottom, title);
            for (unsigned i = row / 7 * 7; i < n && i < row / 7 * 7 + 7; i++) {
                consoleSetCursor(&bottom, 1, 3 + i % 7 * 2);
                consoleSetColor(&bottom, row == i ? CONSOLE_YELLOW : CONSOLE_WHITE);
                printf("%c ", row == i ? '>' : ' ');
                if (!tracks_view)
                    printf("%3u ", albums.groups[i].tracks);
                label(tracks_view ? display_name(entries[ids[i]].name) : albums.groups[i].label,
                      tracks_view ? 27 : 23);
            }
            consoleSetColor(&bottom, CONSOLE_WHITE);
            consoleSetCursor(&bottom, 1, 17);
            if (message)
                label(message, 29);
            consoleSetCursor(&bottom, 1, 19);
            printf("A %s   Y Queue   B Back\n L/R Albums / Recently added",
                   tracks_view ? "Play" : "Open");
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT));
        if (!k)
            continue;
        message = NULL;
        redraw = true;
        if (k & KEY_B) {
            if (!group)
                break;
            group = 0;
            row = prior;
            reset = true;
        } else if (k & (KEY_L | KEY_R)) {
            newest = !newest;
            row = group = 0;
            reset = true;
        } else if (k & KEY_UP)
            row = row ? row - 1 : n - 1;
        else if (k & KEY_DOWN)
            row = (row + 1) % n;
        else if (k & KEY_LEFT)
            row = row >= 7 ? row - 7 : 0;
        else if (k & KEY_RIGHT)
            row = row + 7 < n ? row + 7 : n - 1;
        else if (k & KEY_A) {
            if (!tracks_view) {
                prior = row;
                group = row + 1;
                row = 0;
                reset = true;
                continue;
            }
            strcpy(chosen, entries[ids[row]].name);
            break;
        } else if (k & KEY_Y) {
            unsigned old = session.queue.count, total = 0;
            uint16_t list[MIX_CAPACITY];
            if (tracks_view)
                list[total++] = ids[row];
            else if (albums.groups[row].tracks <= MIX_CAPACITY - old) {
                for (unsigned j = 0; j < catalog.count; j++)
                    if (albums.ids[j] == row + 1)
                        list[total++] = j;
                groups_sort(&albums, entries, list, total);
            }
            for (unsigned j = 0; j < total; j++)
                if (!pocket_append(&session, cwd, entries[list[j]].name, false)) {
                    while (session.queue.count > old)
                        pocket_remove(&session, session.queue.count - 1);
                    break;
                }
            if (session.queue.count > old) {
                active_mix = false;
                message = "Added to queue";
            } else
                message = tr(UI_FULL);
        }
    }
finish:
    groups_free(&albums);
    free(entries);
    free(ids);
    free(first);
    catalog_free(&catalog);
    skin_draw(wall, false, -1);
    selected_row = -2;
    if (!pocket_store(&session))
        notice = problem(ISSUE_QUEUE);
    if (*chosen)
        launch_path(chosen);
}

static void inspect_media(void)
{
    if (!count || items[cursor].kind == FOLDER)
        return;
    const char *path = items[cursor].name;
    MediaInfo m;
    media_probe(path, &m);
    skin_draw(sub, true, -1);
    classic_dim(sub);
    selected_row = -2;
    header(&bottom, "Media information");
    printf(" ");
    label(display_name(path), 29);
    printf("\n\n Container  %s\n Size       %ld KiB\n", m.container ? m.container : "Unknown",
           m.bytes / 1024);
    if (m.video)
        printf(" Video      %s\n", m.video);
    if (m.width && m.height)
        printf(" Picture    %u x %u\n", m.width, m.height);
    if (m.fps10)
        printf(" Rate       %u.%u fps\n", m.fps10 / 10, m.fps10 % 10);
    if (m.audio)
        printf(" Audio      %s\n", m.audio);
    if (m.hz)
        printf(" Sample     %u Hz\n", m.hz);
    if (m.channels)
        printf(" Channels   %u\n", m.channels);
    consoleSetCursor(&bottom, 1, 15);
    consoleSetColor(&bottom, CONSOLE_YELLOW);
    label(m.advice ? m.advice : "Header only", 29);
    consoleSetColor(&bottom, CONSOLE_WHITE);
    consoleSetCursor(&bottom, 1, 18);
    printf("A Close   B Back");
    if (playlist_file(path))
        printf("\n SELECT + A   Export .argv");
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & (KEY_A | KEY_B)));
}

static void home_tabs(unsigned page)
{
    static const char *nav[] = {"Resume", "Queue", "Top", "Albums"};
    consoleSelect(&bottom);
    consoleClear();
    for (unsigned i = 0; i < 4; i++) {
        control_box(i * 64 + 2, 3, 60, 18, i == page ? 0xa9a7 : 0x98e4);
        if (i == page)
            control_box(i * 64 + 8, 20, 48, 2, 0xfec5);
        consoleSetCursor(&bottom, i * 8 + (8 - strlen(nav[i])) / 2, 1);
        consoleSetColor(&bottom, i == page ? CONSOLE_LIGHT_CYAN : CONSOLE_WHITE);
        printf("%s", nav[i]);
    }
    consoleSetColor(&bottom, CONSOLE_WHITE);
}
static void listen_home(unsigned page)
{
    if (!allowed_library()) {
        notice = tr(UI_OFF);
        return;
    }
    const char *names[] = {"Continue listening", "Up next", "Most played"};
    unsigned row = page == 1 ? session.index : 0;
    bool redraw = true;
    const char *msg = NULL;
    unsigned ids[PLAYS];
    unsigned n = 0;
    char *undo = NULL;
    unsigned undo_row = 0, old_index = 0, old_position = 0, old_bytes = 0, old_stamp = 0;
    for (;;) {
        if (redraw) {
            n = 0;
            if (page == 1)
                n = session.queue.count;
            else if (prefs.history)
                for (unsigned i = 0; i < session.count; i++) {
                    Played *r = session.recent + i;
                    if (page == 0 ? !r->second : !r->plays)
                        continue;
                    unsigned j = n++;
                    if (page == 2)
                        while (j && session.recent[ids[j - 1]].plays < r->plays) {
                            ids[j] = ids[j - 1];
                            j--;
                        }
                    ids[j] = i;
                    if (!page && n == 5)
                        break;
                }
            if (row >= n)
                row = n ? n - 1 : 0;
            skin_draw(wall, false, -1);
            classic_dim(wall);
            skin_draw(sub, true, -1);
            classic_dim(sub);
            header(&top, names[page]);
            home_tabs(page);
            consoleSelect(&top);
            if (n) {
                Played *r = page == 1 ? NULL : &session.recent[ids[row]];
                const char *path = r ? r->path : session.queue.path[row];
                TrackInfo tags = {0};
                if (kind(path) == MUSIC)
                    art_show(path, wall, &tags, !prefs.hide_covers);
                consoleSetCursor(&top, 1, 4);
                label(*tags.title ? tags.title : display_name(path), 29);
                consoleSetCursor(&top, 1, 6);
                label(tags.artist, 29);
                consoleSetCursor(&top, 1, 8);
                label(tags.album, 29);
                unsigned sec = r ? r->second : row == session.index ? session.second : 0;
                consoleSetCursor(&top, 1, 11);
                if (r && r->length && sec) {
                    unsigned progress = (uint64_t)sec * 224 / r->length;
                    for (unsigned y = 102; y < 106; y++)
                        for (unsigned x = 0; x < 224; x++)
                            wall[256 * y + 16 + x] = x < progress ? 0xfec5 : 0xa0c4;
                }
                if (sec)
                    printf("%u:%02u  ", sec / 60, sec % 60);
                if (r) {
                    if (r->plays)
                        printf("%lu %s", (unsigned long)r->plays, r->plays==1?"play":"plays");
                    else if (r->length)
                        printf("of %lu:%02lu", (unsigned long)r->length / 60,
                               (unsigned long)r->length % 60);
                } else
                    printf("%u / %u", row + 1, n);
            } else if (page != 1 && !prefs.history)
                printf(" History is off.\n Enable it in Options.");
            else if (page == 1)
                printf(
                    " Queue is empty.\n SELECT + Down adds a track.\n SELECT + Up plays it next.");
            else
                printf(" Play a track to begin.");
            consoleSelect(&bottom);
            for (unsigned i = row / 6 * 6; i < n && i < row / 6 * 6 + 6; i++) {
                unsigned y = 4 + i % 6 * 2;
                if (i == row) {
                    control_box(5, y * 8 - 3, 246, 14, 0x94e2);
                    control_box(5, y * 8 - 3, 3, 14, 0xfec5);
                }
                consoleSetCursor(&bottom, 1, y);
                consoleSetColor(&bottom, i == row ? CONSOLE_LIGHT_CYAN : CONSOLE_WHITE);
                putchar(i == row ? '>' : ' ');
                label(display_name(page == 1 ? session.queue.path[i] : session.recent[ids[i]].path),
                      28);
            }
            consoleSetColor(&bottom, CONSOLE_WHITE);
            consoleSetCursor(&bottom, 1, 17);
            if (msg)
                label(msg, 29);
            else if (undo && page == 1)
                printf("Y Undo removal");
            else if (n)
                printf("%u of %u", row + 1, n);
            consoleSetCursor(&bottom, 1, 19);
            printf("L/R Page  A Play  B Close\n X %s\n Y %s    START Albums\n SELECT Startup",
                   page == 1 ? "Remove   Left/right Move" : "Forget",
                   page == 1 ? (undo ? "Undo" : "Restart") : "Queue");
            redraw = false;
        }
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (!k)
            continue;
        redraw = true;
        msg = NULL;
        if (k & KEY_TOUCH) {
            touchPosition pt;
            touchRead(&pt);
            if (pt.py < 25) {
                unsigned tab = pt.px / 64;
                if (tab == 3)
                    k = KEY_START;
                else {
                    page = tab;
                    row = page == 1 ? session.index : 0;
                    continue;
                }
            } else if (pt.py >= 28 && pt.py < 124) {
                unsigned tapped = (row / 6) * 6 + (pt.py - 28) / 16;
                if (tapped >= n)
                    continue;
                if (row != tapped) {
                    row = tapped;
                    continue;
                }
                k = KEY_A;
            } else
                continue;
        }
        if (k & KEY_Y && page == 1 && undo) {
            if (pocket_append(&session, "/", undo, false)) {
                pocket_move(&session, session.queue.count - 1, undo_row);
                session.index = old_index;
                session.second = old_position;
                session.bytes = old_bytes;
                session.stamp = old_stamp;
                row = undo_row;
                free(undo);
                undo = NULL;
                msg = "Restored";
            } else
                msg = tr(UI_FULL);
            continue;
        }
        if (k & KEY_SELECT) {
            prefs.player_home = !prefs.player_home;
            if (!settings_save()) {
                prefs.player_home = !prefs.player_home;
                msg = issue_text(ISSUE_SETTINGS, prefs.language);
            } else
                msg = prefs.player_home ? "Boot to Listening" : "Boot to browser";
            continue;
        }
        if (k & KEY_START) {
            album_shelf(false);
            break;
        }
        if (k & KEY_B)
            break;
        if (k & (KEY_L | KEY_R)) {
            page = (page + (k & KEY_R ? 1 : 2)) % 3;
            row = page == 1 ? session.index : 0;
            continue;
        }
        if (!n)
            continue;
        if (k & KEY_UP)
            row = row ? row - 1 : n - 1;
        else if (k & KEY_DOWN)
            row = (row + 1) % n;
        else if (page == 1 && (k & (KEY_LEFT | KEY_RIGHT))) {
            int to = (int)row + ((k & KEY_LEFT) ? -1 : 1);
            if (to >= 0 && (unsigned)to < n) {
                free(undo);
                undo = NULL;
                pocket_move(&session, row, to);
                row = to;
                active_mix = false;
            }
        } else if (k & KEY_X) {
            if (page == 1) {
                free(undo);
                undo = strdup(session.queue.path[row]);
                if (!undo) {
                    msg = tr(UI_FULL);
                    continue;
                }
                undo_row = row;
                old_index = session.index;
                old_position = session.second;
                old_bytes = session.bytes;
                old_stamp = session.stamp;
                pocket_remove(&session, row);
                active_mix = false;
            } else
                pocket_forget(&session, ids[row]);
        } else if (page != 1 && (k & KEY_Y)) {
            if (pocket_append(&session, "/", session.recent[ids[row]].path, false)) {
                active_mix = false;
                free(undo);
                undo = NULL;
                msg = "Added";
            } else
                msg = tr(UI_FULL);
        } else if ((k & KEY_A) || (page == 1 && (k & KEY_Y))) {
            if (!pocket_store(&session)) {
                msg = issue_text(ISSUE_QUEUE, prefs.language);
                continue;
            }
            if (page == 1) {
                play_mix(row, !(k & KEY_Y));
            } else {
                Played *r = session.recent + ids[row];
                unsigned second = r->second;
                if (!pocket_valid(r->path, r->bytes, r->stamp) ||
                    (kind(r->path) != MUSIC && kind(r->path) != VIDEO)) {
                    msg = "File changed or missing";
                    continue;
                }
                launch_path(r->path);
                if (!page && (mode == VIDEO || mode == MUSIC) && second < audio_length()) {
                    if (!paused)
                        audio_pause();
                    if (!jump_to(second)) {
                        back();
                        notice = tr(UI_BAD_SEEK);
                    }
                }
            }
            break;
        }
    }
    free(undo);
    if (!pocket_store(&session))
        notice = problem(ISSUE_QUEUE);
    if (mode == FOLDER) {
        skin_draw(wall, false, -1);
        selected_row = -2;
    }
}

static void restore_bottom(void)
{
    videoSetModeSub(MODE_5_2D);
    int id = bgInitSub(2, BgType_Bmp16, BgSize_B16_256x256, 2, 0);
    bgSetPriority(id, 3);
    sub = bgGetGfxPtr(id);
    consoleInit(&bottom, 0, BgType_Text4bpp, BgSize_T_256x256, 12, 0, false, true);
    bottom.PrintChar = label_character;
    bgSetPriority(4, 0);
    selected_row = -2;
}

static bool wait_splash(unsigned frames)
{
    if (!frames)
        scanKeys();
    while (frames--) {
        swiWaitForVBlank();
        scanKeys();
        if (keysHeld())
            return false;
    }
    return !keysHeld();
}
static void startup_art(void)
{
    const char *paths[] = {"/moonshell-next/splash.ani", "/moonshl2/internal/splash.ani",
                           "/fishell2/internal/splash.ani"};
    consoleSelect(&bottom);
    consoleClear();
    for (unsigned i = 0; i < 3; i++)
        if (!access(paths[i], F_OK)) {
            splash_play(paths[i], sub, wait_splash);
            break;
        }
}

// Optional launch prompt. The sequence is plain configuration on the card.
static bool startup_buttons(void)
{
    const char *sequence = plugins.startup_buttons;
    bool legacy = plugins.legacy_buttons;
    if (!plugins.invalid_buttons && !*sequence)
        return true;
    const unsigned masks[] = {KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_UP,
                              KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_START, KEY_SELECT};
    const char *buttons = legacy ? "ABXYLRUD<>ST" : "ABXYLR";
    char entry[13] = {0};
    unsigned entered = 0;
    bool wrong = false;
    consoleSelect(&bottom);
    consoleClear();
    if (plugins.invalid_buttons)
        printf("\n moonshl2.ini\n [System] Password\n %s\n START %s", tr(UI_FAILED), tr(UI_EXIT));
    else if (legacy)
        printf("\n %s\n B X Y L R D-pad START SELECT\n\n\n\n A %s", tr(UI_START_KEYS), tr(UI_APPLY));
    else
        printf("\n %s\n A B X Y L R\n\n\n\n START %s", tr(UI_START_KEYS), tr(UI_EXIT));
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (keysHeld() & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_START | KEY_SELECT |
                           KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT));
    for (;;) {
        if (!plugins.invalid_buttons) {
            consoleSetCursor(&bottom, 1, 4);
            for (unsigned i = 0; i < 12; i++)
                putchar(i < entered ? '*' : !legacy && sequence[i] ? '_' : ' ');
            consoleSetCursor(&bottom, 1, 5);
            printf("%s", wrong ? tr(UI_FAILED) : "                           ");
        }
        do {
            swiWaitForVBlank();
            scanKeys();
        } while (!keysDown());
        unsigned k = keysDown();
        if (!legacy && (k & KEY_START))
            return false;
        if (plugins.invalid_buttons)
            continue;
        if (legacy && k == KEY_A) {
            entry[entered] = 0;
            if (!strcmp(entry, sequence))
                break;
            wrong = true;
            entered = 0;
            continue;
        }
        for (unsigned i = 0; buttons[i]; i++) {
            if (k != masks[i])
                continue;
            if (legacy) {
                if (entered < 8)
                    entry[entered++] = buttons[i];
                wrong = false;
            } else {
                wrong = sequence[entered] != buttons[i];
                entered = wrong ? 0 : entered + 1;
            }
        }
        if (!legacy && !sequence[entered])
            break;
    }
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (keysHeld() & ~KEY_LID);
    return true;
}

static bool jump_to(unsigned second)
{
    int delta = (int)second - (int)audio_seconds();
    if (mode == VIDEO)
        return movie_seek(delta);
    audio_seek(delta);
    return !audio_error;
}
static bool mark_name(char label[17])
{
    char text[17];
    strcpy(text, label);
    int len = strlen(text);
    bool save = false;
    videoSetModeSub(MODE_0_2D);
    if (keyboardDemoInit()) {
        consoleInit(&bottom,0,BgType_Text4bpp,BgSize_T_256x256,30,3,false,true);
        bgSetPriority(4,0);
        keyboardShow();
        header(&bottom, "Bookmark name");
        printf(" START Save   B Cancel");
        for (;;) {
            consoleSetCursor(&bottom, 1, 5);
            char field[18];snprintf(field,sizeof field,"%s_",text);printf("%-17s",field);
            swiWaitForVBlank();
            audio_update();
            scanKeys();
            int key = keyboardUpdate();
            unsigned k = keysDown();
            if (k & KEY_B)
                break;
            if ((k & KEY_START) || key == '\n') {
                strcpy(label, text);
                save = true;
                break;
            }
            if (key == DVK_BACKSPACE && len)
                text[--len] = 0;
            else if (key >= 32 && key < 127 && len < 16) {
                text[len++] = key;
                text[len] = 0;
            }
        }
        keyboardHide();
        keyboardExit();
    }
    restore_bottom();
    return save;
}
static unsigned mark_note(void)
{
    if (!note_record())
        return 0;
    header(&bottom, "Recording voice note");
    printf(" Release R to save\n B cancels   10s maximum");
    bool cancel = false;
    for (unsigned tick = 0; tick < 600; tick++) {
        swiWaitForVBlank();
        audio_update();
        scanKeys();
        if (keysDown() & KEY_B || keysHeld() & KEY_LID) {
            cancel = true;
            break;
        }
        if (!(keysHeld() & KEY_R))
            break;
        if (!(tick % 60)) {
            consoleSetCursor(&bottom, 1, 7);
            printf("%us", tick / 60);
        }
    }
    unsigned id = cancel ? 0 : note_save();
    note_close();
    return id;
}

static void chapter_menu(const char *path)
{
    Chapters *chapters = malloc(sizeof *chapters);
    if (!chapters)
        return;
    unsigned length = audio_length();
    if (!chapters_load(chapters, path, length)) {
        chapters->count = 1;
        chapters->list[0] = (Chapter){0, "Entire track"};
        if (cue_count && cursor >= 0 && (unsigned)cursor < cue_count) {
            chapters->count = 0;
            for (unsigned i = 0; i < cue_count; i++)
                if (!strcmp(items[i].name, items[cursor].name) && cue_start[i] < length) {
                    Chapter *ch = &chapters->list[chapters->count++];
                    ch->second = cue_start[i];
                    snprintf(ch->title, sizeof ch->title, "Chapter %u", i + 1);
                }
            if (!chapters->count) {
                chapters->count = 1;
                chapters->list[0] = (Chapter){0, "Entire track"};
            }
        }
    }
    unsigned row = chapter_at(chapters, audio_seconds());
    bool redraw = true;
    for (;;) {
        if (redraw) {
            header(&bottom, "Chapters");
            for (unsigned i = row / 6 * 6; i < chapters->count && i < row / 6 * 6 + 6; i++) {
                consoleSetCursor(&bottom, 1, 4 + i % 6 * 2);
                consoleSetColor(&bottom, i == row ? CONSOLE_YELLOW : CONSOLE_WHITE);
                unsigned t = chapters->list[i].second;
                printf("%c%u:%02u ", row == i ? '>' : ' ', t / 60, t % 60);
                label(chapters->list[i].title, 20);
            }
            consoleSetColor(&bottom, CONSOLE_WHITE);
            consoleSetCursor(&bottom, 1, 17);
            if (chapter_stop)
                printf("Stop at %u:%02u", chapter_stop / 60, chapter_stop % 60);
            printf("\n A Jump  B Back\n X Stop after chapter\n Y Cancel stop");
            redraw = false;
        }
        swiWaitForVBlank();
        audio_update();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN));
        if (!k)
            continue;
        redraw = true;
        if (k & KEY_B)
            break;
        if (k & KEY_UP)
            row = row ? row - 1 : chapters->count - 1;
        if (k & KEY_DOWN)
            row = (row + 1) % chapters->count;
        if (k & KEY_Y)
            chapter_stop = 0;
        if (k & KEY_X) {
            unsigned end = row + 1 < chapters->count ? chapters->list[row + 1].second : length;
            if (end > audio_seconds()) {
                chapter_stop = end;
                loop_start = loop_end = -1;
                planned_cursor = -1;
                if (mode == MUSIC)
                    audio_plan(NULL, -1);
            }
        }
        if (k & KEY_A) {
            unsigned sec = chapters->list[row].second;
            if (sec >= chapter_stop)
                chapter_stop = 0;
            loop_start = loop_end = -1;
            planned_cursor = -1;
            jump_to(sec);
            break;
        }
    }
    free(chapters);
}

static void playback_marks(void)
{
    char full[MEDIA_PATH];
    const char *name = items[cursor].name;
    const char *path = strchr(name, '/');
    if (!path || (*name != '/' && !strchr(name, ':')))
        path = absolute_item(name, full) ? strchr(full, '/') : NULL;
    if (!path)
        return;
    bool resume = !paused;
    if (resume)
        audio_pause();
    music_keys_state = (MusicKeys){0};
    Marks m;
    marks_read(path, &m);
    unsigned row = 0;
    const char *message = NULL;
    bool repaint = true;
    for (;;) {
        if (repaint) {
            dmaFillHalfWords(0x8000, sub, 256 * 192 * 2);
            header(&bottom, "Bookmarks");
            unsigned now = audio_seconds();
            printf(" Now %u:%02u\n", now / 60, now % 60);
            for (unsigned i = 0; i < 4; i++) {
                printf("\n %c %u   ", i == row ? '>' : ' ', i + 1);
                if (m.time[i])
                    printf("%u:%02u", (unsigned)(m.time[i] - 1) / 60, (unsigned)(m.time[i] - 1) % 60);
                else
                    printf("--:--");
                printf(" %s%s", m.label[i], m.voice[i] ? " *" : "");
            }
            printf("\n\n A Jump   X Save   B Back\n Y Set A / B / clear\n L Name    Hold R to "
                   "record\n SELECT Play note\n START Chapters\n Left -10s    Right +30s\n");
            if (loop_start >= 0)
                printf(" A %ds ", loop_start);
            if (loop_end >= 0)
                printf(" B %ds", loop_end);
            printf("\n %s", message ? message : "");
            repaint = false;
        }
        swiWaitForVBlank();
        audio_update();
        scanKeys();
        unsigned key = keysDown();
        if (!key)
            continue;
        if (key & KEY_B)
            break;
        repaint = true;
        message = NULL;
        unsigned now = audio_seconds();
        note_close();
        if (key & KEY_START) {
            chapter_menu(path);
            continue;
        }
        if (key & (KEY_LEFT | KEY_RIGHT)) {
            unsigned to = key & KEY_LEFT ? (now > 10 ? now - 10 : 0) : now + 30;
            if (to >= audio_length())
                to = audio_length() - 1;
            if (!jump_to(to)) {
                back();
                notice = tr(UI_BAD_SEEK);
                return;
            }
            continue;
        }
        if (key & (KEY_L | KEY_R | KEY_SELECT)) {
            if (!m.time[row]) {
                message = "Save a position first";
                continue;
            }
            Marks copy = m;
            if (key & KEY_SELECT) {
                message = note_open(copy.voice[row]) ? "Playing note" : "No note";
                continue;
            }
            if (key & KEY_L) {
                if (!mark_name(copy.label[row]))
                    continue;
            } else {
                unsigned id = mark_note();
                if (!id) {
                    message = "No recording saved";
                    continue;
                }
                copy.voice[row] = id;
            }
            if (marks_save(path, &copy)) {
                m = copy;
                message = "Saved";
            } else
                message = issue_text(ISSUE_MARK, prefs.language);
            continue;
        }
        if (key & (KEY_UP | KEY_DOWN))
            row = (row + ((key & KEY_UP) ? 3 : 1)) % 4;
        else if (key & KEY_X) {
            Marks copy = m;
            copy.time[row] = now + 1;
            if (mode == VIDEO) {
                copy.video = video_delay;
                copy.captions = subtitle_delay;
            }
            if (marks_save(path, &copy)) {
                m = copy;
                message = "Saved";
            } else
                message = issue_text(ISSUE_MARK, prefs.language);
        } else if (key & KEY_Y) {
            if (loop_end >= 0)
                loop_start = loop_end = -1;
            else if (loop_start < 0) {
                chapter_stop = 0;
                loop_start = now;
                if (mode == MUSIC)
                    audio_plan(NULL, -1);
            } else if ((int)now <= loop_start || now >= audio_length()) {
                loop_start = -1;
                message = "Invalid end. A cleared";
                planned_cursor = -1;
                continue;
            } else
                loop_end = now;
            planned_cursor = -1;
            break;
        } else if ((key & KEY_A) && m.time[row]) {
            if (m.time[row] > audio_length()) {
                message = "Outside track";
                continue;
            }
            if (mode == VIDEO) {
                video_delay = m.video;
                subtitle_delay = m.captions;
            }
            loop_start = loop_end = -1;
            planned_cursor = -1;
            if (!jump_to(m.time[row] - 1)) {
                back();
                notice = tr(UI_BAD_SEEK);
                return;
            }
            break;
        }
    }
    note_close();
    if (resume)
        audio_pause();
    queue_dirty = true;
    selected_row = -2;
    consoleSelect(&bottom);
    consoleClear();
}

static bool checkpoint(void)
{
    if (active_mix || live_order)
        return true;
    if (mode != MUSIC || !prefs.resume_music || plugins.children || tracks || audio_error)
        return true;
    char path[MEDIA_PATH];
    const char *name = items[cursor].name;
    if (!*playlist_name && !absolute_item(name, path))
        return false;
    const char *local = strchr(*playlist_name ? name : path, '/');
    return local && resume_music_store(local, audio_seconds());
}

static bool restore_song(void)
{
    char path[MEDIA_PATH], folder[MEDIA_PATH];
    unsigned second;
    const char *name;
    if (!prefs.resume_music || plugins.children || prefs.lock_folder ||
        !resume_music_read(path, &second) || !split_media_path(path, folder, &name) ||
        kind(name) != MUSIC || playlist_file(name) || chdir(folder))
        return false;
    scan(name);
    if (!count || !is_song(cursor) || strcasecmp(items[cursor].name, name))
        return false;
    restoring = true;
    open_item();
    restoring = false;
    if (mode != MUSIC)
        return false;
    if (second && second < audio_length())
        audio_seek(second);
    if (audio_error) {
        notice = audio_error;
        back();
        return false;
    }
    resume_music_clear();
    return true;
}

static bool select_storage(StorageRequest *request)
{
    // Ordinary launches keep the SDK's choice and working directory. Only
    // inspect the other device on an explicit request from the user.
    scanKeys();
    if (!request->root && !request->media && isDSiMode() && (keysHeld() & KEY_SELECT)) {
        const char *failed = NULL;
        for (;;) {
            header(&bottom, "MoonShell-next");
            printf("\n A      DSi SD      sd:/\n B      Flashcart   fat:/\n START  Default");
            if (failed)
                printf("\n\n Cannot open %s", failed);
            unsigned k;
            do {
                swiWaitForVBlank();
                scanKeys();
                k = keysDown();
            } while (!(k & (KEY_A | KEY_B | KEY_START)));
            do {
                swiWaitForVBlank();
                scanKeys();
            } while (keysHeld() & (KEY_A | KEY_B | KEY_START | KEY_SELECT));
            if (k & KEY_START)
                break;
            const char *root = k & KEY_A ? "sd:/" : "fat:/";
            if (!chdir(root)) {
                request->root = root;
                break;
            }
            failed = root;
        }
    } else if (request->root) {
        bool sd = !strcmp(request->root, "sd:/");
        if (sd && !isDSiMode()) {
            header(&bottom, "DSi SD unavailable");
            printf(" Launch in DSi mode.");
            return false;
        }
        if (chdir(request->root)) {
            header(&bottom, "Storage unavailable");
            printf(" Cannot open %s", request->root);
            return false;
        }
    }
    char cwd[MEDIA_PATH];
    if (!getcwd(cwd, sizeof cwd) ||
        (strncasecmp(cwd, "sd:/", 4) && strncasecmp(cwd, "fat:/", 5)) ||
        (request->root && strncasecmp(cwd, request->root, strlen(request->root)))) {
        header(&bottom, "Storage unavailable");
        printf(" Check SD or flashcart.");
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    // The AAC filter bank alone needs 8 KiB. Leave main RAM below the
    // DTCM stack free before the filesystem and decoder heaps can grow.
    bool stack_room = reduceHeapSize(64 * 1024) == 0;
    videoSetMode(MODE_0_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    restore_bottom();
    header(&bottom, "Opening storage");
    StorageRequest request;
    mm_ds_system sys = {.fifo_channel = FIFO_MAXMOD};
    if (!stack_room)
        printf(" Cannot reserve stack space");
    else if (!storage_request(argc, argv, &request))
        printf(" Invalid storage path");
    else if (!fatInitDefault())
        printf(" No FAT volume mounted");
    else if (!mmInit(&sys))
        printf(" Audio startup failed");
    else if (select_storage(&request)) {
        if (!request.media)
            startup_art();
        if (argc > 0) {
            self_path = argv[0];
            return_target(argv[0]);
        }
        settings_load();
        bool direct = request.media != NULL || request.action != OPEN_MEDIA;
        bool setup = settings_setup_needed(false, false);
        StableLocation location;
        bool imported = setup && !prefs.repeat_setup && stable_load(&prefs, &location);
        reader_language(prefs.language);
        plugins_load();
        hidden_load();
        if (!startup_buttons())
            return 0;
        if (!plugins.children)
            discover_apps();
        if (plugins.children) {
            prefs.compact_browser = true;
            prefs.show_hidden = false;
            prefs.hide_system = true;
            prefs.history = false;
        }
        skin_cache(plugins.cache_wall);
        large = prefs.double_rows;
        if ((!prefs.skin[0] || !skin_load(prefs.skin)) &&
            !skin_load("/moonshell-next/default.skn") && !skin_load("/fishell2/skins/default.skn"))
            skin_load("/moonshl2/internal/default.skn");
        restore_top();
        if (setup && !imported && !direct && !plugins.children)
            initial_setup();
        large = prefs.double_rows;
        if (!plugins.children && !pocket_load(&session))
            notice = "Queue could not be loaded";
        wallpaper_load();
        skin_wallpaper(wallpaper_get());
        update_rows();
        bool resumed = !direct && restore_song();
        if (direct) {
            if (request.media) {
                bool play = request.action == PLAY_LIST && playlist_file(request.media) &&
                            allowed_library();
                if (request.action == PLAY_LIST && !play) {
                    scan(NULL);
                    notice = tr(UI_BAD_PATH);
                } else {
                    launch_path(request.media);
                    if (play && mode == FOLDER && *playlist_name && count) {
                        open_item();
                        folder_session = mode == MUSIC || mode == VIDEO;
                    }
                }
            } else {
                chdir("/");
                scan(NULL);
            }
        } else if (resumed) {
            // The loaded track stays paused until the user presses A.
        } else if (imported && !plugins.children && *location.folder && !chdir(location.folder))
            scan(location.selection);
        else {
            chdir("/");
            scan(NULL);
        }
        if (!direct && !resumed && !plugins.children && prefs.boot_check && !plugins.disk_off) {
            Alignment result = alignment_probe(plugins.disk_skip_half);
            if (result == ALIGN_ERROR || result == ALIGN_MISSING)
                notice = result == ALIGN_ERROR ? tr(UI_READ_ERROR) : "chk16bit.bin?";
        }
        keysSetRepeat(plugins.repeat_delay, plugins.repeat_rate);
        if (!resumed && mode == FOLDER && allowed_library() &&
            (request.action >= OPEN_QUEUE || (!direct && prefs.player_home))) {
            if (request.action == OPEN_ALBUMS)
                album_shelf(false);
            else
                listen_home(request.action == OPEN_QUEUE ? 1 : 0);
        } else if (!resumed && open_recent_on_start(&prefs, plugins.children, direct)) {
            draw();
            recents(true);
        }
        draw();
        unsigned second = 0, last_remaining = 0;
        unsigned sample_tick = 0, select_hold = 0, file_hold = 0;
        unsigned pending_page = 0;
        CarSupply supply = {0};
        uint64_t idle_since = systemCounterGetTicks();
        for (;;) {
            // A skipped reference picture needs no display refresh. Poll input
            // and service sound before advancing the next overdue picture.
            if (mode != VIDEO || paused || movie_wait_for_refresh())
                swiWaitForVBlank();
            if (mode == VIDEO)
                movie_vblank();
            scanKeys();
            if (sample_tick % 60 == 0)
                file_clock();
            if (++sample_tick % 30 == 0)
                heap_sample();
            // Seeking can involve many SD reads. A held direction must not queue
            // another seek when the previous one completes. Keep volume repeat.
            unsigned repeat = KEY_UP | KEY_DOWN;
            if (queue || (mode != MUSIC && mode != VIDEO))
                repeat |= KEY_LEFT | KEY_RIGHT;
            unsigned k = keysDown() | (keysDownRepeat() & repeat);
            if (library.active) {
                idle_since = systemCounterGetTicks();
                if (library_tick(k))
                    continue;
            }
            if (mode == MUSIC && prefs.lid_music && !plugins.car_supply && (keysHeld() & KEY_LID)) {
                if (!blank_music) {
                    blank_music = true;
                    setBrightness(3, -16);
                    powerOff(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
                }
                k = 0;
            }
            if (plugins.car_supply && mode == MUSIC) {
                bool connected = supply.connected;
                if (!(sample_tick % 60))
                    connected = (getBatteryLevel() & BATTERY_CHARGER_CONNECTED) != 0;
                CarAction action = car_update(&supply, systemCounterGetTicks(), BUS_CLOCK / 64,
                                              connected, keysHeld() & KEY_LID, k & ~KEY_LID, !paused);
                if (action == CAR_PAUSE) {
                    wake_list();
                    wake_controls();
                    if (supply.resume)
                        audio_pause();
                    powerOff(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
                }
                if (action == CAR_OFF) {
                    back();
                    systemShutDown();
                    return 0;
                }
                if (action == CAR_RESTORE) {
                    powerOn(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
                    if (supply.resume)
                        audio_pause();
                    draw();
                    continue;
                }
                if (supply.waiting) {
                    audio_update();
                    continue;
                }
            } else {
                supply = (CarSupply){0};
            }
            if (!locked && blank_music && (k || (keysUp() & KEY_LID))) {
                wake_list();
                k = 0;
            }
            if (plugins.idle_seconds || prefs.clock_delay) {
                uint64_t now = systemCounterGetTicks();
                bool active = mode != FOLDER || keysHeld() || k || motion.speed;
                enum BrowserIdle event = browser_idle(&idle_since, now, BUS_CLOCK / 64,
                                                      plugins.idle_seconds, prefs.clock_delay, active);
                if (event == IDLE_POWER_OFF) {
                    browser_display(false);
                    systemShutDown();
                    return 0;
                }
                if (event == IDLE_CLOCK) {
                    if (!standby_clock(true, idle_since)) {
                        systemShutDown();
                        return 0;
                    }
                    idle_since = systemCounterGetTicks();
                    draw();
                    continue;
                }
            }
            // Delay shoulder paging until release so R+A, L+R+A and SELECT
            // shortcuts retain the original selection even in a long folder.
            if (mode == FOLDER && !prefs.compact_browser && !plugins.children) {
                unsigned held = keysHeld();
                if ((k == KEY_L || k == KEY_R) && held == k) {
                    pending_page = k;
                    k = 0;
                } else if ((held & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) {
                    pending_page = 0;
                    k &= ~(KEY_L | KEY_R);
                } else if (k || (held & ~pending_page)) {
                    pending_page = 0;
                } else if (pending_page && !held) {
                    k = pending_page;
                    pending_page = 0;
                }
            } else
                pending_page = 0;
            if (mode == FOLDER && plugins.swap_browser) {
                if ((k & KEY_TOUCH) && swapped) {
                    touch_browser = true;
                    browser_display(false);
                    motion = (Flick){0};
                    continue;
                }
                if (k & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R))
                    touch_browser = false;
                if (k & (KEY_A | KEY_SELECT | KEY_START))
                    browser_display(false);
            }
            if (k || keysHeld() || mode != FOLDER)
                motion = (Flick){0};
            if (motion.speed) {
                int step = flick_step(&motion, list_pitch(rows));
                if (step) {
                    int next = cursor + step;
                    if (next < 0 || next >= count)
                        motion = (Flick){0};
                    cursor = next < 0 ? 0 : next >= count ? count - 1 : next;
                    draw();
                }
            }
            if (mode != MUSIC) {
                locked = false;
                unlock = 0;
            }
            if (locked) {
                if (!blank_music) {
                    blank_music = true;
                    setBrightness(3, -16);
                    powerOff(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
                }
                if (k & (KEY_L | KEY_R))
                    audio_volume(k & KEY_L ? -4 : 4);
                if (keysHeld() & KEY_START) {
                    if (++unlock >= 60) {
                        locked = false;
                        unlock = 0;
                        wake_list();
                        wake_controls();
                        draw();
                    }
                } else
                    unlock = 0;
                k = 0;
            }
            k = filter_idle(k);
            if (mode == MUSIC && queue && allowed_library() && !mixer_open && !spectrum.active &&
                !live_editor) {
                bool adding = (keysHeld() & KEY_R) && (k & (KEY_A | KEY_B));
                if (adding || ((keysHeld() & KEY_L) && (k & KEY_SELECT))) {
                    bool ok = !adding || enqueue_selection(k & KEY_A);
                    if (!adding && active_mix && !live_order) {
                        // Editing an already queued track must target this occurrence.
                        session.index = mix_order[cursor];
                        session.second = session.bytes = session.stamp = 0;
                        audio_plan(NULL, -1);
                        planned_cursor = -1;
                        folder_session = live_order = true;
                    }
                    music_keys_state = (MusicKeys){0};
                    if (ok) {
                        live_editor = true;
                        sample_tick = 0;
                    } else {
                        consoleSelect(&bottom);
                        consoleSetCursor(&bottom, 1, 22);
                        printf("Cannot queue this item");
                    }
                    k = 0;
                }
            }
            unsigned editor_key = live_editor ? k : 0;
            if (live_editor)
                k = 0;
            if (mode == MUSIC && queue && !plugins.children && !mixer_open && !spectrum.active &&
                (keysHeld() & KEY_R) && (k & KEY_SELECT)) {
                if (!timed_text)
                    timed_text = captions_open(items[cursor].name);
                spectrum = (Spectrum){.active = true};
                music_keys_state = (MusicKeys){0};
                follow = -1;
                sample_tick = 0;
                k = 0;
            }
            unsigned scope_key = spectrum.active ? k : 0;
            if (spectrum.active)
                k = 0;
            if (mode == MUSIC && queue && !plugins.children && !mixer_open && (k & KEY_X) &&
                (keysHeld() & KEY_L)) {
                profile_message = NULL;
                mixer_open = live_mix.meter = true;
                music_keys_state = (MusicKeys){0};
                k = 0;
                sample_tick = 0;
            }
            unsigned panel_key = mixer_open ? k : 0;
            if (mixer_open)
                k = 0;
            else if (mode == MUSIC && !(keysHeld() & (KEY_L | KEY_R)) && !plugins.children)
                k = music_buttons(k, prefs.music_buttons, KEY_A, KEY_B, KEY_X, KEY_Y);
            if (mode == FOLDER && count && !plugins.children && (keysHeld() & KEY_SELECT) &&
                (k & KEY_B)) {
                file_hold = select_hold = pending_page = 0;
                browser_display(false);
                inspect_media();
                draw();
                idle_since = systemCounterGetTicks();
                continue;
            }
            if (mode == FOLDER && allowed_library() && (keysHeld() & KEY_SELECT) && (k & KEY_A) &&
                count && playlist_file(items[cursor].name)) {
                static char created[48];
                char full[MEDIA_PATH];
                file_hold = select_hold = pending_page = 0;
                browser_display(false);
                notice = absolute_item(items[cursor].name, full) &&
                                 playlist_shortcut(self_path, full, created)
                             ? created
                             : "Requires SD launch path";
                if (notice == created) {
                    scan(strrchr(full, '/') + 1);
                    notice = created;
                }
                draw();
                continue;
            }
            if (mode == FOLDER && !plugins.children && (keysHeld() & KEY_SELECT) &&
                (k & (KEY_UP | KEY_DOWN | KEY_RIGHT | KEY_LEFT))) {
                file_hold = select_hold = pending_page = 0;
                browser_display(false);
                notice = NULL;
                if (k & (KEY_RIGHT | KEY_LEFT))
                    listen_home(k & KEY_LEFT ? 1 : 0);
                else if (!add_item(cursor, k & KEY_UP))
                    notice = "Select a playable file";
                else if (!pocket_store(&session))
                    notice = problem(ISSUE_QUEUE);
                else
                    notice = k & KEY_UP ? "Play next" : "Added to queue";
                idle_since = systemCounterGetTicks();
                draw();
                continue;
            }
            if (mode == FOLDER && !plugins.children && (k & (KEY_X | KEY_Y)) &&
                (keysHeld() & KEY_SELECT)) {
                file_hold = select_hold = pending_page = 0;
                browser_display(false);
                notice = NULL;
                if (k & KEY_X)
                    begin_stock_queue();
                else
                    search_music();
                idle_since = systemCounterGetTicks();
                draw();
                continue;
            }
            if (file_hold || (k & KEY_A)) {
                bool eligible = mode == FOLDER && count && !plugins.children &&
                                !prefs.compact_browser && !error_visible &&
                                (items[cursor].kind == TEXT || items[cursor].kind == IMAGE ||
                                 items[cursor].kind == VIDEO);
                unsigned before = file_hold;
                unsigned held = keysHeld();
                enum FilePress action = classic_press(&file_hold, eligible && k == KEY_A,
                                                      held & KEY_A, !eligible || (held & ~KEY_A));
                if (action == PRESS_WAIT) {
                    if (before != file_hold && file_hold % 5 == 0) {
                        draw();
                        int pitch = list_pitch(rows);
                        skin_hold(sub, 218, cursor * pitch - scroll_y + pitch / 2, file_hold / 5 - 1);
                    }
                    continue;
                }
                if (action == PRESS_OPTIONS) {
                    notice = NULL;
                    draw();
                    held_item();
                    idle_since = systemCounterGetTicks();
                    draw();
                    continue;
                }
                if (action == PRESS_CANCEL && before)
                    draw();
                if (action == PRESS_OPEN)
                    k |= KEY_A;
            }
            if (mode == FOLDER && !plugins.children) {
                if ((k & KEY_SELECT) && !(keysHeld() & ~KEY_SELECT))
                    select_hold = 1;
                if (select_hold) {
                    if (keysHeld() & ~KEY_SELECT)
                        select_hold = 0;
                    else if (!(keysHeld() & KEY_SELECT)) {
                        select_hold = 0;
                        k |= KEY_SELECT;
                    } else {
                        if (++select_hold == 181) {
                            select_hold = 0;
                            notice = capture_browser();
                            draw();
                        }
                        continue;
                    }
                }
            } else
                select_hold = 0;
            if (mode == IMAGE && !plugins.children && !prefs.compact_browser && count &&
                (k & KEY_SELECT) && memo_name(items[cursor].name)) {
                char name[MEDIA_PATH];
                snprintf(name, sizeof name, "%s", items[cursor].name);
                back();
                memo_editor(name);
                draw();
                continue;
            }
            if ((mode == VIDEO || mode == MUSIC) && !plugins.children && audio_length() &&
                (k & KEY_Y) && (mode == VIDEO || (queue && (keysHeld() & KEY_L)))) {
                playback_marks();
                draw();
                continue;
            }
            if ((mode == MUSIC || mode == VIDEO) && chapter_stop && !paused &&
                audio_milliseconds() / 1000 >= chapter_stop) {
                chapter_stop = 0;
                back();
                notice = tr(UI_TIMER_END);
                draw();
                continue;
            }
            if ((mode == VIDEO || mode == MUSIC) && loop_end >= 0 && !paused &&
                audio_seconds() >= (unsigned)loop_end) {
                if (!jump_to(loop_start)) {
                    back();
                    notice = tr(UI_BAD_SEEK);
                    draw();
                    continue;
                }
            }
            bool menu_exit = false;
            if (mode == FOLDER && count && !plugins.children && !prefs.compact_browser &&
                (k & KEY_SELECT) && !(keysHeld() & (KEY_L | KEY_R))) {
                notice = NULL;
                menu_exit = quick_menu();
                if (!menu_exit) {
                    idle_since = systemCounterGetTicks();
                    draw();
                    continue;
                }
            }
            if (menu_exit || (k & KEY_START)) {
                if (mode == IMAGE && !prefs.compact_browser && !plugins.children) {
                    browser_display(false);
                    wallpaper_prompt(false);
                    slide_reset();
                    draw();
                    continue;
                }
                if (!menu_exit && mode == FOLDER && !prefs.compact_browser && !plugins.children && !system_menu()) {
                    idle_since = systemCounterGetTicks();
                    skin_draw(wall, false, -1);
                    draw();
                    continue;
                }
                if (!checkpoint()) {
                    back();
                    notice = problem(ISSUE_RESUME);
                    draw();
                    continue;
                }
                back();
                if (plugins.debug_log) {
                    char filename[16];
                    if (!performance_save(filename)) {
                        notice = problem(ISSUE_REPORT);
                        draw();
                        plugins.debug_log = false;
                        continue;
                    }
                }
                return 0;
            }
            if (mode != VIDEO && mode != MUSIC) {
                stop_timer.choice = 0;
            } else if (stop_timer.choice) {
                unsigned left = remaining_seconds();
                if (!left) {
                    back();
                    notice = tr(UI_TIMER_END);
                    draw();
                    continue;
                }
                if (mode == VIDEO && left != last_remaining) {
                    last_remaining = left;
                    video_panel();
                } else if (!queue && left != last_remaining) {
                    last_remaining = left;
                    consoleSelect(&bottom);
                    consoleSetCursor(&bottom, 1, 22);
                    printf("SELECT %-12s %02u:%02u", tr(UI_TIMER), left / 60, left % 60);
                }
            }
            if (mode == VIDEO) {
                // Honor Back before a late picture polls B during catch-up.
                if (k & KEY_B) {
                    notice = NULL;
                    back();
                    draw();
                    continue;
                }
                bool playing = audio_update();
                // A movie opened paused still needs its first display frame.
                int64_t clock = (int64_t)audio_milliseconds() - video_delay;
                if (!playing || ((!paused || !timing.pictures) &&
                                 !movie_update(clock > 0 ? (unsigned)clock : 0))) {
                    // Catch-up decoding can drain the remaining audio inside
                    // movie_service after the initial update succeeded.
                    if (playing && audio_finished())
                        playing = false;
                    completed = !playing && !audio_error;
                    notice = playing && !audio_error && movie_issue != ISSUE_CANCEL
                                 ? problem(movie_issue) : audio_error;
                    if (!chapter_stop && !playing && !audio_error && mixed && play_order() != ONCE)
                        skip(1, false);
                    else
                        back();
                    draw();
                    continue;
                }
            }
            if (mode == MUSIC) {
                plan_music();
                bool alive = audio_update();
                int joined = audio_changed();
                if (joined >= 0)
                    joined_song(joined);
                if (alive && !paused && loop_start < 0 && (unsigned)cursor + 1 < cue_count &&
                    !strcmp(items[cursor].name, items[cursor + 1].name) &&
                    cue_start[cursor + 1] > cue_start[cursor] &&
                    audio_seconds() >= cue_start[cursor + 1])
                    alive = false;
                if (!alive) {
                    completed = !audio_error;
                    if (!chapter_stop && !audio_error && play_order() != ONCE)
                        skip(1, false);
                    else {
                        notice = audio_error;
                        back();
                    }
                    draw();
                    continue;
                }
                if (live_editor) {
                    if (blank_music || keysHeld() & KEY_LID)
                        live_close();
                    else
                        live_queue_input(editor_key, sample_tick);
                    continue;
                }
                if (spectrum.active) {
                    if (blank_music || keysHeld() & KEY_LID)
                        close_scope();
                    else
                        scope_panel(scope_key, sample_tick);
                    continue;
                }
                if (mixer_open) {
                    if (blank_music || keysHeld() & KEY_LID) {
                        mixer_open = live_mix.meter = false;
                        queue_dirty = true;
                    } else
                        mixer_panel(panel_key, sample_tick);
                    continue;
                }
                if (locked)
                    continue;
                if (second != audio_seconds() ||
                    (timed_text && queue && !(++cue_tick % 3) &&
                     current_cue != captions_at(audio_milliseconds()))) {
                    second = audio_seconds();
                    if (!queue && !midi_length() &&
                        light_refresh(&timing, plugins.slow_disk, plugins.full_draw)) {
                        // Keep both time displays and progress live. Leave the
                        // static labels and blended transport art untouched.
                        consoleSelect(&top);
                        consoleSetCursor(&top, 1, 9);
                        printf("%s  %02u:%02u", tr(paused ? UI_PAUSED : UI_ONE), second / 60, second % 60);
                        consoleSelect(&bottom);
                        playback_progress(second, audio_length());
                    } else
                        draw();
                }
            }
            if (mode == VIDEO) {
                bool expired = video_message_frames && !--video_message_frames;
                bool changed = subtitle_update((int64_t)audio_milliseconds() - subtitle_delay);
                unsigned elapsed = audio_milliseconds() / 1000;
                if (expired || (subtitles && changed) || second != elapsed) {
                    second = elapsed;
                    video_panel();
                }
            }
            if (mode == MUSIC && !(sample_tick % 4))
                stereo_meters();
            if (queue) {
                if (!prefs.compact_browser)
                    music_list_input(k);
                else if (k) {
                    queue_input(k);
                    draw();
                }
                continue;
            }
            if (mode == MUSIC || mode == VIDEO) {
                if (k & KEY_TOUCH)
                    k = media_key();
            }
            if (mode == FOLDER && !library.active && count && !error_visible &&
                !prefs.hide_thumbnails && !motion.speed && !keysHeld() && !k) {
                // Avoid competing with input. Only the selected item may use the
                // small full-image fallback. Other rows need a banner or preview.
                if (preview_idle < 30 && ++preview_idle == 30 &&
                    (items[cursor].kind == IMAGE || items[cursor].kind == VIDEO)) {
                    if (prefs.compact_browser)
                        skin_clear_clock(wall);
                    preview_visible =
                        picture_preview(items[cursor].name, wall, !prefs.compact_browser, cursor);
                    if (!preview_visible)
                        file_clock();
                    else if (!prefs.compact_browser) {
                        consoleSelect(&top);
                        consoleClear();
                        thumb_row(sub, cursor * list_pitch(rows) - scroll_y, large, cursor);
                    }
                } else if (!prefs.compact_browser && preview_idle >= 30 && !(sample_tick % 6)) {
                    int pitch = list_pitch(rows);
                    for (int i = scroll_y / pitch; i < count && i * pitch - scroll_y < 192; i++) {
                        Entry *entry = &items[i];
                        if (entry->kind != IMAGE && entry->kind != VIDEO && entry->kind != APP)
                            continue;
                        if (thumb_prepare(i, entry->name)) {
                            thumb_row(sub, i * pitch - scroll_y, large, i);
                            break;
                        }
                    }
                }
            }
            if (mode == IMAGE && next_slide) {
                if (keysHeld() || k)
                    slide_reset();
                else if (systemCounterGetTicks() >= next_slide) {
                    next_slide = 0;
                    k = KEY_R;
                }
            }
            k = swipe(k);
            if (mode == IMAGE && !plugins.children && !prefs.compact_browser && (k & KEY_SELECT)) {
                notice = NULL;
                picture_options();
                draw();
                continue;
            }
            if (pen(k)) {
                idle_since = systemCounterGetTicks();
                draw();
            }
            k &= ~KEY_TOUCH;
            if (!k)
                continue;
            notice = NULL;
            if (mode == FOLDER) {
                if(k & (KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT))
                    menu_click(prefs.menu_click);
                browser(k);
                idle_since = systemCounterGetTicks();
            }
            else if (k & KEY_B)
                back();
            else if (mode == MUSIC && plugins.car_supply && (k & KEY_SELECT))
                output_side = (output_side + 1) % 3;
            else if ((mode == VIDEO || mode == MUSIC) && (k & KEY_SELECT))
                sleep_cycle(&stop_timer, systemCounterGetTicks());
            else if (mode == VIDEO) {
                if (k & KEY_A)
                    audio_pause();
                if (k & (KEY_UP | KEY_DOWN))
                    audio_volume(k & KEY_UP ? 4 : -4);
                unsigned held = keysHeld();
                if (k & KEY_X) {
                    subtitles = !subtitles;
                    snprintf(video_message, sizeof video_message, "SRT %s",
                             subtitles ? "on" : "off");
                    video_message_frames = 60;
                }
                if ((k & (KEY_LEFT | KEY_RIGHT)) && (held & (KEY_L | KEY_R))) {
                    bool picture = held & KEY_L;
                    int *delay = picture ? &video_delay : &subtitle_delay;
                    *delay += k & KEY_LEFT ? -100 : 100;
                    if (*delay > 5000)
                        *delay = 5000;
                    if (*delay < -5000)
                        *delay = -5000;
                    snprintf(video_message, sizeof video_message, "%s %+d ms",
                             picture ? "Video" : "SRT", *delay);
                    video_message_frames = 60;
                } else if ((k & (KEY_LEFT | KEY_RIGHT)) && !movie_seek(k & KEY_LEFT ? -5 : 5)) {
                    back();
                    notice = (REG_KEYINPUT & KEY_B) ? tr(UI_BAD_SEEK) : tr(UI_CANCEL);
                }
            } else if (mode == MUSIC) {
                if (k & KEY_Y) {
                    browse_music(false);
                    draw();
                    continue;
                }
                if (k & KEY_A)
                    audio_pause();
                if (k & KEY_X)
                    change_order();
                if (k & (KEY_LEFT | KEY_RIGHT))
                    audio_seek(k & KEY_LEFT ? -5 : 5);
                else if (k & (KEY_UP | KEY_DOWN))
                    audio_volume(k & KEY_UP ? 4 : -4);
                else if (k & (KEY_L | KEY_R))
                    skip(k & KEY_L ? -1 : 1, true);
            } else if (mode == IMAGE) {
                if (k & (KEY_L | KEY_R)) {
                    int delta = (k & KEY_L) ? -1 : 1;
                    if (picture_count) {
                        unsigned expected = picture_index + delta;
                        if (picture_move(delta)) {
                            slide_reset();
                            if (!prefs.keep_zoom)
                                zoom = 0;
                            if (picture_index != expected)
                                notice = skipped_page(expected);
                        } else if ((delta < 0 && picture_index) ||
                                 (delta > 0 && picture_index + 1 < picture_count))
                            notice = tr(UI_BAD_PHOTO);
                    } else {
                        for (int i = cursor + delta; i >= 0 && i < count; i += delta)
                            if (items[i].kind == IMAGE) {
                                back();
                                cursor = i;
                                open_item();
                                break;
                            }
                        draw();
                        continue;
                    }
                }
                if (k & KEY_A)
                    zoom = zoom == 100 ? 0 : 100;
                if (k & KEY_X)
                    zoom = 200;
                if (k & KEY_Y)
                    zoom = 50;
                last_zoom = zoom;
                int step = prefs.fast_pan ? 64 : 32;
                picture_draw(zoom, k & KEY_LEFT ? -step : k & KEY_RIGHT ? step : 0,
                             k & KEY_UP ? -step : k & KEY_DOWN ? step : 0);
            } else if (mode == TEXT) {
                if ((k & KEY_LEFT) && page)
                    page--;
                if (!prefs.compact_browser) {
                    if (k & (KEY_X | KEY_L))
                        bookmark_slots(true);
                    else if (k & (KEY_Y | KEY_R))
                        bookmark_slots(false);
                    else if (k & KEY_SELECT)
                        reader_options();
                    else if ((k & (KEY_A | KEY_RIGHT)) && more)
                        page++;
                } else if (k & (KEY_L | KEY_R))
                    bookmark_slots((k & KEY_L) != 0);
                else if (k & KEY_A && !plugins.children) {
                    consoleSelect(&top);
                    skin_draw(wall, false, -1);
                    notice = edit_copy(items[cursor].name, &rescan, wall);
                    restore_bottom();
                } else if (k & KEY_Y)
                    notice = bookmark_save(items[cursor].name) ? tr(UI_MARK_OK) : tr(UI_MARK_ERR);
                else if (k & KEY_SELECT)
                    notice = bookmark_load(items[cursor].name) ? tr(UI_MARK_LOAD) : tr(UI_NO_MARK);
                else if (k & KEY_X)
                    choose_encoding();
                else if ((k & KEY_RIGHT) && more)
                    page++;
            }
            draw();
        }
    }
    for (;;) {
        swiWaitForVBlank();
        scanKeys();
        if (keysDown() & KEY_START)
            return 1;
    }
}
