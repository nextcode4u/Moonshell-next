// Include after stb_image's implementation. For 4:2:0 video, resample the
// two chroma rows just as stb does, then write RGB555 straight to the back page.
#pragma once
#include <stdint.h>
#include <stdbool.h>
static inline unsigned jpeg_level(int value)
{
    int level = value >> 23;
    return (unsigned)level <= 31 ? level : level < 0 ? 0 : 31;
}

bool jpeg_frame420(const uint8_t *src, unsigned bytes, uint16_t *dst, int w, int h)
{
    if (w <= 0 || w > 256 || h <= 0 || h > 192)
        return false;
    stbi__jpeg *j = calloc(1, sizeof *j);
    if (!j)
        return false;
    stbi__context ctx;
    stbi__start_mem(&ctx, src, bytes);
    ctx.img_n = 0;
    j->s = &ctx;
    stbi__setup_jpeg(j);
    bool ok = stbi__decode_jpeg_header(j, STBI__SCAN_header) && ctx.img_x == (unsigned)w &&
              ctx.img_y == (unsigned)h && ctx.img_n == 3 && j->rgb != 3 &&
              (j->app14_color_transform || j->jfif) && j->img_comp[0].h == 2 &&
              j->img_comp[0].v == 2 && j->img_comp[1].h == 1 && j->img_comp[1].v == 1 &&
              j->img_comp[2].h == 1 && j->img_comp[2].v == 1;
    if (!ok) {
        free(j);
        return false;
    }
    stbi__rewind(&ctx);
    memset(j, 0, sizeof *j);
    j->s = &ctx;
    ctx.img_n = 0;
    stbi__setup_jpeg(j);
    ok = stbi__decode_jpeg_image(j) && j->rgb != 3 && (j->app14_color_transform || j->jfif);
    if (ok) {
        uint8_t chroma[2][256];
        dst += ((192 - h) / 2) * 256 + (256 - w) / 2;
        for (int y = 0; y < h; y++, dst += 256) {
            int row = y / 2;
            int other = row + ((y & 1) ? 1 : -1);
            if (other < 0 || other >= (h + 1) / 2)
                other = row;
            for (int k = 0; k < 2; k++) {
                uint8_t *plane = j->img_comp[k + 1].data;
                int stride = j->img_comp[k + 1].w2;
                stbi__resample_row_hv_2(chroma[k], plane + row * stride,
                                        plane + other * stride, (w + 1) / 2, 2);
            }
            const uint8_t *luma = j->img_comp[0].data + y * j->img_comp[0].w2;
            for (int x = 0; x < w; x++) {
                // Match stb's fixed-point rounding, including the green term.
                int u = chroma[0][x] - 128, v = chroma[1][x] - 128;
                int base = (luma[x] << 20) + (1 << 19);
                unsigned r = jpeg_level(base + v * (5743 << 8));
                unsigned g = jpeg_level(base - v * (2925 << 8) + ((-u * (1410 << 8)) & -65536));
                unsigned b = jpeg_level(base + u * (7258 << 8));
                dst[x] = 0x8000 | r | (g << 5) | (b << 10);
            }
        }
    }
    stbi__cleanup_jpeg(j);
    free(j);
    return ok;
}
