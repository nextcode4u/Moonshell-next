#include "photo.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static unsigned half(const uint8_t *p, bool be)
{
    return be ? p[0] * 256 + p[1] : p[1] * 256 + p[0];
}
static uint32_t word(const uint8_t *p, bool be)
{
    return ((uint32_t)half(p + (be ? 0 : 2), be) << 16) | half(p + (be ? 2 : 0), be);
}

// Only follow IFD0 and its single thumbnail directory. Never chase arbitrary tags.
static Photo parse(const uint8_t *p, unsigned size, unsigned base)
{
    Photo result = {.orientation = 1};
    if (size < 8 || (memcmp(p, "II", 2) && memcmp(p, "MM", 2)))
        return result;
    bool be = *p == 'M';
    if (half(p + 2, be) != 42)
        return result;
    unsigned at = word(p + 4, be), start = 0, len = 0;
    for (int dir = 0; dir < 2; dir++) {
        if (at < 8 || at > size - 6)
            break;
        unsigned n = half(p + at, be);
        if (n > (size - at - 6) / 12)
            break;
        at += 2;
        for (unsigned i = 0; i < n; i++, at += 12) {
            const uint8_t *q = p + at;
            if (word(q + 4, be) != 1)
                continue;
            unsigned tag = half(q, be), type = half(q + 2, be);
            if (!dir && tag == 0x112 && type == 3) {
                unsigned v = half(q + 8, be);
                if (v >= 1 && v <= 8)
                    result.orientation = v;
            }
            if (dir && type == 4) {
                if (tag == 0x201)
                    start = word(q + 8, be);
                if (tag == 0x202)
                    len = word(q + 8, be);
            }
        }
        at = word(p + at, be);
    }
    if (start >= 8 && start < size && len >= 4 && len <= size - start && p[start] == 255 &&
        p[start + 1] == 216) {
        result.offset = base + start;
        result.bytes = len;
    }
    return result;
}
Photo photo_info(FILE *f)
{
    Photo none = {.orientation = 1};
    if (!f || fgetc(f) != 255 || fgetc(f) != 216)
        return none;
    unsigned offset = 2;
    for (unsigned i = 0; i < 64 && offset < 262144; i++) {
        uint8_t marker[4], id[6];
        if (fread(marker, 1, 4, f) != 4 || marker[0] != 255 || marker[1] == 218 || marker[1] == 217)
            break;
        unsigned size = half(marker + 2, true);
        if (size < 2)
            break;
        offset += size + 2;
        if (marker[1] == 225 && size >= 16 && fread(id, 1, 6, f) == 6 &&
            !memcmp(id, "Exif\0\0", 6)) {
            size -= 8;
            uint8_t *data = malloc(size);
            if (!data)
                return none;
            if (fread(data, 1, size, f) == size)
                none = parse(data, size, offset - size);
            free(data);
            return none;
        }
        if (fseek(f, offset, SEEK_SET))
            break;
    }
    return none;
}
unsigned photo_index(unsigned o, unsigned w, unsigned h, unsigned x, unsigned y)
{
    if (o >= 5) {
        unsigned t = x;
        x = y;
        y = t;
    }
    if (o == 2 || o == 3 || o == 7 || o == 8)
        x = w - 1 - x;
    if (o == 3 || o == 4 || o == 6 || o == 7)
        y = h - 1 - y;
    return y * w + x;
}

PhotoRect photo_map(int w, int h)
{
    if (w <= 256 && h <= 192)
        return (PhotoRect){0};
    int mw = 160, mh = 56;
    if (w * mh > h * mw)
        mh = h * mw / w;
    else
        mw = w * mh / h;
    if (mw < 2)
        mw = 2;
    if (mh < 2)
        mh = 2;
    return (PhotoRect){128 - mw / 2, 160 - mh / 2, mw, mh};
}

PhotoRect photo_window(PhotoRect map, int w, int h, int left, int top)
{
    int x = left * map.w / w, y = top * map.h / h;
    int right = w <= 256 ? map.w : ((left + 256) * map.w + w - 1) / w;
    int bottom = h <= 192 ? map.h : ((top + 192) * map.h + h - 1) / h;
    return (PhotoRect){map.x + x, map.y + y, right - x, bottom - y};
}

// Center the view on a tap. A drag beyond either edge reaches the last pixel.
int photo_offset(int point, int span, int size, int visible)
{
    if (size <= visible || point <= 0 || span < 2)
        return 0;
    if (point >= span - 1)
        return size - visible;
    int offset = point * size / (span - 1) - visible / 2;
    if (offset < 0)
        return 0;
    return offset > size - visible ? size - visible : offset;
}

// Inside the frame, keep the grabbed point under the pen. Outside it,
// center the view on the pen for the whole gesture.
void photo_grab(PhotoGrip *grip, PhotoRect window, int x, int y, int left, int top)
{
    int dx = x - window.x, dy = y - window.y;
    bool inside = dx >= 0 && dy >= 0 && dx < window.w && dy < window.h;
    *grip = (PhotoGrip){x, y, inside ? left : -1, inside ? top : -1};
}

int photo_drag_offset(int point, int origin, int initial, int span, int size, int visible)
{
    if (initial < 0)
        return photo_offset(point, span, size, visible);
    if (size <= visible || !span)
        return 0;
    // Measure from pen-down so rounding doesn't accumulate over small moves.
    int offset = initial + (point - origin) * size / span;
    if (offset < 0)
        return 0;
    return offset > size - visible ? size - visible : offset;
}

enum PhotoAction photo_corner(int x, int y)
{
    if ((unsigned)x >= 256 || (unsigned)y >= 192 || (x >= 32 && x < 224) ||
        (y >= 32 && y < 160))
        return PHOTO_NONE;
    if (y < 32)
        return x < 32 ? PHOTO_PREV : PHOTO_NEXT;
    return x < 32 ? PHOTO_ZOOM : PHOTO_SETTINGS;
}

unsigned photo_next_zoom(unsigned zoom)
{
    return zoom == 100 ? 200 : zoom == 200 ? 50 : 100;
}

PhotoRect photo_fit(int w, int h)
{
    if (w <= 0 || h <= 0)
        return (PhotoRect){0};
    if (w > 256 || h > 192) {
        if (w * 192 > h * 256) {
            h = h * 256 / w;
            w = 256;
        } else {
            w = w * 192 / h;
            h = 192;
        }
    }
    if (!w) w = 1;
    if (!h) h = 1;
    return (PhotoRect){(256-w)/2, (192-h)/2, w, h};
}

// Zero preserves the centered default. The four other values are in reading order.
int photo_start(unsigned corner, int horizontal, int size, int visible)
{
    if (size <= visible)
        return 0;
    if (corner < 1 || corner > 4)
        return (size - visible) / 2;
    return ((corner-1) & (horizontal ? 1 : 2)) ? size - visible : 0;
}
