// PackedImages01 native tiles. The archive is owned by the viewer.
// Format checked against IMGView 0.6 example.ipk. No sample data is bundled.
#include "ipk.h"
#include <stdlib.h>
#include <string.h>

extern int stbi_zlib_decode_buffer(char *, int, const char *, int);
enum { SIDE = 64, MAX_RAW = 384 + 192 * 64, MAX_PACKED = MAX_RAW + 128, CACHE = 24, EXPANDED = 64 };
typedef struct {
    unsigned id, stamp;
    uint16_t pixels[SIDE * SIDE];
} Tile;
struct IpkBody {
    FILE *file;
    unsigned w, h, columns, rows, mode, limit, indexed, clock;
    uint16_t quant[64];
    uint8_t input[MAX_PACKED], raw[MAX_RAW];
    Tile *tiles[EXPANDED];
    bool borrowed;
    unsigned offset[];
};
static unsigned half(const uint8_t *b) { return b[0] + 256u * b[1]; }
static unsigned word(const uint8_t *b) { return half(b) + (half(b + 2) << 16); }
int ipk_width(const IpkBody *page) { return page->w; }
int ipk_height(const IpkBody *page) { return page->h; }

IpkBody *ipk_open(FILE *f, unsigned at, unsigned limit)
{
    uint8_t b[128];
    if (!f || at > limit || limit - at < 16 || fseek(f, at, SEEK_SET) || fread(b, 1, 16, f) != 16)
        return NULL;
    unsigned w = word(b), h = word(b + 4), cols = half(b + 8), rows = half(b + 12),
             mode = half(b + 14);
    if (!w || !h || w > 10000 || h > 10000 || cols != (w + 63) / 64 || rows != (h + 63) / 64 ||
        mode > 2)
        return NULL;
    at += 16;
    if (mode) {
        if (limit - at < 128 || fread(b, 1, 128, f) != 128)
            return NULL;
        at += 128;
        for (int i = 0; i < 64; i++)
            if (!half(b + 2 * i) || half(b + 2 * i) > (mode == 2 ? 24200 : 255))
                return NULL;
    }
    if (cols * rows > (limit - at) / 4)
        return NULL;
    IpkBody *p = calloc(1, sizeof *p + (cols * rows + 1) * sizeof(unsigned));
    if (!p)
        return NULL;
    p->file = f;
    p->w = w;
    p->h = h;
    p->columns = cols;
    p->rows = rows;
    p->mode = mode;
    p->offset[0] = at;
    p->limit = limit;
    if (mode)
        for (int i = 0; i < 64; i++)
            p->quant[i] = half(b + 2 * i);
    return p;
}
unsigned ipk_pool_size(void) { return EXPANDED * sizeof(Tile); }
bool ipk_set_pool(IpkBody *p, void *pool, unsigned bytes)
{
    if (!p || !pool || (uintptr_t)pool % _Alignof(Tile) || p->borrowed || p->clock ||
        bytes < ipk_pool_size())
        return false;
    p->borrowed = true;
    for (int i = 0; i < EXPANDED; i++) {
        p->tiles[i] = (Tile *)pool + i;
        p->tiles[i]->stamp = p->tiles[i]->id = 0;
    }
    return true;
}

void ipk_close(IpkBody *p)
{
    if (p && !p->borrowed)
        for (int i = 0; i < CACHE; i++)
            free(p->tiles[i]);
    free(p);
}

// Inverse cosine basis scaled by 256. Keep the two passes in signed
// 32-bit range by rounding the horizontal result before the vertical pass.
static const int16_t basis[8][8] = {
    {91, 126, 118, 106, 91, 71, 49, 25},     {91, 106, 49, -25, -91, -126, -118, -71},
    {91, 71, -49, -126, -91, 25, 118, 106},  {91, 25, -118, -71, 91, 106, -49, -126},
    {91, -25, -118, 71, 91, -106, -49, 126}, {91, -71, -49, 126, -91, -25, 118, -106},
    {91, -106, 49, 25, -91, 126, -118, 71},  {91, -126, 118, -106, 91, -71, 49, -25},
};
static const uint8_t zig[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                                12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                                58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static void inverse(const IpkBody *p, int dc, const uint8_t *ac, unsigned n, int *dst)
{
    if (!n) {
        for (int i = 0; i < 64; i++)
            dst[i] = dc;
        return;
    }
    int coeff[64] = {0};
    for (unsigned i = 1; i <= n; i++) {
        int idx = zig[i];
        coeff[idx] = (int8_t)ac[i - 1] * (int)p->quant[idx];
    }
    for (int v = 0; v < 8; v++) {
        int line[8];
        for (int x = 0; x < 8; x++) {
            int sum = 0;
            for (int u = 0; u < 8; u++)
                sum += basis[x][u] * coeff[v * 8 + u];
            line[x] = (sum + 128) >> 8;
        }
        memcpy(coeff + 8 * v, line, sizeof line);
    }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int sum = 0;
            for (int v = 0; v < 8; v++)
                sum += basis[y][v] * coeff[v * 8 + x];
            dst[8 * y + x] = dc + ((sum + 64) >> 7);
        }
}
static unsigned component(int value)
{
    return value < 0 ? 0 : value > 1023 ? 31 : (unsigned)value >> 5;
}
// The 2.10 encoder stores scaled AAN coefficients. Its "411" unit is a
// 16x16 square with four luma blocks and one 8x8 block per chroma channel.
static int fixed(int x, int factor) { return (int)(((int64_t)x * factor) >> 8); }

static void axis(int *v, int stride, unsigned shift)
{
    int a = v[0] + v[4 * stride], b = v[0] - v[4 * stride];
    int c = v[2 * stride] + v[6 * stride];
    int d = fixed(v[2 * stride] - v[6 * stride], 362) - c;
    int even[] = {a + c, b + d, b - d, a - c};
    int near = v[stride] + v[7 * stride], far = v[3 * stride] + v[5 * stride];
    int u = v[stride] - v[7 * stride], w = v[5 * stride] - v[3 * stride];
    int cross = fixed(u + w, 473);
    int odd[4];
    odd[0] = near + far;
    odd[1] = cross + fixed(w, -669) - odd[0];
    odd[2] = fixed(near - far, 362) - odd[1];
    odd[3] = cross - fixed(u, 277) - odd[2];
    for (int i = 0; i < 4; i++) {
        v[i * stride] = (even[i] + odd[i]) >> shift;
        v[(7 - i) * stride] = (even[i] - odd[i]) >> shift;
    }
}

static unsigned dither(int value, int *carry)
{
    int sum = (value > 0 ? value : 0) + *carry;
    *carry = sum & 7;
    return sum > 255 ? 31 : (unsigned)sum >> 3;
}

static bool decode411(const IpkBody *p, unsigned bytes, uint16_t *dst)
{
    enum { DC_BYTES = 16 * 6 * 2 };
    if (bytes < DC_BYTES + 96 || bytes > DC_BYTES + 96 * 64)
        return false;
    unsigned pos = DC_BYTES;
    for (unsigned square = 0; square < 16; square++) {
        int planes[6][64] = {{0}};
        for (unsigned i = 0; i < 6; i++) {
            if (pos >= bytes)
                return false;
            unsigned n = p->raw[pos++];
            if (n > 63 || n > bytes - pos)
                return false;
            int *v = planes[i];
            v[0] = 2 * (int16_t)half(p->raw + 2 * (square * 6 + i));
            for (unsigned j = 1; j <= n; j++) {
                unsigned idx = zig[j];
                int scaled = (int8_t)p->raw[pos++] * (int)p->quant[idx];
                if (scaled < -32768 || scaled > 32767)
                    return false;
                v[idx] = scaled * 2;
            }
            if (!n) {
                int value = v[0] >> 6;
                for (unsigned j = 0; j < 64; j++)
                    v[j] = value;
            } else {
                for (int j = 0; j < 8; j++)
                    axis(v + j, 8, 0);
                for (int j = 0; j < 64; j += 8)
                    axis(v + j, 1, 6);
                // A malformed run can amplify far beyond normal 8-bit samples.
                // Bound the signed RGB conversion before multiplying by 10000.
                for (int j = 0; j < 64; j++)
                    if (v[j] < -32768 || v[j] > 32767)
                        return false;
            }
        }
        int red = 0, green = 0, blue = 0;
        unsigned base = (square / 4) * 16 * SIDE + (square % 4) * 16;
        for (unsigned y = 0; y < 16; y++) {
            for (unsigned x = 0; x < 16; x++) {
                int luma = 128 + planes[(y / 8) * 2 + x / 8][(y % 8) * 8 + x % 8];
                unsigned chroma = (y / 2) * 8 + x / 2;
                int cb = planes[4][chroma], cr = planes[5][chroma];
                unsigned r = dither((luma * 500 + 701 * cr) / 500, &red);
                unsigned g = dither((luma * 10000 - 3441 * cb - 7139 * cr) / 10000, &green);
                unsigned b = dither((luma * 5000 + 8859 * cb) / 5000, &blue);
                dst[base + y * SIDE + x] = 0x8000 | r | (g << 5) | (b << 10);
            }
        }
    }
    return pos == bytes;
}

static bool decode(IpkBody *p, unsigned id, unsigned bytes, uint16_t *dst)
{
    if (!p->mode) {
        unsigned w = p->w - id % p->columns * SIDE, h = p->h - id / p->columns * SIDE;
        if (w > SIDE)
            w = SIDE;
        if (h > SIDE)
            h = SIDE;
        // Full padded tiles take precedence. Compact edges have no row padding.
        unsigned colors = bytes >= 2 ? half(p->raw) : 0;
        unsigned table = colors && colors <= 256 ? 2 + 2 * colors : 0;
        if (bytes == 8192 || (table && bytes == table + 4096))
            w = h = SIDE;
        bool indexed = bytes != 2 * w * h;
        if (indexed && (!table || bytes != table + w * h))
            return false;
        for (unsigned y = 0; y < h; y++)
            for (unsigned x = 0; x < w; x++) {
                unsigned i = y * w + x;
                if (indexed) {
                    i = p->raw[table + i];
                    if (i >= colors)
                        return false;
                    i++;
                }
                dst[y * SIDE + x] = 0x8000 | half(p->raw + 2 * i);
            }
        return true;
    }
    if (p->mode == 2)
        return decode411(p,bytes,dst);
    if (bytes < 576)
        return false;
    // 64 blocks, each with three DC values followed by length-prefixed
    // signed AC runs. Work in quarter units until the RGB555 conversion.
    unsigned pos = 384;
    for (unsigned block = 0; block < 64; block++) {
        int plane[3][64];
        for (unsigned c = 0; c < 3; c++) {
            if (pos == bytes)
                return false;
            unsigned n = p->raw[pos++];
            if (n > 63 || n > bytes - pos)
                return false;
            inverse(p, (int)half(p->raw + block * 6 + 2 * c) - 512, p->raw + pos, n, plane[c]);
            pos += n;
        }
        for (unsigned i = 0; i < 64; i++) {
            int y = plane[0][i], u = plane[1][i], v = plane[2][i];
            unsigned r = component(y + ((359 * v) >> 8)),
                     g = component(y - ((88 * u + 183 * v) >> 8)),
                     b = component(y + ((454 * u) >> 8));
            dst[(block / 8 * 8 + i / 8) * 64 + block % 8 * 8 + i % 8] =
                0x8000 | r | (g << 5) | (b << 10);
        }
    }
    return pos == bytes;
}

static Tile *fetch(IpkBody *p, unsigned id, Tile *scratch)
{
    if (id >= p->rows * p->columns)
        return NULL;
    Tile **slot = &p->tiles[0];
    for (int i = 0; i < (p->borrowed ? EXPANDED : CACHE); i++) {
        Tile *t = p->tiles[i];
        if (t && t->id == id + 1) {
            t->stamp = ++p->clock;
            return t;
        }
        if (!t || (*slot && t->stamp < (*slot)->stamp))
            slot = &p->tiles[i];
    }
    unsigned packed = 0, raw = 0;
    // Only index as far as the requested tile. Bound every record by this
    // page, including skipped records and the last partial row.
    for (unsigned i = id < p->indexed ? id : p->indexed; i <= id; i++) {
        unsigned at = p->offset[i];
        uint8_t header[4];
        if (at > p->limit || p->limit - at < 4 || fseek(p->file, at, SEEK_SET) ||
            fread(header, 1, 4, p->file) != 4)
            return NULL;
        packed = half(header);
        raw = half(header + 2);
        if (!packed || !raw || packed > MAX_PACKED || raw > MAX_RAW || packed > p->limit - at - 4)
            return NULL;
        if (i == p->indexed) {
            p->offset[i + 1] = at + 4 + packed;
            p->indexed++;
        }
    }
    if (fread(p->input, 1, packed, p->file) != packed ||
        stbi_zlib_decode_buffer((char *)p->raw, raw, (char *)p->input, packed) != (int)raw)
        return NULL;
    if (scratch)
        return decode(p, id, raw, scratch->pixels) ? scratch : NULL;
    if (!*slot)
        *slot = malloc(sizeof(Tile));
    if (!*slot)
        for (int i = 0; i < CACHE; i++)
            if (p->tiles[i] && (!*slot || p->tiles[i]->stamp < (*slot)->stamp))
                slot = &p->tiles[i];
    if (!*slot)
        return NULL;
    Tile *t = *slot;
    t->id = 0;
    t->stamp = ++p->clock;
    if (!decode(p, id, raw, t->pixels))
        return NULL;
    t->id = id + 1;
    return t;
}

bool ipk_draw(IpkBody *p, uint16_t *screen, unsigned zoom, unsigned left, unsigned top)
{
    if (!p || !screen || (zoom != 50 && zoom != 100 && zoom != 200))
        return false;
    unsigned w = p->w * zoom / 100, h = p->h * zoom / 100;
    if (!w)
        w = 1;
    if (!h)
        h = 1;
    if (left > (w > 256 ? w - 256 : 0) || top > (h > 192 ? h - 192 : 0))
        return false;
    unsigned ox = w < 256 ? (256 - w) / 2 : 0, oy = h < 192 ? (192 - h) / 2 : 0;
    // A 64-pixel source tile spans 32, 64 or 128 screen pixels. Keep
    // source positions in half-pixels so odd 200% pan offsets stay exact.
    unsigned shift = zoom == 50 ? 5 : zoom == 100 ? 6 : 7;
    unsigned step = zoom == 50 ? 4 : zoom == 100 ? 2 : 1;
    for (unsigned y = 0; y < h && y < 192;) {
        unsigned ty = (y + top) >> shift, bottom = ((ty + 1) << shift) - top;
        if (bottom > 192)
            bottom = 192;
        if (bottom > h)
            bottom = h;
        for (unsigned x = 0; x < w && x < 256;) {
            unsigned tx = (x + left) >> shift, right = ((tx + 1) << shift) - left;
            if (right > 256)
                right = 256;
            if (right > w)
                right = w;
            Tile *tile = fetch(p, ty * p->columns + tx, NULL);
            if (!tile)
                return false;
            for (unsigned j = y; j < bottom; j++) {
                unsigned sy = ((j + top) * step / 2) % SIDE;
                const uint16_t *line = tile->pixels + sy * SIDE;
                unsigned sx = ((x + left) * step) % (2 * SIDE);
                for (unsigned i = x; i < right; i++, sx += step)
                    screen[(oy + j) * 256 + ox + i] = line[sx / 2];
            }
            x = right;
        }
        y = bottom;
    }
    return true;
}

// Use one temporary tile so a later zoom can still attach the expansion pool.
// Sample in tile order, even when the page is wider than the cache.
uint8_t *ipk_fit(IpkBody *p, int *width, int *height)
{
    if (!p)
        return NULL;
    unsigned w = p->w, h = p->h;
    if (w > 256 || h > 192) {
        if (w * 192 >= h * 256) {
            h = (h * 256 + w - 1) / w;
            w = 256;
        } else {
            w = (w * 192 + h - 1) / h;
            h = 192;
        }
    }
    uint8_t *rgb = malloc(3 * w * h);
    Tile *scratch = malloc(sizeof *scratch);
    if (!rgb || !scratch)
        goto fail;
    for (unsigned y = 0; y < h;) {
        unsigned ty = y * p->h / h / SIDE;
        unsigned end_y = ((ty + 1) * SIDE * h + p->h - 1) / p->h;
        for (unsigned x = 0; x < w;) {
            unsigned tx = x * p->w / w / SIDE;
            unsigned end_x = ((tx + 1) * SIDE * w + p->w - 1) / p->w;
            Tile *t = fetch(p, ty * p->columns + tx, scratch);
            if (!t)
                goto fail;
            for (unsigned j = y; j < end_y && j < h; j++)
                for (unsigned i = x; i < end_x && i < w; i++) {
                    unsigned c = t->pixels[(j * p->h / h % SIDE) * SIDE + i * p->w / w % SIDE];
                    for (unsigned k = 0; k < 3; k++)
                        rgb[3 * (j * w + i) + k] = ((c >> (5 * k)) & 31) * 8;
                }
            x = end_x;
        }
        y = end_y;
    }
    free(scratch);
    *width = w;
    *height = h;
    return rgb;
fail:
    free(scratch);
    free(rgb);
    return NULL;
}
