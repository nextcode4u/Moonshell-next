#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "skin.h"
#include "calendar.h"
#include "order.h"

extern int stbi_zlib_decode_buffer(char *, int, const char *, int);

enum { PIXELS = 256 * 192, RAW = 8 + 2 * PIXELS };
static uint16_t *walls, *backdrop;
static bool cache_enabled, classic_clock_active;
void skin_cache(bool enabled)
{
    cache_enabled = enabled;
    if (!enabled) {
        free(backdrop);
        backdrop = NULL;
    }
}
typedef struct {
    unsigned char *data;
    unsigned size;
} Layer;
// Optional layers are independent. A partial pack keeps working controls.
enum {
    HOLD0,
    HOLD1,
    HOLD2,
    HOLD3,
    HOLD4,
    HOLD5,
    HOLD6,
    HOLD7,
    LIST_CLOCK,
    LIST_DIGITS,
    SCROLL_WALL,
    CHECK_OVERLAY,
    RADIO_OVERLAY,
    UP,
    DOWN,
    GRIP_TOP,
    GRIP_MID,
    GRIP_BOTTOM,
    UP_ACTIVE,
    DOWN_ACTIVE,
    TOP_ACTIVE,
    MID_ACTIVE,
    BOTTOM_ACTIVE,
    SLOT0,
    SLOT1,
    SLOT2,
    SLOT3,
    SLOT_LINE,
    SLOT_SELECTED,
    LAUNCH_NORMAL,
    LAUNCH_SELECTED,
    APP_SMALL,
    APP_LARGE,
    OTHER_SMALL,
    OTHER_LARGE,
    PLAY_SMALL,
    PLAY_LARGE,
    SONG_PREV,
    SONG_PLAY,
    SONG_PAUSE,
    SONG_NEXT,
    SONG_STOP,
    SONG_REPEAT,
    SONG_ALL,
    SONG_SHUFFLE,
    RADIO_OFF,
    RADIO_ON,
    CHECK_OFF,
    CHECK_ON,
    SYSTEM_BG,
    SYSTEM_BAR,
    MEMO_INFO,
    ERROR_BG,
    CONFIRM,
    CANCEL,
    PREV,
    PAUSE,
    PLAY,
    NEXT,
    STOP,
    GRIP,
    VOL_OFF,
    VOL_ON,
    MP_BG,
    SEEK_OFF,
    SEEK_ON,
    WALL_OFF,
    WALL_ON,
    PARTS
};
static const struct {
    const char *name;
    unsigned w, h;
} spec[PARTS] = {
    {"LongTap_f0.tgf", 32, 32},
    {"LongTap_f1.tgf", 32, 32},
    {"LongTap_f2.tgf", 32, 32},
    {"LongTap_f3.tgf", 32, 32},
    {"LongTap_f4.tgf", 32, 32},
    {"LongTap_f5.tgf", 32, 32},
    {"LongTap_f6.tgf", 32, 32},
    {"LongTap_f7.tgf", 32, 32},
    {"FLCLK_BG.tgf", 80, 32},
    {"FLCLK_digits.tgf", 8, 150},
    {"SB_BG.tgf", 14, 192},
    {"Setup_ChkOverlayOn.tgf", 13, 13},
    {"Setup_RadioOverlayOn.tgf", 12, 12},
    {"SB_UpBtn_Normal.tgf", 14, 14},
    {"SB_DownBtn_Normal.tgf", 14, 14},
    {"SB_GripTop_Normal.tgf", 14, 4},
    {"SB_GripBG_Normal.tgf", 14, 1},
    {"SB_GripBottom_Normal.tgf", 14, 4},
    {"SB_UpBtn_Press.tgf", 14, 14},
    {"SB_DownBtn_Press.tgf", 14, 14},
    {"SB_GripTop_Press.tgf", 14, 4},
    {"SB_GripBG_Press.tgf", 14, 1},
    {"SB_GripBottom_Press.tgf", 14, 4},
    {"TV_Bookmark_Slot0Icon.tgf", 256, 44},
    {"TV_Bookmark_Slot1Icon.tgf", 256, 44},
    {"TV_Bookmark_Slot2Icon.tgf", 256, 44},
    {"TV_Bookmark_Slot3Icon.tgf", 256, 44},
    {"TV_Bookmark_Clear.tgf", 256, 44},
    {"TV_Bookmark_Cursor.tgf", 256, 44},
    {"Launch_Item_ClearBG.tgf", 232, 34},
    {"Launch_Item_SelectBG.tgf", 232, 34},
    {"FL_Single_Icon_NDSROM.tgf", 16, 16},
    {"FL_Double_Icon_NDSROM.tgf", 32, 32},
    {"FL_Single_Icon_UnknownFile.tgf", 16, 16},
    {"FL_Double_Icon_UnknownFile.tgf", 32, 32},
    {"FL_Single_ItemBG_PlayIcon.tgf", 256, 18},
    {"FL_Double_ItemBG_PlayIcon.tgf", 256, 34},
    {"MP3Cnt_p1_prev.tgf", 64, 40},
    {"MP3Cnt_p2_play.tgf", 64, 40},
    {"MP3Cnt_p2_pause.tgf", 64, 40},
    {"MP3Cnt_p3_next.tgf", 64, 40},
    {"MP3Cnt_p2_stop.tgf", 64, 40},
    {"MP3Cnt_p4_repeat.tgf", 64, 48},
    {"MP3Cnt_p4_allrep.tgf", 64, 48},
    {"MP3Cnt_p4_shuffle.tgf", 64, 48},
    {"cmps_RadioOff.tgf", 12, 12},
    {"cmps_RadioOn.tgf", 12, 12},
    {"cmps_ChkOff.tgf", 13, 13},
    {"cmps_ChkOn.tgf", 13, 13},
    {"SysMenu_BG.tgf", 256, 192},
    {"SysMenu_SelectBar.tgf", 160, 24},
    {"MemoEdit_FileInfoBG.tgf", 256, 32},
    {"ErrorDialogBG.tgf", 192, 78},
    {"cmps_Ok.tgf", 16, 16},
    {"cmps_Cancel.tgf", 16, 15},
    {"mp_prev.tgf", 64, 64},
    {"mp_pause.tgf", 64, 64},
    {"mp_play.tgf", 64, 64},
    {"mp_next.tgf", 64, 64},
    {"mp_stop.tgf", 48, 48},
    {"mp_seekbargrip.tgf", 14, 48},
    {"mp_volbar_off.tgf", 32, 96},
    {"mp_volbar_on.tgf", 32, 96},
    {"mp_bg.b15", 256, 144},
    {"mp_seekbar_off.b15", 256, 48},
    {"mp_seekbar_on.b15", 256, 48},
    {"iv_prgbar_off.b15", 256, 16},
    {"iv_prgbar_on.b15", 256, 16},
};
typedef struct {
    uint16_t text[INK_COUNT];
    Layer setup[WALL_COUNT];
    unsigned offset[WALL_COUNT], cached;
    char path[1024];
    Layer digits[3];
    Layer part[PARTS];
    Layer layers[2][8];
} Art;
static Art active;

static void clear_art(Art *art)
{
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 8; j++)
            free(art->layers[i][j].data);
    for (int i = 0; i < PARTS; i++)
        free(art->part[i].data);
    for (int i = 0; i < 3; i++)
        free(art->digits[i].data);
    for (int i = 0; i < WALL_COUNT; i++)
        free(art->setup[i].data);
    memset(art, 0, sizeof(*art));
}

static unsigned short half(const unsigned char *p) { return p[0] + p[1] * 256; }

// TGF is run-length encoded, with premultiplied BGR555 pixels and inverted alpha.
static bool draw_layer_from(const Layer *layer, uint16_t *dst, int x, int y, unsigned w, unsigned h,
                            unsigned first, unsigned stop)
{
    const unsigned char *p = layer->data;
    if (!p || layer->size < 4 || half(p) != w || half(p + 2) != h)
        return false;
    const unsigned char *end = p + layer->size;
    p += 4;
    for (unsigned row = 0; row < h; row++) {
        unsigned col = 0;
        while (col < w) {
            if (end - p < 2)
                return false;
            unsigned a = p[0], n = p[1];
            p += 2;
            if (a > 31 || !n || n > w - col)
                return false;
            if (a == 31) {
                col += n;
                continue;
            }
            if (end - p < 2 * n)
                return false;
            for (unsigned i = 0; i < n; i++, p += 2, col++) {
                if (!dst || row < first || row >= stop || (unsigned)(y + (int)row) >= 192 ||
                    (unsigned)(x + (int)col) >= 256)
                    continue;
                uint16_t *out = dst + (y + (int)row) * 256 + (x + (int)col);
                unsigned fg = half(p), bg = *out, result = 0x8000;
                for (unsigned shift = 0; shift < 15; shift += 5) {
                    unsigned c = ((fg >> shift) & 31) + ((((bg >> shift) & 31) * a) >> 5);
                    result |= (c > 31 ? 31 : c) << shift;
                }
                *out = result;
            }
        }
    }
    return true;
}

static bool draw_layer(const Layer *layer, uint16_t *dst, int x, int y, unsigned w, unsigned h)
{
    return draw_layer_from(layer, dst, x, y, w, h, 0, h);
}

static void import_layer(Art *art, FILE *file, const char *key, unsigned keylen, unsigned size,
                         unsigned stored, unsigned offset)
{
    static const char *names[] = {"Icon_Folder", "Icon_Sound", "Icon_Image",   "Icon_Text",
                                  "Icon_Video",  "Icon_Skin",  "ItemBG_Clear", "ItemBG_Select"};
    if (size > 128 * 1024 || size < 4)
        return;
    Layer *layer = NULL;
    unsigned w = 0, h = 0;
    bool bitmap = false;
    for (int k = 0; k < PARTS; k++) {
        if (strlen(spec[k].name) == keylen && !memcmp(key, spec[k].name, keylen)) {
            bitmap = k >= MP_BG;
            layer = &art->part[k];
            w = spec[k].w;
            h = spec[k].h;
            break;
        }
    }
    if (!layer && keylen >= 10 && !memcmp(key, "FL_", 3))
        for (int i = 0; i < 2 && !layer; i++)
            for (int j = 0; j < 8; j++) {
                char name[64];
                int len =
                    snprintf(name, sizeof name, "FL_%s_%s.tgf", i ? "Double" : "Single", names[j]);
                if (len != (int)keylen || memcmp(name, key, keylen))
                    continue;
                unsigned side = i ? 32 : 16;
                layer = &art->layers[i][j];
                w = j < 6 ? side : 256;
                h = j < 6 ? side : side + 2;
                break;
            }
    if (!layer || layer->data || (bitmap ? size != 8 + 2 * w * h : size > 4 + 4 * w * h))
        return;
    unsigned char *src = malloc(stored);
    Layer candidate = {malloc(size), size};
    if (src && candidate.data && !fseek(file, offset, SEEK_SET) &&
        fread(src, 1, stored, file) == stored &&
        stbi_zlib_decode_buffer((char *)candidate.data, size, (char *)src, stored) == (int)size &&
        (bitmap ? half(candidate.data) == w && half(candidate.data + 2) == h
                : draw_layer(&candidate, NULL, 0, 0, w, h)))
        *layer = candidate;
    else
        free(candidate.data);
    free(src);
}

static bool part(int id, uint16_t *dst, int x, int y)
{
    return draw_layer(&active.part[id], dst, x, y, spec[id].w, spec[id].h);
}

static void fill_box(uint16_t *dst, unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color)
{
    for (unsigned row = y; row < y + h; row++)
        for (unsigned col = x; col < x + w; col++)
            dst[row * 256 + col] = color;
}

bool skin_hold(uint16_t *dst, int x, int y, unsigned frame)
{
    if (frame > 7)
        return false;
    x = x < 16 ? 0 : x > 240 ? 224 : x - 16;
    y = y < 16 ? 0 : y > 176 ? 160 : y - 16;
    if (!part(HOLD0 + frame, dst, x, y)) {
        fill_box(dst, x, y + 12, 32, 8, 0x94a5);
        fill_box(dst, x, y + 13, 4 * (frame + 1), 6, 0xeb24);
    }
    return true;
}

void skin_check(uint16_t *dst, unsigned row, bool on)
{
    if (row >= 9)
        return;
    unsigned y = 14 + row * 16;
    // Redraw the backing first. Transparent pixels must not retain the last check.
    fill_box(dst, 228, y, 13, 13, 0x94a5);
    if (on && !active.part[CHECK_ON].data && active.part[CHECK_OVERLAY].data) {
        part(CHECK_OFF, dst, 228, y);
        part(CHECK_OVERLAY, dst, 228, y);
    } else if (!part(on ? CHECK_ON : CHECK_OFF, dst, 228, y)) {
        fill_box(dst, 229, y + 1, 11, 11, 0xc210);
        fill_box(dst, 230, y + 2, 9, 9, on ? 0x83e0 : 0x8000);
    }
}

int skin_radio_hit(unsigned x, unsigned y)
{
    if (x >= 256 || y < 20 || y >= 116)
        return -1;
    return (int)((y - 20) / 16 + (x / 128) * 6);
}

void skin_radio(uint16_t *dst, unsigned slot, bool on)
{
    if (slot >= 12)
        return;
    unsigned x = 4 + slot / 6 * 128, y = 22 + slot % 6 * 16;
    fill_box(dst, x, y, 12, 12, 0x94a5);
    if (on && !active.part[RADIO_ON].data && active.part[RADIO_OVERLAY].data) {
        part(RADIO_OFF, dst, x, y);
        part(RADIO_OVERLAY, dst, x, y);
    } else if (!part(on ? RADIO_ON : RADIO_OFF, dst, x, y)) {
        fill_box(dst, x + 1, y + 1, 10, 10, 0xc210);
        fill_box(dst, x + 3, y + 3, 6, 6, on ? 0x83e0 : 0x8000);
    }
}

bool skin_error(uint16_t *dst, uint16_t *ink)
{
    // Legacy ErrorDialog.cpp anchors the panel two pixels from the left
    // and four above the bottom. Sample the composited message area.
    if (!active.part[ERROR_BG].data)
        return false;
    if (!classic_clock_active)
        skin_clear_clock(dst);
    if (!part(ERROR_BG, dst, 2, 110))
        return false;
    unsigned brightness = 0;
    for (unsigned y = 138; y < 170; y += 4)
        for (unsigned x = 10; x < 186; x += 8) {
            unsigned c = dst[y * 256 + x];
            brightness += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
        }
    *ink = skin_ink(INK_ERROR, brightness > 62 * 8 * 22);
    return true;
}

void skin_confirm(uint16_t *dst) { skin_confirm_press(dst, 0); }

void skin_confirm_press(uint16_t *dst, int pressed)
{
    for (unsigned i = 0; i < 2; i++) {
        unsigned x = i * 128 + 4;
        fill_box(dst, x, 144, 120, 40, 0xc210);
        fill_box(dst, x + 1, 145, 118, 38, pressed == (i ? -1 : 1) ? 0xa526 : 0x94a5);
        part(i ? CANCEL : CONFIRM, dst, x + 5, 156);
    }
}

int skin_confirm_hit(unsigned x, unsigned y)
{
    if (y < 144 || y >= 184 || x < 4 || x >= 252 || (x >= 124 && x < 132))
        return 0;
    return x < 124 ? 1 : -1;
}

bool skin_playing(uint16_t *dst, unsigned row, bool large)
{
    if (row >= (large ? DOUBLE_ROWS : SINGLE_ROWS))
        return false;
    int rows = large ? DOUBLE_ROWS : SINGLE_ROWS;
    return part(large ? PLAY_LARGE : PLAY_SMALL, dst, 0, list_top(rows) + row * list_pitch(rows));
}

static int grip_height(int count, int rows, int start)
{
    if (!start) {
        int h = 164 * 192 / (count * list_pitch(rows));
        return h < 8 ? 8 : h > 164 ? 164 : h;
    }
    int h = (178 - start - 14) * rows / count;
    return h < 10 ? 10 : h;
}

static int pressed = -1;
void skin_press(int y) { pressed = y; }
// The full-height list scrolls by pixels. A compact list pages by cursor.
void skin_scroll_at(uint16_t *dst, int count, int rows, int position, int start)
{
    if (start < 0 || start > 32 || rows <= 0 || count <= 0 || count > 32768 || position < 0 ||
        (start && (count <= rows || position >= count)))
        return;
    int h = grip_height(count, rows, start);
    int top;
    if (!start) {
        int height = count * list_pitch(rows);
        if (position > height)
            position = height;
        top = 14 + position * 164 / height;
        if (top + h > 178)
            top = 178 - h;
        // The classic track blends over the underlying list, including its selection.
        for (int y = 0; y < 192; y++)
            for (int x = 242; x < 256; x++) {
                unsigned c = dst[y * 256 + x];
                dst[y * 256 + x] = 0x9ce7 + ((c & 0x7bde) >> 1) + ((c & 0x739c) >> 2);
            }
    } else {
        top = start + 14 + (164 - start - h) * position / (count - 1);
        for (int y = start; y < 192; y++)
            for (int x = 242; x < 256; x++)
                dst[y * 256 + x] = 0xaca4;
        draw_layer_from(&active.part[SCROLL_WALL], dst, 242, 0, 14, 192, start, 192);
    }
    for (int i = 0; i < 2; i++) {
        int y = i ? 178 : start;
        bool down = pressed >= y && pressed < y + 14;
        if (!(down && part(i ? DOWN_ACTIVE : UP_ACTIVE, dst, 242, y)) &&
            !part(i ? DOWN : UP, dst, 242, y))
            for (int j = 0; j < 5; j++)
                for (int x = 249 - j; x <= 249 + j; x++)
                    dst[(y + (i ? 9 - j : 4 + j)) * 256 + x] = 0xffff;
    }
    if (pressed >= (start + 14) && pressed < 178 && active.part[TOP_ACTIVE].data &&
        active.part[MID_ACTIVE].data && active.part[BOTTOM_ACTIVE].data) {
        part(TOP_ACTIVE, dst, 242, top);
        for (int j = 4; j < h - 4; j++)
            part(MID_ACTIVE, dst, 242, top + j);
        part(BOTTOM_ACTIVE, dst, 242, top + h - 4);
    } else if (active.part[GRIP_TOP].data && active.part[GRIP_MID].data &&
               active.part[GRIP_BOTTOM].data) {
        part(GRIP_TOP, dst, 242, top);
        for (int j = 4; j < h - 4; j++)
            part(GRIP_MID, dst, 242, top + j);
        part(GRIP_BOTTOM, dst, 242, top + h - 4);
    } else
        for (int j = 0; j < h; j++)
            for (int x = 244; x < 254; x++)
                dst[(top + j) * 256 + x] = 0xeb24;
}

int scroll_target_at(int cursor, int count, int rows, int y, int start)
{
    if (start < 0 || start > 32 || rows <= 0 || count <= rows)
        return cursor;
    if (y < (start + 14))
        return cursor > 0 ? cursor - 1 : 0;
    if (y >= 178)
        return cursor < count - 1 ? cursor + 1 : count - 1;
    int h = grip_height(count, rows, start), span = (178 - start - 14) - h;
    int offset = y - (start + 14) - h / 2;
    if (offset <= 0)
        return 0;
    if (offset >= span)
        return count - 1;
    return (offset * (count - 1) + span / 2) / span;
}

void skin_scroll(uint16_t *dst, int count, int rows, int cursor)
{
    skin_scroll_at(dst, count, rows, cursor, list_top(rows));
}

int scroll_target(int cursor, int count, int rows, int y)
{
    return scroll_target_at(cursor, count, rows, y, list_top(rows));
}

bool skin_rows(bool large) { return active.layers[large][6].data && active.layers[large][7].data; }

static const uint16_t *custom;
void skin_wallpaper(const uint16_t *screens) { custom = screens; }
bool skin_custom(void) { return custom != NULL; }

void skin_classic_wall(uint16_t *dst, bool lower)
{
    if (!lower) classic_clock_active = true;
    if (custom) {
        memcpy(dst, custom + (lower ? PIXELS : 0), PIXELS * 2);
    } else if (walls) {
        const uint16_t *src = walls + (lower ? PIXELS : 0);
        for (int i = 0; i < PIXELS; i++)
            dst[i] = src[i] | 0x8000;
    } else {
        for (unsigned y = 0; y < 192; y++) {
            unsigned shade = 30 - (y / 32);
            fill_box(dst, 0, y, 256, 1, 0xfc00 | shade | (shade << 5));
        }
    }
}

// The built-in browser uses a 16-pixel grid, doubled for two-line rows.
// Draw directly into the clipped row without allocating a sprite sheet.
static void fallback_icon(uint16_t *dst, int y, unsigned kind, bool large)
{
    int scale = large ? 2 : 1;
    const uint16_t ink = 0xa929, paper = 0xffff, shade = 0xe316;
    for (int j = 0; j < 16 * scale; j++) {
        if ((unsigned)(y+j) >= 192)
            continue;
        int v = j/scale;
        for (int i = 0; i < 16*scale; i++) {
            int x = i/scale;
            uint16_t c = 0;
            if (!kind && v >= 3 && v <= 13 && x >= 1 && x <= 14 && (v >= 5 || x <= 7)) {
                c = x == 1 || x == 14 || v == 13 || v == 3 || (v == 5 && x >= 7) ||
                    (x == 7 && v <= 5) ? ink : v == 6 ? paper : v < 6 ? 0xc230 : 0xa37e;
            } else if (kind && v >= 1 && v <= 14 && x >= 2 && x <= 13 && x-v <= 8) {
                c = x == 2 || x == 13 || v == 1 || v == 14 || x-v == 8 ? ink :
                    v < 6 && x > 8 ? shade : paper;
                if (kind == 1) {
                    if ((x == 10 && v >= 5 && v <= 10) || (x == 11 && v == 6) ||
                        (x >= 6 && x <= 9 && v >= 10 && v <= 12 && x+v != 16))
                        c = 0xbc63;
                } else if (kind == 2 && x >= 4 && x <= 11 && v >= 6 && v <= 11) {
                    c = (x == 9 && v == 7) ? 0x83ff : v >= 8 + (x > 6 ? x-6 : 6-x)/2 ? 0x9e04 : 0xfac9;
                } else if (kind == 4) {
                    if (x >= 5 && x <= 10 && v >= 5 && v <= 12 &&
                        (v > 8 ? v-9 : 8-v) <= (11-x)/2)
                        c = 0xc52b;
                } else if (kind == 6 && x >= 4 && x <= 11 && ((v >= 4 && v <= 7) || (v >= 9 && v <= 12))) {
                    c = x == 4 || x == 11 || v == 4 || v == 7 || v == 9 || v == 12 ? ink : 0xfeca;
                } else if (kind == 5 && x >= 4 && x <= 11 && v >= 7 && v <= 11)
                    c = x < 7 ? 0x9c7e : x < 10 ? 0x9ba9 : 0xfcca;
                else if (x >= 4 && x <= 11 && (v == 6 || v == 8 || v == 10 || v == 12))
                    c = v == 6 ? 0xd52b : 0xb9ce;
            }
            if (c)
                dst[(y+j)*256+2+i] = c;
        }
    }
}

bool skin_classic_row(uint16_t *dst, int y, unsigned kind, bool large, bool selected, bool playing)
{
    if (kind >= 8 || y >= 192 || y <= -(large ? 34 : 18))
        return false;
    int side = large ? 32 : 16;
    if (skin_rows(large)) {
        draw_layer(&active.layers[large][selected ? 7 : 6], dst, 0, y, 256, side + 2);
        if (kind < 6)
            draw_layer(&active.layers[large][kind], dst, 2, y+1, side, side);
        else if (!part((kind == 6 ? APP_SMALL : OTHER_SMALL) + large, dst, 2, y+1))
            draw_layer(&active.layers[large][kind == 6 ? 5 : 3], dst, 2, y+1, side, side);
    } else {
        for (int j = 0; j < side+2; j++) {
            if ((unsigned)(y+j) >= 192) continue;
            if (selected || j == side+1)
                fill_box(dst, 0, y+j, 256, 1, selected ? 0xcdaa : 0xc631);
        }
        fallback_icon(dst, y+1, kind, large);
    }
    if (playing && !part(large ? PLAY_LARGE : PLAY_SMALL, dst, large ? 0 : -17, y)) {
        for (int j = -5; j <= 5; j++) {
            int py = y + side/2 + j;
            if ((unsigned)py < 192)
                fill_box(dst, 193, py, 11-2*abs(j), 1, selected ? 0xffff : 0xc000);
        }
    }
    int sample = y + side/2 + 1;
    if (sample < 0) sample = 0;
    if (sample > 191) sample = 191;
    unsigned light = 0;
    for (int x = 48; x < 224; x += 16) {
        unsigned c = dst[sample * 256 + x];
        light += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    }
    // Midtone gradients can cross the threshold between adjacent rows.
    // Prefer the skin's high-contrast selection color in that narrow band.
    if (selected && light >= 11 * 54 && light <= 11 * 70) {
        unsigned ink = active.text[INK_SELECTED];
        unsigned brightness = (ink & 31) + 2 * ((ink >> 5) & 31) + ((ink >> 10) & 31);
        if (ink && (brightness < 24 || brightness > 100))
            return brightness < 24;
    }
    return light > 11 * 62;
}

bool skin_item(uint16_t *dst, unsigned row, unsigned kind, bool large, bool selected)
{
    int rows = large ? DOUBLE_ROWS : SINGLE_ROWS;
    if (kind >= 8 || row >= (unsigned)rows || !walls || !skin_rows(large))
        return false;
    int y = list_top(rows) + row * list_pitch(rows);
    memcpy(dst + y * 256, walls + PIXELS + y * 256, list_pitch(rows) * 512);
    return skin_classic_row(dst, y, kind, large, selected, false);
}

bool skin_system_menu(uint16_t *dst, int selected)
{
    bool native = part(SYSTEM_BG, dst, 0, 0);
    if (!native) {
        fill_box(dst, 46, 24, 164, 144, 0x9ce7);
        fill_box(dst, 48, 26, 160, 140, 0xf39c);
    }
    if (selected >= 0 && selected < 5 && !part(SYSTEM_BAR, dst, 48, 36+24*selected))
        fill_box(dst, 48, 36+24*selected, 160, 24, 0xb18c);
    return native;
}

static void list_digits(uint16_t *dst, const char *text, int y);

bool skin_classic_clock(uint16_t *dst, bool playing, const char *date, const char *time)
{
    if (!active.part[LIST_CLOCK].data || !active.part[LIST_DIGITS].data)
        return false;
    int y = playing ? 78 : 8;
    const uint16_t *bg = custom ? custom : walls;
    if (bg)
        for (int j = y; j < y+32; j++)
            for (int x = 172; x < 252; x++)
                dst[j*256+x] = bg[j*256+x] | 0x8000;
    part(LIST_CLOCK, dst, 172, y);
    list_digits(dst, date, y+5);
    list_digits(dst, time, y+17);
    return true;
}

static uint32_t word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t'))
        *--end = 0;
    return s;
}

static void read_colors(Art *art, FILE *f, unsigned offset, unsigned stored, unsigned bytes)
{
    if (!bytes || bytes > 16384 || stored > 17408)
        return;
    char *raw = malloc(bytes + 1), *src = malloc(stored);
    if (raw && src && !fseek(f, offset, SEEK_SET) && fread(src, 1, stored, f) == stored &&
        stbi_zlib_decode_buffer(raw, bytes, src, stored) == (int)bytes) {
        raw[bytes] = 0;
        // Names follow the original skin_colortbl.h. FileNameText occurs
        // in more than one section, so a bare key is not sufficient.
        static const struct {
            const char *section, *key;
        } keys[INK_COUNT] = {
            [INK_FILE] = {"[FileList]", "FileNameText"},
            [INK_FOLDER] = {"[FileList]", "FolderNameText"},
            [INK_SELECTED] = {"[FileList]", "SelectText"},
            [INK_READER] = {"[TextView]", "MainText"},
            [INK_BOOK_TITLE] = {"[TextView]", "BookmarkMenu_TitleText"},
            [INK_BOOK_EMPTY] = {"[TextView]", "BookmarkMenu_Empty"},
            [INK_BOOK_PAGE] = {"[TextView]", "BookmarkMenu_Exists"},
            [INK_APP] = {"[Launch]", "FileNameText"},
            [INK_HELP] = {"[FileList]", "HelpTop_Text"},
            [INK_MENU] = {"[SystemMenu]", "ItemText"},
            [INK_MENU_SELECTED] = {"[SystemMenu]", "ItemSelectText"},
            [INK_ERROR] = {"[ErrorDialog]", "MessageText"},
            [INK_APP_EMPTY] = {"[Launch]", "EmptyText"},
        };
        const char *section = "";
        char *start = bytes >= 3 && !memcmp(raw, "\xef\xbb\xbf", 3) ? raw + 3 : raw;
        for (char *line = strtok(start, "\r\n"); line; line = strtok(NULL, "\r\n")) {
            line = trim(line);
            if (*line == '[') {
                section = line;
                continue;
            }
            char *val = strchr(line, '=');
            if (!val)
                continue;
            *val++ = 0;
            val = trim(val);
            line = trim(line);
            if (strlen(val) != 6 || strspn(val, "0123456789abcdefABCDEF") != 6)
                continue;
            unsigned rgb = strtoul(val, NULL, 16);
            for (int i = 0; i < INK_COUNT; i++)
                if (!strcasecmp(section, keys[i].section) && !strcasecmp(line, keys[i].key))
                    art->text[i] =
                        0x8000 | (rgb >> 19) | ((rgb >> 6) & 0x3e0) | ((rgb << 7) & 0x7c00);
        }
    }
    free(raw);
    free(src);
}

uint16_t skin_text(bool light, bool folder, bool selected)
{
    return skin_ink(selected ? INK_SELECTED : folder ? INK_FOLDER : INK_FILE, light);
}

uint16_t skin_ink(enum SkinInk id, bool light)
{
    uint16_t c = (unsigned)id < INK_COUNT ? active.text[id] : 0;
    if (id == INK_SELECTED && !c)
        c = active.text[INK_FILE];
    unsigned brightness = (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    if (c && (light ? brightness <= 48 : brightness >= 76))
        return c;
    return light ? 0x8000 : 0xffff;
}

// Keep small panels resident within a shared budget. Large compressed walls
// are read only on entry, never while streaming audio or drawing a list.
static unsigned char *panel_data(unsigned id)
{
    const Layer *l = &active.setup[id];
    if (!l->size)
        return NULL;
    unsigned char *packed = l->data;
    if (!packed) {
        FILE *f = fopen(active.path, "rb");
        if (!f)
            return NULL;
        packed = malloc(l->size);
        bool ok = packed && !fseek(f, active.offset[id], SEEK_SET) &&
                  fread(packed, 1, l->size, f) == l->size;
        fclose(f);
        if (!ok) {
            free(packed);
            return NULL;
        }
    }
    unsigned height = id == CUSTOM_BOTTOM ? 512 : 192;
    int size = 8 + 512 * height;
    unsigned char *raw = malloc(size);
    bool valid = raw && stbi_zlib_decode_buffer((char *)raw, size, (char *)packed, l->size) == size &&
                 word(raw) == (256u | (height << 16));
    if (!l->data)
        free(packed);
    if (!valid) {
        free(raw);
        return NULL;
    }
    return raw;
}
// Keep infrequently used setup backgrounds compressed between visits.
void skin_options(uint16_t *dst, bool sub)
{
    skin_panel(dst, sub);
    if (sub) {
        // Older setup wallpapers contain baked-in buttons at different
        // positions. Keep the center artwork but clear the two control rails.
        fill_box(dst, 0, 12, 16, 144, 0x94a5);
        fill_box(dst, 0, 156, 256, 36, 0x94a5);
    }
}
void skin_panel(uint16_t *dst, unsigned panel)
{
    if (panel >= WALL_COUNT)
        return;
    if (panel == BOOK_PREVIEW && !active.setup[panel].size)
        panel = PAGE_WALL;
    unsigned char *raw = panel_data(panel);
    if (raw) {
        for (unsigned i = 0; i < PIXELS; i++)
            dst[i] = 0x8000 | ((half(raw + 8 + 2 * i) & 0x739c) >> 2);
        free(raw);
        return;
    }
    skin_draw(dst, panel != PAGE_WALL && panel != BOOK_PREVIEW && panel != APP_TOP && panel != 0, -1);
}

static bool unpack(FILE *f, long length, uint16_t *pair, Art *art)
{
    unsigned char head[52];
    if (length < 52 || fread(head, 1, 52, f) != 52 || head[0] != 42 ||
        (memcmp(head + 1, "Skin files package for FishShell2 type.4", 40) &&
         memcmp(head + 1, "Skin files package for MoonShell2 type.5", 40)))
        return false;
    unsigned count = word(head + 44), bytes = word(head + 48);
    if (!count || count > 512 || bytes < count * 16 || bytes > 65536 || bytes > length - 52)
        return false;
    unsigned char *dir = malloc(bytes);
    if (!dir)
        return false;
    unsigned found = 0;
    if (fread(dir, 1, bytes, f) == bytes) {
        for (unsigned i = 0; i < count; i++) {
            const unsigned char *p = dir + 16 * i;
            unsigned name = word(p), size = word(p + 4), stored = word(p + 8),
                     offset = word(p + 12);
            // The classic scrolling settings sheet is 256 by 512, larger than one screen.
            unsigned max_packed = size == 8 + 512 * 512 ? size + 1024 : RAW + 1024;
            if (name >= bytes || dir[name] >= bytes - name || !stored || stored > max_packed ||
                offset < 52 + bytes || offset > length || stored > length - offset)
                continue;
            const char *key = (const char *)dir + name + 1;
            if (dir[name] == 12 && !strncasecmp(key, "colortbl.ini", 12)) {
                read_colors(art, f, offset, stored, size);
                continue;
            }
            int style = dir[name] >= 3 && key[0] == 'S' && key[1] == 'C' ? (key[2] == 'N'   ? 0
                                                                            : key[2] == 'D' ? 1
                                                                            : key[2] == 'E' ? 2
                                                                                            : -1)
                                                                         : -1;
            if (style >= 0 && dir[name] == 14 && !memcmp(key + 3, "_Font24.tgf", 11) &&
                !art->digits[style].data && size >= 4 && size <= 36000) {
                unsigned char *src = malloc(stored);
                Layer glyph = {malloc(size), size};
                if (src && glyph.data && !fseek(f, offset, SEEK_SET) &&
                    fread(src, 1, stored, f) == stored &&
                    stbi_zlib_decode_buffer((char *)glyph.data, size, (char *)src, stored) ==
                        (int)size &&
                    half(glyph.data) > 0 && half(glyph.data) <= 32 &&
                    draw_layer(&glyph, NULL, 0, 0, half(glyph.data), 360))
                    art->digits[style] = glyph;
                else
                    free(glyph.data);
                free(src);
                continue;
            }
            import_layer(art, f, key, dir[name], size, stored, offset);
            if (size != RAW && size != 8 + 512 * 512)
                continue;
            int setup = dir[name] == 16 && !memcmp(key, "Setup_BG_Top.b15", 16)      ? 0
                        : dir[name] == 19 && !memcmp(key, "Setup_BG_Bottom.b15", 19) ? 1
                                                                                     : -1;
            if (style >= 0 && dir[name] == 10 && !memcmp(key + 3, "_BG.b15", 7))
                setup = 2 + style;
            static const char *walls[] = {"TV_PageBG.b15", "TV_Bookmark_SaveBG.b15",
                                          "TV_Bookmark_LoadBG.b15", "Launch_BGBottom.b15",
                                          "Launch_BGTop.b15", "TV_Bookmark_PreviewBG.b15",
                                          "MemoEdit_BGTop.b15", "MemoEdit_BGBottom.b15",
                                          "Custom_TopMsg.b15", "Custom_BG.b15",
                                          "iv_OverlayBG.b15"};
            for (unsigned j = 0; j < sizeof walls / sizeof *walls; j++)
                if (dir[name] == strlen(walls[j]) && !memcmp(key, walls[j], dir[name]))
                    setup = PAGE_WALL + j;
            if ((setup == CUSTOM_BOTTOM) != (size != RAW))
                continue;
            if (setup >= 0) {
                if (!art->setup[setup].size) {
                    art->offset[setup] = offset;
                    art->setup[setup].size = stored;
                    if (stored <= 49152 && stored <= 131072 - art->cached) {
                        unsigned char *data = malloc(stored);
                        if (data && !fseek(f, offset, SEEK_SET) &&
                            fread(data, 1, stored, f) == stored) {
                            art->setup[setup].data = data;
                            art->cached += stored;
                        } else
                            free(data);
                    }
                }
                continue;
            }
            int which;
            if (dir[name] == 13 && !memcmp(key, "FL_BG_Top.b15", 13))
                which = 0;
            else if (dir[name] == 16 && !memcmp(key, "FL_BG_Bottom.b15", 16))
                which = 1;
            else
                continue;
            unsigned char *src = malloc(stored), *raw = malloc(RAW);
            if (src && raw && !fseek(f, offset, SEEK_SET) && fread(src, 1, stored, f) == stored &&
                stbi_zlib_decode_buffer((char *)raw, RAW, (char *)src, stored) == RAW &&
                word(raw) == (256u | (192u << 16))) {
                memcpy(pair + which * PIXELS, raw + 8, RAW - 8);
                found |= 1u << which;
            }
            free(raw);
            free(src);
        }
    }
    free(dir);
    return found == 3;
}

bool skin_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint16_t *pair = malloc(2 * PIXELS * sizeof(uint16_t));
    Art art = {0};
    if (*path == '/' || strchr(path, ':'))
        snprintf(art.path, sizeof art.path, "%s", path);
    else if (getcwd(art.path, sizeof art.path)) {
        size_t used = strlen(art.path);
        if (used && art.path[used - 1] != '/' && used + 1 < sizeof art.path)
            art.path[used++] = '/';
        if (used + strlen(path) < sizeof art.path)
            strcpy(art.path + used, path);
        else
            art.path[0] = 0;
    }
    bool ok = false;
    if (pair && !fseek(f, 0, SEEK_END)) {
        long size = ftell(f);
        rewind(f);
        ok = unpack(f, size, pair, &art);
    }
    fclose(f);
    if (!ok) {
        clear_art(&art);
        free(pair);
        return false;
    }
    for (int id = PREV; id < PARTS; id++)
        if (!art.part[id].data) {
            for (int j = PREV; j < PARTS; j++) {
                free(art.part[j].data);
                art.part[j] = (Layer){0};
            }
            break;
        }
    clear_art(&active);
    active = art;
    free(walls);
    walls = pair;
    free(backdrop);
    backdrop = NULL;
    // Keep the dimmed background in ordinary RAM. Do not change CP15 or
    // the SDK's VRAM region mappings. Low-memory systems use direct drawing.
    if (cache_enabled && (backdrop = malloc(PIXELS * sizeof *backdrop))) {
        for (unsigned i = 0; i < PIXELS; i++)
            backdrop[i] = 0x8000 | ((walls[PIXELS + i] & 0x739c) >> 2);
    }
    return true;
}

void skin_draw(uint16_t *dst, bool sub, int row)
{
    if (!sub) classic_clock_active = false;
    if (sub && backdrop) {
        memcpy(dst, backdrop, PIXELS * 2);
        if (row >= 0 && row < 24)
            fill_box(dst, 0, row * 8, 256, 8, 0x8000 | 4 | (11 << 5) | (16 << 10));
        return;
    }
    for (int y = 0; y < 192; y++) {
        unsigned base = 0x8000 | (2 + y / 64) | ((4 + y / 48) << 5) | ((8 + y / 24) << 10);
        if (y < 16 || (sub && y >= 150))
            base = 0x8000 | 2 | (5 << 5) | (10 << 10);
        for (int x = 0; x < 256; x++) {
            unsigned color = base;
            if (walls) {
                unsigned pixel = walls[(sub ? PIXELS : 0) + 256 * y + x];
                color = 0x8000 | ((pixel & 0x739c) >> 2);
            }
            if (row >= 0 && (y >> 3) == row)
                color = 0x8000 | 4 | (11 << 5) | (16 << 10);
            dst[256 * y + x] = color;
        }
    }
}

bool skin_transport_ready(void)
{
    for (int k = PREV; k <= SEEK_ON; k++)
        if (!active.part[k].data)
            return false;
    return true;
}

static void transport_volume(uint16_t *dst, unsigned volume)
{
    // Blend both states against the same background before compositing.
    unsigned filled = (volume > 127 ? 127 : volume) * 96 / 127;
    part(VOL_OFF, dst, 208, 56);
    for (unsigned y = 152 - filled; y < 152; y++)
        memcpy(dst + y * 256 + 208, active.part[MP_BG].data + 8 + (y - 48) * 512 + 416, 64);
    if (filled) {
        uint16_t *temp = dst + 56 * 256 + 208;
        // Only draw rows below the current level.
        draw_layer_from(&active.part[VOL_ON], temp, 0, 0, 32, 96, 96 - filled, 96);
    }
}

static unsigned transport_x(unsigned seconds, unsigned total)
{
    return total ? (uint64_t)(seconds > total ? total : seconds) * 256 / total : 0;
}
static unsigned grip_x(unsigned x) { return x < 7 ? 0 : x > 249 ? 242 : x - 7; }

// Restore both the old grip and the new grip's backing before alpha blending.
static void transport_bar(uint16_t *dst, unsigned x, unsigned first, unsigned end)
{
    for (unsigned y = 0; y < 48; y++) {
        unsigned split = x < first ? first : x > end ? end : x;
        if (split > first)
            memcpy(dst + y * 256 + first, active.part[SEEK_ON].data + 8 + y * 512 + first * 2,
                   (split - first) * 2);
        if (end > split)
            memcpy(dst + y * 256 + split, active.part[SEEK_OFF].data + 8 + y * 512 + split * 2,
                   (end - split) * 2);
    }
    part(GRIP, dst, grip_x(x), 0);
}
void skin_transport(uint16_t *dst, unsigned seconds, unsigned total, unsigned volume, bool paused)
{
    if (!skin_transport_ready())
        return;
    transport_bar(dst, transport_x(seconds, total), 0, 256);
    memcpy(dst + 48 * 256, active.part[MP_BG].data + 8, 256 * 144 * 2);
    part(PREV, dst, 8, 48);
    part(paused ? PLAY : PAUSE, dst, 72, 48);
    part(NEXT, dst, 136, 48);
    part(STOP, dst, 80, 112);
    transport_volume(dst, volume);
}
static void transport_restore(uint16_t *dst, unsigned x, unsigned y, unsigned w, unsigned h)
{
    for (unsigned i = y; i < y + h; i++)
        memcpy(dst + i * 256 + x, active.part[MP_BG].data + 8 + (i - 48) * 512 + 2 * x, w * 2);
}
void skin_transport_update(uint16_t *dst, const TransportState *old, const TransportState *now)
{
    if (!skin_transport_ready())
        return;
    unsigned a = transport_x(old->seconds, old->total), b = transport_x(now->seconds, now->total);
    if (a != b)
        transport_bar(dst, b, grip_x(a < b ? a : b), grip_x(a > b ? a : b) + 14);
    if (old->paused != now->paused) {
        transport_restore(dst, 72, 48, 64, 64);
        part(now->paused ? PLAY : PAUSE, dst, 72, 48);
    }
    if (old->volume != now->volume) {
        transport_restore(dst, 208, 56, 32, 96);
        transport_volume(dst, now->volume);
    }
}

// The standard clock strip stores 0..9, colon, slash, A, P and M vertically.
bool skin_clock_display(uint16_t *dst, unsigned hour, unsigned minute, unsigned style,
                        unsigned background, bool twelve)
{
    if (style > 2 || background > 2 || hour > 23 || minute > 59)
        return false;
    Layer *digits = &active.digits[style];
    if (!digits->data)
        return false;
    // Keep the skin's matching backing behind its digits. A dark typeface
    // can disappear on a dark file-list wallpaper and vice versa.
    unsigned char *raw = panel_data(2 + style);
    if (!raw)
        return false;
    if (background) {
        skin_draw(dst, background == 2, -1);
        memcpy(dst + 80 * 256, raw + 8 + 80 * 512, 32 * 512);
    } else {
        memcpy(dst, raw + 8, PIXELS * 2);
    }
    free(raw);
    unsigned shown = clock_hour(hour, twelve);
    int values[] = {shown / 10, shown % 10, 10, minute / 10, minute % 10,
                    hour < 12 ? 12 : 13, 14};
    int count = twelve ? 7 : 5;
    int w = half(digits->data), x = (256 - count * w) / 2;
    for (int j = 0; j < count; j++) {
        int offset = 24 * values[j];
        draw_layer_from(digits, dst, x + j * w, 84 - offset, w, 360, offset, offset + 24);
    }
    return true;
}

bool skin_clock(uint16_t *dst, unsigned hour, unsigned minute, unsigned style)
{
    return skin_clock_display(dst, hour, minute, style, 0, false);
}

bool skin_music_ready(void)
{
    for (int i = SONG_PREV; i <= SONG_STOP; i++)
        if (!active.part[i].data)
            return false;
    return true;
}

bool skin_order_ready(unsigned mode)
{
    return mode >= REPEAT_ONE && mode <= SHUFFLE && skin_music_ready() &&
           active.part[SONG_REPEAT + mode - REPEAT_ONE].data;
}

bool skin_order(uint16_t *dst, unsigned mode)
{
    if (!skin_music_ready())
        return false;
    // Clear both the old text control and the taller classic icon.
    for (int y = 96; y < 144; y++)
        for (int x = 88; x < 164; x++) {
            int i = y * 256 + x;
            dst[i] = 0x8000 | ((walls[PIXELS + i] & 0x739c) >> 2);
        }
    return skin_order_ready(mode) && part(SONG_REPEAT + mode - REPEAT_ONE, dst, 96, 96);
}

void skin_music(uint16_t *dst, bool paused)
{
    if (!skin_music_ready())
        return;
    // Restore the strip before blending translucent controls on a timer redraw.
    for (int i = 56 * 256; i < 96 * 256; i++)
        dst[i] = 0x8000 | ((walls[PIXELS + i] & 0x739c) >> 2);
    part(SONG_PREV, dst, 0, 56);
    part(paused ? SONG_PLAY : SONG_PAUSE, dst, 64, 56);
    part(SONG_NEXT, dst, 128, 56);
    part(SONG_STOP, dst, 192, 56);
}

bool skin_slot(uint16_t *dst, unsigned slot, bool selected)
{
    if (slot >= 4)
        return false;
    int y = 16 + slot * 44;
    if (!part(selected ? SLOT_SELECTED : SLOT_LINE, dst, 0, y)) {
        if (selected)
            for (int j = y + 1; j < y + 43; j++)
                for (int x = 0; x < 256; x++)
                    dst[j * 256 + x] = 0xaca4;
    }
    part(SLOT0 + slot, dst, 0, y);
    unsigned light = 0;
    for (int x = 48; x < 224; x += 16) {
        unsigned c = dst[(y + 22) * 256 + x];
        light += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    }
    return light > 11 * 62;
}

bool skin_app_row(uint16_t *dst, unsigned row, bool selected)
{
    if (row >= 4)
        return false;
    int y = 24 + row * 34;
    if (!part(selected ? LAUNCH_SELECTED : LAUNCH_NORMAL, dst, 12, y) && selected) {
        for (int i = y + 1; i < y + 33; i++)
            for (int x = 12; x < 244; x++)
                dst[i * 256 + x] = 0xaca4;
    }
    unsigned light = 0;
    for (int x = 48; x < 224; x += 16) {
        unsigned c = dst[(y + 16) * 256 + x];
        light += (c & 31) + 2 * ((c >> 5) & 31) + ((c >> 10) & 31);
    }
    return light > 11 * 62;
}

// File-list skins use the same 0..9, colon, slash, A, P, M order as the
// standby font, with ten-pixel rows and tighter punctuation.
static void list_digits(uint16_t *dst, const char *text, int y)
{
    int width = 0;
    for (const char *c = text; *c; c++)
        width += *c == ':' ? 3 : *c == '/' ? 5 : 7;
    int x = 172 + (80 - width) / 2;
    for (; *text; text++) {
        int id = *text == ':' ? 10 : *text == '/' ? 11 : *text == 'A' ? 12
                 : *text == 'P' ? 13 : *text == 'M' ? 14 : *text - '0';
        int pad = id == 10 ? 2 : id == 11 ? 1 : 0;
        draw_layer_from(&active.part[LIST_DIGITS], dst, x - pad, y - 10 * id, 8, 150, id * 10,
                        id * 10 + 10);
        x += 7 - 2 * pad;
    }
}

void skin_clear_clock(uint16_t *dst)
{
    if (!walls || !active.part[LIST_CLOCK].data || !active.part[LIST_DIGITS].data)
        return;
    // Restore the underlying rectangle before each translucent repaint.
    for (int y = 88; y < 120; y++)
        for (int x = 172; x < 252; x++)
            dst[y * 256 + x] = 0x8000 | ((walls[y * 256 + x] & 0x739c) >> 2);
}

bool skin_browser_time(uint16_t *dst, unsigned year, unsigned month, unsigned day,
                       unsigned hour, unsigned minute, bool twelve)
{
    if (!walls || !active.part[LIST_CLOCK].data || !active.part[LIST_DIGITS].data || year > 9999 ||
        !month || month > 12 || !day || day > 31 || hour > 23 || minute > 59)
        return false;
    skin_clear_clock(dst);
    part(LIST_CLOCK, dst, 172, 88);
    char text[12];
    snprintf(text, sizeof text, "%04u/%02u/%02u", year, month, day);
    list_digits(dst, text, 93);
    snprintf(text, sizeof text, "%02u:%02u%s", clock_hour(hour, twelve), minute,
             twelve ? (hour < 12 ? "AM" : "PM") : "");
    list_digits(dst, text, 105);
    return true;
}

bool skin_browser_clock(uint16_t *dst, unsigned year, unsigned month, unsigned day, unsigned hour,
                        unsigned minute)
{
    return skin_browser_time(dst, year, month, day, hour, minute, false);
}

bool skin_page(uint16_t *dst, unsigned id)
{
    if (id >= WALL_COUNT)
        return false;
    unsigned char *raw = panel_data(id);
    if (!raw)
        return false;
    for (unsigned i=0;i<PIXELS;i++)
        dst[i] = 0x8000 | half(raw+8+2*i);
    free(raw);
    return true;
}

void skin_wall_progress(uint16_t *screen, unsigned pixels)
{
    if (pixels > 256)
        pixels = 256;
    if (!active.part[WALL_ON].data || !active.part[WALL_OFF].data) {
        fill_box(screen, 0, 176, 256, 16, 0x94a5);
        fill_box(screen, 0, 178, pixels, 12, 0xeb24);
        return;
    }
    for (unsigned y = 0; y < 16; y++) {
        uint16_t *row = screen + (176 + y) * 256;
        memcpy(row, active.part[WALL_ON].data + 8 + y * 512, pixels * 2);
        memcpy(row + pixels, active.part[WALL_OFF].data + 8 + y * 512 + pixels * 2,
               (256 - pixels) * 2);
    }
}

bool skin_image_overlay(uint16_t *screen)
{
    if (!skin_page(screen, IMAGE_OVERLAY))
        return false;
    // Image View uses green as the transparent color on its own hardware layer.
    for (unsigned i = 0; i < PIXELS; i++)
        if (screen[i] == 0x83e0)
            screen[i] = 0;
    return true;
}

void skin_choice(uint16_t *dst, int x, int y, bool radio, bool on)
{
    int off = radio ? RADIO_OFF : CHECK_OFF;
    int selected = radio ? RADIO_ON : CHECK_ON;
    int overlay = radio ? RADIO_OVERLAY : CHECK_OVERLAY;
    if (x<0 || y<0 || x>243 || y>179)
        return;
    if (on && !active.part[selected].data && active.part[overlay].data) {
        part(off,dst,x,y);
        part(overlay,dst,x,y);
    } else if (!part(on ? selected : off,dst,x,y)) {
        fill_box(dst,x,y,12,12,0xa94a);
        fill_box(dst,x+1,y+1,10,10,0xffff);
        if (on)
            fill_box(dst,x+3,y+3,6,6,0xaee4);
    }
}

void skin_memo_info(uint16_t *dst)
{
    if (!part(MEMO_INFO,dst,0,160))
        fill_box(dst,0,160,256,32,0x9ce7);
}
