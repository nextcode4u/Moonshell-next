#include "memo.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

void memo_blank(MemoPage *page)
{
    memset(page->pixels, 255, sizeof page->pixels);
    page->dirty = false;
}

void memo_stroke(MemoPage *page, uint16_t *screen, int x, int y, int end_x, int end_y,
                 uint16_t color, int radius)
{
    if ((unsigned)x >= MEMO_W || (unsigned)y >= MEMO_H || (unsigned)end_x >= MEMO_W ||
        (unsigned)end_y >= MEMO_H || (unsigned)radius > 6)
        return;
    int dx = abs(end_x - x), dy = -abs(end_y - y), error = dx + dy;
    for (;;) {
        for (int j = -radius; j <= radius; j++)
            for (int i = -radius; i <= radius; i++) {
                if ((unsigned)(x + i) >= MEMO_W || (unsigned)(y + j) >= MEMO_H ||
                    i * i + j * j > radius * radius)
                    continue;
                uint16_t *dst = &page->pixels[y + j][x + i];
                if (*dst != color) {
                    *dst = color;
                    screen[(y + j) * MEMO_W + x + i] = color;
                    page->dirty = true;
                }
            }
        if (x == end_x && y == end_y)
            break;
        int e = error * 2;
        if (e >= dy) {
            error += dy;
            x += x < end_x ? 1 : -1;
        }
        if (e <= dx) {
            error += dx;
            y += y < end_y ? 1 : -1;
        }
    }
}

static uint32_t get32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(uint8_t *p, uint32_t n)
{
    for (int i = 0; i < 4; i++)
        p[i] = n >> (i * 8);
}

bool memo_read(MemoPage *page, FILE *file)
{
    uint8_t h[54], row[MEMO_W * 3];
    if (fread(h, 1, 54, file) != 54 || memcmp(h, "BM", 2) || get32(h + 14) != 40 ||
        get32(h + 26) != 0x180001 || get32(h + 30) != 0 || get32(h + 10) != 54)
        return false;
    unsigned w = get32(h + 18), height = get32(h + 22);
    if (!w || w > MEMO_W || !height || height > MEMO_H)
        return false;
    unsigned bytes = (w * 3 + 3) & ~3u;
    memo_blank(page);
    for (unsigned j = 0; j < height; j++) {
        if (fread(row, 1, bytes, file) != bytes)
            return false;
        for (unsigned i = 0; i < w; i++)
            page->pixels[(MEMO_H - height) / 2 + height - j - 1][(MEMO_W - w) / 2 + i] =
                0x8000 | (row[3 * i + 2] >> 3) | ((row[3 * i + 1] >> 3) << 5) |
                ((row[3 * i] >> 3) << 10);
    }
    return !ferror(file);
}

bool memo_empty(const MemoPage *page)
{
    for (int y = 0; y < MEMO_H; y++)
        for (int x = 0; x < MEMO_W; x++)
            if (page->pixels[y][x] != 0xffff)
                return false;
    return true;
}

bool memo_write(const MemoPage *page, FILE *file)
{
    int l = MEMO_W, t = MEMO_H, r = -1, b = -1;
    for (int y = 0; y < MEMO_H; y++)
        for (int x = 0; x < MEMO_W; x++)
            if (page->pixels[y][x] != 0xffff) {
                if (x < l)
                    l = x;
                if (x > r)
                    r = x;
                if (y < t)
                    t = y;
                if (y > b)
                    b = y;
            }
    if (r < 0)
        return false;
    l = l < 2 ? 0 : l - 2;
    t = t < 2 ? 0 : t - 2;
    r = r + 2 >= MEMO_W ? MEMO_W - 1 : r + 2;
    b = b + 2 >= MEMO_H ? MEMO_H - 1 : b + 2;
    unsigned w = r - l + 1, height = b - t + 1, bytes = (3 * w + 3) & ~3u;
    uint8_t h[54] = {'B', 'M'}, row[MEMO_W * 3] = {0};
    put32(h + 2, 54 + bytes * height);
    put32(h + 10, 54);
    put32(h + 14, 40);
    put32(h + 18, w);
    put32(h + 22, height);
    put32(h + 26, 0x180001);
    put32(h + 34, bytes * height);
    put32(h + 38, 3780);
    put32(h + 42, 3780);
    if (fwrite(h, 1, 54, file) != 54)
        return false;
    for (int y = b; y >= t; y--) {
        for (unsigned i = 0; i < w; i++) {
            uint16_t c = page->pixels[y][l + i];
            for (int k = 0; k < 3; k++) {
                unsigned v = (c >> (5 * k)) & 31;
                row[3 * i + 2 - k] = (v << 3) | (v >> 2);
            }
        }
        if (fwrite(row, 1, bytes, file) != bytes)
            return false;
    }
    return !ferror(file);
}

bool memo_save(const MemoPage *page, const char *timestamp, char name[MEMO_NAME])
{
    if (!*timestamp || strlen(timestamp) > 20 ||
        strspn(timestamp, "0123456789-_") != strlen(timestamp))
        return false;
    for (unsigned i = 0; i < 1000; i++) {
        if (i)
            snprintf(name, MEMO_NAME, "MoonMemo_%s_%03u.bmp", timestamp, i);
        else
            snprintf(name, MEMO_NAME, "MoonMemo_%s.bmp", timestamp);
        errno = 0;
        FILE *file = fopen(name, "wbx");
        if (!file) {
            if (errno == EEXIST)
                continue;
            return false;
        }
        bool ok = memo_write(page, file);
        if (fclose(file) || !ok) {
            remove(name);
            return false;
        }
        return true;
    }
    return false;
}

void memo_begin(MemoBrush *brush, uint16_t ink, bool thick)
{
    memset(brush->coverage, 0, sizeof brush->coverage);
    brush->ink = ink;
    brush->thick = thick || ink == 0xffff;
}

// Match the 2x brush footprints in proc_MemoEdit.cpp. Recompute from the undo
// image so slow movement and duplicate stylus samples do not darken joins.
static uint16_t blend_ink(const MemoBrush *brush, unsigned mask, uint16_t original)
{
    if (brush->ink == 0xffff)
        return 0xffff;
    unsigned count = (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1) + ((mask >> 3) & 1);
    int amount = count * (brush->thick && brush->ink == 0x8000 ? 6 : 8);
    unsigned result = 0x8000;
    for (int bit = 0; bit <= 10; bit += 5) {
        int component = (original >> bit) & 31;
        component += ((brush->ink >> bit) & 31) ? amount / 2 : -amount;
        result |= (unsigned)(component < 0 ? 0 : component > 31 ? 31 : component) << bit;
    }
    return result;
}

static void stamp(MemoBrush *brush, const MemoPage *base, MemoPage *page, uint16_t *screen, int cx,
                  int cy)
{
    static const int inset[2][8] = {{1, 0, 0, 1}, {2, 1, 0, 0, 0, 0, 1, 2}};
    int radius = brush->thick ? 4 : 2;
    for (int j = -radius; j < radius; j++) {
        int sy = cy + j;
        if ((unsigned)sy >= 2 * MEMO_H)
            continue;
        int span = radius - inset[brush->thick][j + radius];
        for (int i = -span; i < span; i++) {
            int sx = cx + i;
            if ((unsigned)sx >= 2 * MEMO_W)
                continue;
            unsigned at = (sy / 2) * MEMO_W + sx / 2;
            unsigned shift = (at & 1) * 4;
            unsigned bit = 1u << (shift + (sy & 1) * 2 + (sx & 1));
            uint8_t *packed = &brush->coverage[at / 2];
            if (*packed & bit)
                continue;
            *packed |= bit;
            uint16_t c = blend_ink(brush, (*packed >> shift) & 15, base->pixels[sy / 2][sx / 2]);
            if (page->pixels[sy / 2][sx / 2] != c) {
                page->pixels[sy / 2][sx / 2] = screen[at] = c;
                page->dirty = true;
            }
        }
    }
}

void memo_drag(MemoBrush *brush, const MemoPage *base, MemoPage *page, uint16_t *screen, int x,
               int y, int end_x, int end_y)
{
    if ((unsigned)x >= MEMO_W || (unsigned)y >= MEMO_H || (unsigned)end_x >= MEMO_W ||
        (unsigned)end_y >= MEMO_H)
        return;
    int dx = 2 * (end_x - x), dy = 2 * (end_y - y);
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    stamp(brush, base, page, screen, 2 * x, 2 * y);
    for (int i = 1; i <= steps; i++)
        stamp(brush, base, page, screen, 2 * x + i * dx / steps, 2 * y + i * dy / steps);
}
