#include <nds.h>
#include "view.h"
#include "settings.h"
#include "skin.h"
#include "classic.h"
#include "wallpaper.h"
#include "launch.h"
#include "expansion.h"
#include "gallery.h"
#include "photo.h"
#include "art.h"
#include "plugins.h"
#include "aac.h"
#include <strings.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 8192
#include "../stb/stb_image.h"
#include "jpeg_preview.h"

static unsigned char *pixels;
static int width, height, bg, left, top;
static unsigned orientation, original_width, original_height;
bool photo_preview;
static FILE *archive;
static IpkBody *body;
static void *expanded;
bool picture_expanded(void) { return expanded != NULL; }

static void close_body(void)
{
    ipk_close(body);
    body = NULL;
    if (expanded) {
        slot2_free(expanded);
        expanded = NULL;
        peripheralSlot2Close();
    }
}

static void expand_body(void)
{
    if (!body || !plugins.expansion || !expansion_detect())
        return;
    if (peripheralSlot2RamSize() >= ipk_pool_size() + 4096 &&
        peripheralSlot2Open(SLOT2_PERIPHERAL_EXTRAM)) {
        void *pool = slot2_malloc(ipk_pool_size());
        if (pool && ipk_set_pool(body, pool, ipk_pool_size())) {
            expanded = pool;
            return;
        }
        if (pool)
            slot2_free(pool);
    }
    peripheralSlot2Close();
}
unsigned picture_count, picture_index;
static int last_w, last_h;
static unsigned rendered_zoom;
static int overlay = -1;
static uint8_t previous_bank;
static bool new_picture;

void picture_controls(void)
{
    if (overlay < 0)
        return;
    if (prefs.hide_photo_controls) {
        bgHide(overlay);
        return;
    }
    uint16_t *icons = bgGetGfxPtr(overlay);
    if (!skin_image_overlay(icons))
        classic_photo_icons(icons);
    bgShow(overlay);
}

int picture_width(void) { return body ? ipk_width(body) : width; }
int picture_height(void) { return body ? ipk_height(body) : height; }

void picture_draw(unsigned zoom, int dx, int dy)
{
    int w = width, h = height;
    if (zoom) {
        w = picture_width() * zoom / 100;
        h = picture_height() * zoom / 100;
    } else {
        PhotoRect fit = photo_fit(w, h);
        w = fit.w;
        h = fit.h;
    }
    if (!w)
        w = 1;
    if (!h)
        h = 1;
    if (last_w != w || last_h != h) {
        left = last_w <= 256 ? (w - 256) / 2 : (left + 128) * w / last_w - 128;
        top = last_h <= 192 ? (h - 192) / 2 : (top + 96) * h / last_h - 96;
    }
    if (new_picture && zoom) {
        unsigned corner = prefs.compact_browser ? 0 : prefs.photo_corner;
        left = photo_start(corner, 1, w, 256);
        top = photo_start(corner, 0, h, 192);
        new_picture = false;
    }
    int old_left = left, old_top = top;
    left += dx;
    top += dy;
    if (left > w - 256)
        left = w - 256;
    if (top > h - 192)
        top = h - 192;
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    // At an edge, key repeat and stylus movement can request the exact same
    // viewport. Avoid decoding IPK tiles again. Fit can use a different
    // source from 100% even when the dimensions happen to match.
    if (w == last_w && h == last_h && zoom == rendered_zoom &&
        left == old_left && top == old_top)
        return;
    rendered_zoom = zoom;
    u16 *screen = bgGetGfxPtr(bg);
    int x0 = w < 256 ? (256 - w) / 2 : 0, y0 = h < 192 ? (192 - h) / 2 : 0;
    // A smaller fitted image leaves part of the zoomed frame visible unless
    // the letterbox is cleared. Panning at the same size needs no extra fill.
    if (w != last_w || h != last_h)
        dmaFillHalfWords(0, screen, 256 * 192 * 2);
    last_w = w;
    last_h = h;
    if (body && zoom) {
        if (ipk_draw(body, screen, zoom, left, top))
            return;
        // A damaged or unsupported tile should not strand the reader.
        close_body();
        photo_preview = true;
        last_w = last_h = left = top = 0;
        picture_draw(zoom, 0, 0);
        return;
    }
    int step = orientation >= 5 ? original_width : 1;
    if (orientation == 2 || orientation == 3 || orientation == 6 || orientation == 7)
        step = -step;
    int offsets[256];
    for (int x = 0; x < w && x < 256; x++)
        offsets[x] = ((x + left) * width / w) * step;
    for (int y = 0; y < h && y < 192; y++) {
        unsigned start =
            photo_index(orientation, original_width, original_height, 0, (y + top) * height / h);
        unsigned char *row = pixels + 3 * start;
        for (int x = 0; x < w && x < 256; x++) {
            unsigned char *p = row + 3 * offsets[x];
            screen[(y + y0) * 256 + x + x0] = RGB15(p[0] >> 3, p[1] >> 3, p[2] >> 3) | BIT(15);
        }
    }
}

static unsigned char *embedded(FILE *f, Photo info, int *w, int *h)
{
    if (!info.bytes || fseek(f, info.offset, SEEK_SET))
        return NULL;
    unsigned char *data = malloc(info.bytes), *rgb = NULL;
    int c;
    if (data && fread(data, 1, info.bytes, f) == info.bytes &&
        stbi_info_from_memory(data, info.bytes, w, h, &c) && *w > 0 && *h > 0 && *w <= 512 &&
        *h <= 512 && *w * *h <= 128 * 1024)
        rgb = stbi_load_from_memory(data, info.bytes, w, h, &c, 3);
    free(data);
    return rgb;
}

bool picture_preview(const char *path, uint16_t *screen)
{
    const char *ext = strrchr(path, '.');
    if (ext && !strcasecmp(ext, ".dpg")) {
        FILE *f = fopen(path, "rb");
        if (!f)
            return false;
        uint16_t *small = malloc(64 * 48 * 2);
        bool ok = small && gallery_movie(f, small);
        if (ok)
            for (int y = 0; y < 48; y++)
                memcpy(screen + (y + 60) * 256 + 184, small + y * 64, 128);
        free(small);
        fclose(f);
        return ok;
    }
    bool book = ext && !strcasecmp(ext, ".ipk");
    if (!ext || (!book && strcasecmp(ext, ".jpg") && strcasecmp(ext, ".jpeg")))
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    Photo info = book ? (Photo){.orientation = 1} : photo_info(f);
    int w, h;
    unsigned char *rgb = book ? gallery_cover(f, &w, &h) : embedded(f, info, &w, &h);
    fclose(f);
    if (!rgb)
        return false;
    int ow = info.orientation >= 5 ? h : w, oh = info.orientation >= 5 ? w : h;
    int tw = ow > oh ? 64 : 64 * ow / oh, th = oh > ow ? 64 : 64 * oh / ow;
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            unsigned char *p =
                rgb + 3 * photo_index(info.orientation, w, h, x * ow / tw, y * oh / th);
            screen[(54 + y + (64 - th) / 2) * 256 + 184 + x + (64 - tw) / 2] =
                RGB15(p[0] >> 3, p[1] >> 3, p[2] >> 3) | BIT(15);
        }
    stbi_image_free(rgb);
    return true;
}

bool picture_open(const char *path, unsigned zoom)
{
    int channels;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    Photo info = photo_info(f);
    rewind(f);
    pixels = NULL;
    picture_index = 0;
    picture_count = 0;
    const char *ext = strrchr(path, '.');
    if (ext && !strcasecmp(ext, ".ipk")) {
        picture_count = gallery_count(f);
        if (picture_count)
            pixels = gallery_find(f, picture_count, &picture_index, 1, &width, &height, &body);
    } else if (stbi_info_from_file(f, &width, &height, &channels) && width > 0 && height > 0 &&
               width <= 2048 && height <= 2048 &&
               width * height <= (isDSiMode() ? 1500000 : 262144)) {
        rewind(f);
        pixels = stbi_load_from_file(f, &width, &height, &channels, 3);
    }
    expand_body();
    photo_preview = !pixels || (picture_count && !body);
    if (!pixels)
        pixels = embedded(f, info, &width, &height);
    if (!pixels && ext && (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")))
        pixels = jpeg_preview(f, &width, &height);
    if (!pixels && ext && !strcasecmp(ext, ".bmp"))
        pixels = bmp_preview(f, &width, &height);
    if (pixels && picture_count)
        archive = f;
    else
        fclose(f);
    if (!pixels)
        return false;
    original_width = width;
    original_height = height;
    orientation = info.orientation;
    if (orientation >= 5) {
        width = original_height;
        height = original_width;
    }
    videoSetMode(MODE_5_2D);
    bgHide(0);
    bg = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);

    if (!prefs.compact_browser) {
        // Keep the controls separate from the image and wallpaper snapshots.
        previous_bank = VRAM_B_CR;
        vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
        overlay = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 8, 0);
        bgSetPriority(overlay, 0);
        bgSetPriority(bg, 1);
        picture_controls();
    }
    last_w = last_h = left = top = 0;
    new_picture = true;
    picture_draw(zoom, 0, 0);
    return true;
}

bool picture_move(int step)
{
    if (!archive || (step < 0 && !picture_index) ||
        (step > 0 && picture_index + 1 >= picture_count))
        return false;
    int w, h;
    unsigned next = (int)picture_index + step;
    IpkBody *next_body;
    unsigned char *rgb = gallery_find(archive, picture_count, &next, step, &w, &h, &next_body);
    if (!rgb)
        return false;
    stbi_image_free(pixels);
    close_body();
    body = next_body;
    expand_body();
    photo_preview = !body;
    pixels = rgb;
    width = original_width = w;
    height = original_height = h;
    picture_index = next;
    new_picture = true;
    last_w = last_h = left = top = 0;
    return true;
}

void picture_reposition(unsigned zoom)
{
    new_picture = true;
    last_w = last_h = 0;
    picture_draw(zoom, 0, 0);
}

unsigned picture_percent(void)
{
    if (rendered_zoom)
        return rendered_zoom;
    int percent = (last_w * 100 + picture_width() / 2) / picture_width();
    return percent > 0 ? percent : 1;
}

void picture_overview(uint16_t *dst)
{
    bool classic = !prefs.compact_browser;
    PhotoRect map =
        classic ? photo_fit(picture_width(), picture_height()) : photo_map(last_w, last_h);
    if (!map.w)
        return;
    if (classic && (map.w != 256 || map.h != 192))
        dmaFillHalfWords(0xe318, dst, 256 * 192 * 2);
    PhotoRect box = photo_window(map, last_w, last_h, left, top);
    // Resample only the decoded preview. Never read IPK tiles for the overview.
    int xs[256];
    int step = orientation >= 5 ? original_width : 1;
    if (orientation == 2 || orientation == 3 || orientation == 6 || orientation == 7)
        step = -step;
    for (int x = 0; x < map.w; x++)
        xs[x] = (x * width / map.w) * step;
    for (int y = 0; y < map.h; y++) {
        int sy = y * height / map.h;
        int py = y + map.y;
        const uint8_t *row =
            pixels + 3 * photo_index(orientation, original_width, original_height, 0, sy);
        for (int x = 0; x < map.w; x++) {
            int px = x + map.x;
            const unsigned char *p = row + 3 * xs[x];
            uint16_t color = RGB15(p[0] >> 3, p[1] >> 3, p[2] >> 3) | BIT(15);
            int dx = px - box.x, dy = py - box.y;
            bool inside = dx >= 0 && dy >= 0 && dx < box.w && dy < box.h;
            if (classic) {
                if (inside && (last_w > 256 || last_h > 192))
                    color = 0x8000 | ((color & 0x7bde) >> 1);
            } else if (!inside)
                color = 0x8000 | ((color & 0x7bde) >> 1);
            else if (!dx || !dy || dx == box.w - 1 || dy == box.h - 1)
                color = 0x83ff;
            dst[py * 256 + px] = color;
        }
    }
}

bool picture_locate(unsigned zoom, int x, int y, bool start)
{
    PhotoRect map = prefs.compact_browser ? photo_map(last_w, last_h)
                                          : photo_fit(picture_width(), picture_height());
    static PhotoGrip grip;
    if (!map.w || (start && (x < map.x || x >= map.x + map.w || y < map.y || y >= map.y + map.h)))
        return false;
    if (start)
        photo_grab(&grip, photo_window(map, last_w, last_h, left, top), x, y, left, top);
    int dx = photo_drag_offset(x - map.x, grip.x - map.x, grip.left, map.w, last_w, 256) - left;
    int dy = photo_drag_offset(y - map.y, grip.y - map.y, grip.top, map.h, last_h, 192) - top;
    if (dx || dy)
        picture_draw(zoom, dx, dy);
    return true;
}

bool picture_wallpaper(unsigned layout, unsigned pastel)
{
    if (!layout)
        return wallpaper_apply(bgGetGfxPtr(bg), false, pastel);
    return wallpaper_span(pixels, original_width, original_height, orientation, layout == 2, pastel);
}

void picture_close(void)
{
    if (archive)
        fclose(archive);
    close_body();
    archive = NULL;
    if (overlay >= 0) {
        bgHide(overlay);
        VRAM_B_CR = previous_bank;
        overlay = -1;
    }
    picture_count = 0;
    stbi_image_free(pixels);
    pixels = NULL;
    videoSetMode(MODE_0_2D);
}

static bool thumbnail(FILE *f, unsigned bytes, uint16_t *dst, bool mp4)
{
    if (!bytes || bytes > 512 * 1024)
        return false;
    unsigned char *src = malloc(bytes);
    if (!src)
        return false;
    int w, h, c;
    unsigned char *rgb = NULL;
    if (fread(src, 1, bytes, f) == bytes && stbi_info_from_memory(src, bytes, &w, &h, &c) &&
        w > 0 && h > 0) {
        if (src[0] == 0xff && bytes >= 2 && src[1] == 0xd8 && (w > 384 || h > 384)) {
            rgb = jpeg_reduced(NULL, src, bytes, &w, &h);
            if (rgb)
                mp4 = false; // Reduced JPEGs have three channels, even in M4A.
        }
        if (!rgb && w <= 768 && h <= 768 && (isDSiMode() || w * h <= 262144))
            rgb = stbi_load_from_memory(src, bytes, &w, &h, &c, mp4 ? 4 : 3);
    }
    free(src);
    if (!rgb)
        return false;
    int tw = w > h ? 72 : 72 * w / h, th = h > w ? 72 : 72 * h / w;
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            unsigned char *p = rgb + (mp4 ? 4 : 3) * ((y * h / th) * w + x * w / tw);
            unsigned char blended[3];
            if (mp4 && p[3] < 255) {
                for (int i = 0; i < 3; i++) {
                    unsigned bg = (plugins.background >> (16 - i * 8)) & 255;
                    blended[i] = (p[i] * p[3] + bg * (255 - p[3]) + 127) / 255;
                }
                p = blended;
            }
            dst[(y + 116 + (72 - th) / 2) * 256 + x + (256 - tw) / 2] =
                BIT(15) | RGB15(p[0] >> 3, p[1] >> 3, p[2] >> 3);
        }
    stbi_image_free(rgb);
    return true;
}

bool art_show(const char *path, uint16_t *dst, TrackInfo *info, bool show_cover)
{
    *info = (TrackInfo){0};
    const char *ext = strrchr(path, '.');
    bool mp4 = aac_file(ext);
    if (mp4)
        aac_metadata(info);
    if ((mp4 && info->bytes && show_cover) || (ext && !strcasecmp(ext, ".mp3"))) {
        FILE *f = fopen(path, "rb");
        if (f) {
            if (!mp4)
                id3_scan(f, info, show_cover);
            bool ok = info->bytes && !fseek(f, info->offset, SEEK_SET) &&
                      thumbnail(f, info->bytes, dst, mp4);
            fclose(f);
            if (ok)
                return true;
        }
    }
    if (!show_cover)
        return false;
    const char *names[] = {"jacket.bmp", "cover.jpg", "cover.png"};
    for (unsigned i = 0; i < 3; i++) {
        char cover_path[MEDIA_PATH];
        if (!art_path(path, names[i], cover_path, sizeof cover_path))
            continue;
        FILE *f = fopen(cover_path, "rb");
        if (!f)
            continue;
        bool ok = false;
        if (!fseek(f, 0, SEEK_END)) {
            long size = ftell(f);
            rewind(f);
            ok = size > 0 && thumbnail(f, size, dst, false);
        }
        fclose(f);
        if (ok)
            return true;
    }
    return false;
}
