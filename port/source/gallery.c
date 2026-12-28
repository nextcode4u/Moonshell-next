// PackedImages01 layout from FishShell2 proc_FileList/cipk_simple.cpp.
// Read one preview at a time. The compressed image body stays on the card.
#include "gallery.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern int stbi_zlib_decode_buffer(char *, int, const char *, int);
static unsigned half(const unsigned char *p) { return p[0] + 256 * p[1]; }
static uint32_t word(const unsigned char *p) { return half(p) | ((uint32_t)half(p + 2) << 16); }
static long file_size(FILE *f)
{
    if (fseek(f, 0, SEEK_END))
        return -1;
    return ftell(f);
}
static unsigned page_count(FILE *f, long bytes)
{
    uint8_t h[16];
    if (bytes < 520 || bytes > INT_MAX || fseek(f, 0, SEEK_SET) || fread(h, 1, 16, f) != 16 ||
        memcmp(h, "PackedImages01", 15) || fseek(f, 512, SEEK_SET) || fread(h, 1, 4, f) != 4)
        return 0;
    unsigned n = word(h);
    return n <= 65535 && n <= (bytes - 516) / 4 ? n : 0;
}

unsigned gallery_count(FILE *f) { return page_count(f, file_size(f)); }

static uint8_t *unpack(FILE *f, unsigned count, unsigned bytes, unsigned packed, bool cover)
{
    if (!count || !packed || packed > 131072 || bytes < 2 || bytes > 2 * count + 514)
        return NULL;
    uint8_t *input = malloc(packed), *raw = malloc(bytes), *rgb = NULL;
    if (!input || !raw || fread(input, 1, packed, f) != packed ||
        stbi_zlib_decode_buffer((char *)raw, bytes, (char *)input, packed) != (int)bytes)
        goto done;
    unsigned palette = half(raw);
    bool direct = cover || palette >= 32768;
    if (direct ? bytes != 2 * count : !palette || palette > 256 || bytes < 2 + 2 * palette + count)
        goto done;
    rgb = malloc(3 * count);
    if (!rgb)
        goto done;
    for (unsigned i = 0; i < count; i++) {
        unsigned index = direct ? i : raw[2 + 2 * palette + i];
        if (!direct && index >= palette) {
            free(rgb);
            rgb = NULL;
            break;
        }
        unsigned c = half(raw + 2 * index + (direct ? 0 : 2));
        for (unsigned j = 0; j < 3; j++)
            rgb[3 * i + j] = ((c >> (5 * j)) & 31) * 8;
    }
done:
    free(raw);
    free(input);
    return rgb;
}

static uint8_t *page_image(FILE *f, unsigned page, int *width, int *height, IpkBody **body,
                           bool browser)
{
    if (body)
        *body = NULL;
    long length = file_size(f);
    unsigned n = page_count(f, length);
    if (page >= n || length < 0 || fseek(f, 516 + 4 * page, SEEK_SET))
        return NULL;
    uint8_t h[20];
    if (fread(h, 1, 4, f) != 4)
        return NULL;
    unsigned at = word(h), limit = length;
    if (page + 1 < n) {
        if (fread(h, 1, 4, f) != 4 || word(h) > limit)
            return NULL;
        limit = word(h);
    }
    if (at < 516 + 4 * n || at > limit || limit - at < 4)
        return NULL;
    // EXT0 between the page index and first body stores a direct BGR555
    // cover. Corrupt or unsupported covers must not hide valid pages.
    unsigned index_end = 516 + 4 * n;
    if (browser && at - index_end >= 20 && !fseek(f, index_end, SEEK_SET) &&
        fread(h, 1, 20, f) == 20 && !memcmp(h, "EXT0", 4)) {
        unsigned w = word(h + 4), ht = word(h + 8), packed = word(h + 16);
        if (w && ht && w <= 256 && ht <= 256 && w * ht <= 49152 && packed <= at - index_end - 20) {
            uint8_t *cover = unpack(f, w * ht, word(h + 12), packed, true);
            if (cover) {
                *width = w;
                *height = ht;
                return cover;
            }
        }
    }
    if (fseek(f, at, SEEK_SET) || fread(h, 1, 4, f) != 4 || word(h) > limit - at - 4)
        return NULL;
    at += 4 + word(h);
    struct {
        unsigned offset, w, h, raw, size;
    } preview[4] = {0};
    // Earlier thumbnails are independently bounded. A damaged later header
    // invalidates the native body offset, but needn't hide a usable preview.
    bool complete = true;
    for (unsigned j = 0; j < 4; j++) {
        if (limit - at < 20) {
            complete = false;
            break;
        }
        if (fseek(f, at, SEEK_SET) || fread(h, 1, 20, f) != 20)
            return NULL;
        at += 20;
        unsigned bytes = word(h + 16);
        if (bytes > limit - at) {
            complete = false;
            break;
        }
        preview[j].offset = at;
        preview[j].w = word(h);
        preview[j].h = word(h + 4);
        preview[j].raw = word(h + 12);
        preview[j].size = bytes;
        at += bytes;
    }
    for (int k = 0; k < 4; k++) {
        int i = browser ? k : 3 - k;
        unsigned w = preview[i].w, hgt = preview[i].h;
        if (!w || !hgt || w > 256 || hgt > 256 || w * hgt > 49152 || !preview[i].size ||
            fseek(f, preview[i].offset, SEEK_SET))
            continue;
        uint8_t *pixels = unpack(f, w * hgt, preview[i].raw, preview[i].size, false);
        if (pixels) {
            if (body && complete)
                *body = ipk_open(f, at, limit);
            *width = w;
            *height = hgt;
            return pixels;
        }
    }
    // Avoid scanning/decompressing an entire picture on cursor idle.
    if (browser || !complete)
        return NULL;
    IpkBody *native = ipk_open(f, at, limit);
    uint8_t *fit = ipk_fit(native, width, height);
    if (body && fit)
        *body = native;
    else
        ipk_close(native);
    return fit;
}

uint8_t *gallery_open_page(FILE *f, unsigned page, int *width, int *height, IpkBody **body)
{
    return page_image(f, page, width, height, body, false);
}

// Bound the work per button press and keep the current page on a read error.
// This is only used for explicit opens and page turns, never idle previews.
uint8_t *gallery_find(FILE *f, unsigned count, unsigned *index, int step, int *width, int *height,
                      IpkBody **body)
{
    *body = NULL;
    if (step != 1 && step != -1)
        return NULL;
    unsigned candidate = *index;
    for (int attempt = 0; attempt < 4 && candidate < count; attempt++) {
        uint8_t *rgb = gallery_open_page(f, candidate, width, height, body);
        if (rgb) {
            *index = candidate;
            return rgb;
        }
        if (ferror(f) || (!candidate && step < 0))
            break;
        candidate += step;
    }
    return NULL;
}

uint8_t *gallery_page(FILE *f, unsigned page, int *width, int *height)
{
    return gallery_open_page(f, page, width, height, NULL);
}

uint8_t *gallery_cover(FILE *f, int *width, int *height)
{
    return page_image(f, 0, width, height, NULL, true);
}

// Bounded scanline path for uncompressed 24/32 bit bitmaps above the normal
// memory limit. Sample in physical file order, including bottom-up images.
uint8_t *bmp_preview(FILE *f, int *width, int *height)
{
    uint8_t h[54];
    long bytes = file_size(f);
    if (bytes < 54 || bytes > INT_MAX || fseek(f, 0, SEEK_SET) || fread(h, 1, 54, f) != 54 ||
        memcmp(h, "BM", 2) || word(h + 14) < 40 || half(h + 26) != 1 || word(h + 30) ||
        (half(h + 28) != 24 && half(h + 28) != 32))
        return NULL;
    unsigned x = word(h + 18), signed_y = word(h + 22), start = word(h + 10),
             step = half(h + 28) / 8;
    bool down = (signed_y >> 31) != 0;
    unsigned y = down ? 0u - signed_y : signed_y;
    if (!x || !y || x > 16384 || y > 16384 || start < 54 || start > bytes ||
        word(h + 14) > start - 14)
        return NULL;
    unsigned stride = (x * step + 3) & ~3u;
    if (y > (bytes - start) / stride)
        return NULL;
    unsigned d = (x > y ? x : y);
    if (d < 512)
        d = 512;
    unsigned w = (x * 512 + d - 1) / d, ht = (y * 512 + d - 1) / d;
    uint8_t *row = malloc(stride), *rgb = malloc(w * ht * 3);
    if (!row || !rgb)
        goto fail;
    for (unsigned j = 0; j < ht; j++) {
        if (fseek(f, start + (j * y / ht) * stride, SEEK_SET) || fread(row, 1, stride, f) != stride)
            goto fail;
        uint8_t *p = rgb + 3 * w * (down ? j : ht - 1 - j);
        for (unsigned i = 0; i < w; i++) {
            const uint8_t *q = row + step * (i * x / w);
            *p++ = q[2];
            *p++ = q[1];
            *p++ = q[0];
        }
    }
    free(row);
    *width = w;
    *height = ht;
    return rgb;
fail:
    free(row);
    free(rgb);
    return NULL;
}

bool gallery_movie(FILE *f, uint16_t *small)
{
    unsigned char header[36], tag[4];
    if (fread(header, 1, sizeof header, f) != sizeof header || memcmp(header, "DPG", 3) ||
        header[3] < '0' || header[3] > '4')
        return false;
    // DPG1 adds the pixel format. DPG2 and later also carry a GOP range.
    unsigned at = header[3] == '0' ? 36 : header[3] == '1' ? 40 : 48;
    if (word(header + 20) < at + 4 + 256 * 192 * 2 || fseek(f, at, SEEK_SET) ||
        fread(tag, 1, 4, f) != 4 || memcmp(tag, "THM0", 4))
        return false;
    uint16_t lines[4][256];
    for (int y = 0; y < 48; y++) {
        if (fread(lines, 1, sizeof lines, f) != sizeof lines)
            return false;
        for (int x = 0; x < 64; x++)
            small[64 * y + x] = 0x8000 | lines[2][4 * x + 2];
    }
    return true;
}
