#include "art.h"
#include <string.h>

static unsigned number(const unsigned char *p, bool sync)
{
    unsigned val = 0;
    for (int i = 0; i < 4; i++) {
        if (sync && (p[i] & 128))
            return ~0u;
        val = (val << (sync ? 7 : 8)) | p[i];
    }
    return val;
}

// Decode bounded text frames. Never pass tag control bytes to the console.
static void text_frame(char out[128], const unsigned char *buf, unsigned n)
{
    if (n < 2 || buf[0] > 3)
        return;
    unsigned mode = buf[0], pos = 1, count = 0;
    bool little = false;
    if (mode == 1) {
        if (n < 3 || !((buf[1] == 255 && buf[2] == 254) || (buf[1] == 254 && buf[2] == 255)))
            return;
        little = buf[1] == 255;
        pos = 3;
    }
    while (pos < n && count < 124) {
        unsigned ch = buf[pos++];
        if (mode == 1 || mode == 2) {
            if (pos == n)
                break;
            ch = little ? ch + buf[pos] * 256 : ch * 256 + buf[pos];
            pos++;
            if (ch >= 0xd800 && ch <= 0xdfff)
                ch = '?';
        }
        if (!ch)
            break;
        if (ch < 32 || ch == 127)
            ch = ' ';
        if (mode == 3 || ch < 128)
            out[count++] = ch;
        else {
            if (ch >= 2048) {
                out[count++] = 0xe0 | (ch >> 12);
                out[count++] = 0x80 | ((ch >> 6) & 63);
            } else
                out[count++] = 0xc0 | (ch >> 6);
            out[count++] = 0x80 | (ch & 63);
        }
    }
    out[count] = 0;
}

static void picture_frame(TrackInfo *info, const unsigned char *prefix, unsigned n, unsigned len,
                          long pos)
{
    if (!n || prefix[0] > 3)
        return;
    unsigned p = 1;
    while (p < n && prefix[p])
        p++;
    if (p + 2 >= n)
        return;
    unsigned type = prefix[p + 1];
    if (info->bytes && type != 3)
        return;
    p += 2;
    unsigned step = (prefix[0] == 1 || prefix[0] == 2) ? 2 : 1;
    while (p + step <= n && (prefix[p] || (step == 2 && prefix[p + 1])))
        p += step;
    p += step;
    if (p > n || p >= len || len - p > 512 * 1024)
        return;
    info->offset = pos + p;
    info->bytes = len - p;
}

void id3_scan(FILE *f, TrackInfo *info, bool read_cover)
{
    *info = (TrackInfo){0};
    unsigned char head[10];
    if (fseek(f, 0, SEEK_END))
        return;
    long size = ftell(f);
    if (size < 20 || fseek(f, 0, SEEK_SET) || fread(head, 1, 10, f) != 10 ||
        memcmp(head, "ID3", 3) || (head[3] != 3 && head[3] != 4) || head[5])
        return;
    bool sync = head[3] == 4;
    unsigned left = number(head + 6, true);
    if (left > size - 10 || left > 16 * 1024 * 1024)
        return;
    for (int i = 0; left >= 10 && i < 256; i++) {
        if (fread(head, 1, 10, f) != 10 || head[0] == 0)
            return;
        left -= 10;
        unsigned len = number(head + 4, sync);
        if (len > left || !len)
            return;
        bool art = read_cover && !memcmp(head, "APIC", 4);
        bool title = !memcmp(head, "TIT2", 4);
        bool artist = !memcmp(head, "TPE1", 4);
        if ((art || title || artist) && !head[9]) {
            unsigned char prefix[512];
            unsigned n = len > sizeof(prefix) ? sizeof(prefix) : len;
            long pos = ftell(f);
            if (pos < 0 || fread(prefix, 1, n, f) != n)
                return;
            if (art)
                picture_frame(info, prefix, n, len, pos);
            else
                text_frame(title ? info->title : info->artist, prefix, n);
            if (fseek(f, pos + len, SEEK_SET))
                return;
        } else if (fseek(f, len, SEEK_CUR))
            return;
        left -= len;
    }
}
