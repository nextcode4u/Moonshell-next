#include <nds.h>
#include "view.h"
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
#define STBI_MAX_DIMENSIONS 2048
#include "../stb/stb_image.h"

static unsigned char *pixels;
static int width, height, bg, left, top;

void picture_draw(bool zoom, int dx, int dy)
{
    int w = width, h = height;
    if (!zoom && (w > 256 || h > 192)) {
        if (w * 192 > h * 256) {
            h = h * 256 / w;
            w = 256;
        } else {
            w = w * 192 / h;
            h = 192;
        }
    }
    if (!w)
        w = 1;
    if (!h)
        h = 1;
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
    u16 *screen = bgGetGfxPtr(bg);
    int x0 = w < 256 ? (256 - w) / 2 : 0, y0 = h < 192 ? (192 - h) / 2 : 0;
    // A smaller fitted image leaves part of the zoomed frame visible unless
    // the letterbox is cleared. Panning at the same size needs no extra fill.
    if (!zoom && (w < 256 || h < 192))
        dmaFillHalfWords(0, screen, 256 * 192 * 2);
    unsigned xs[256];
    for (int x = 0; x < w && x < 256; x++)
        xs[x] = (x + left) * width / w;
    for (int y = 0; y < h && y < 192; y++) {
        unsigned char *row = pixels + 3 * ((y + top) * height / h) * width;
        for (int x = 0; x < w && x < 256; x++) {
            unsigned char *p = row + 3 * xs[x];
            screen[(y + y0) * 256 + x + x0] = RGB15(p[0] >> 3, p[1] >> 3, p[2] >> 3) | BIT(15);
        }
    }
}

bool picture_open(const char *path)
{
    int channels;
    if (!stbi_info(path, &width, &height, &channels) || width <= 0 || height <= 0 || width > 2048 ||
        height > 2048 || width * height > (isDSiMode() ? 1500000 : 262144))
        return false;
    pixels = stbi_load(path, &width, &height, &channels, 3);
    if (!pixels)
        return false;
    videoSetMode(MODE_5_2D);
    bgHide(0);
    bg = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);

    left = top = 0;
    picture_draw(false, 0, 0);
    return true;
}

void picture_close(void)
{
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
        w > 0 && h > 0 && w <= 768 && h <= 768 && (isDSiMode() || w * h <= 262144))
        rgb = stbi_load_from_memory(src, bytes, &w, &h, &c, mp4 ? 4 : 3);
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
        FILE *f = fopen(names[i], "rb");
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
