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
                          long pos, bool v22)
{
    if (!n || prefix[0] > 3)
        return;
    unsigned p = v22 ? 3 : 1;
    if (!v22)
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
    if (size < 16 || fseek(f, 0, SEEK_SET) || fread(head, 1, 10, f) != 10 ||
        memcmp(head, "ID3", 3) || head[3] < 2 || head[3] > 4)
        return;
    bool v22 = head[3] == 2, sync = head[3] == 4;
    unsigned flags = head[5], left = number(head + 6, true);
    if ((flags & 128) || (v22 && flags) || left > size - 10 || left > 16 * 1024 * 1024)
        return;
    if (flags & 64) {
        if (left < 4 || fread(head, 1, 4, f) != 4)
            return;
        unsigned extra = number(head, sync);
        // v2.3 excludes the size word, v2.4 counts it.
        if (extra < 6 || extra > left - (sync ? 0 : 4))
            return;
        unsigned skip = sync ? extra - 4 : extra;
        if (fseek(f, skip, SEEK_CUR))
            return;
        left -= 4 + skip;
    }
    unsigned header = v22 ? 6 : 10;
    for (int i = 0; left >= header && i < 256; i++) {
        if (fread(head, 1, header, f) != header || head[0] == 0)
            return;
        left -= header;
        unsigned len =
            v22 ? ((unsigned)head[3] << 16 | head[4] << 8 | head[5]) : number(head + 4, sync);
        if (len > left || !len)
            return;
        bool art = read_cover && !(v22 ? memcmp(head, "PIC", 3) : memcmp(head, "APIC", 4));
        bool title = !(v22 ? memcmp(head, "TT2", 3) : memcmp(head, "TIT2", 4));
        bool artist = !(v22 ? memcmp(head, "TP1", 3) : memcmp(head, "TPE1", 4));
        bool album = !(v22 ? memcmp(head, "TAL", 3) : memcmp(head, "TALB", 4));
        bool genre = !(v22 ? memcmp(head, "TCO", 3) : memcmp(head, "TCON", 4));
        bool disc = !(v22 ? memcmp(head, "TPA", 3) : memcmp(head, "TPOS", 4));
        bool number = !(v22 ? memcmp(head, "TRK", 3) : memcmp(head, "TRCK", 4));
        bool group = !(v22 ? memcmp(head, "TP2", 3) : memcmp(head, "TPE2", 4));
        bool year =
            v22 ? !memcmp(head, "TYE", 3) : (!memcmp(head, "TDRC", 4) || !memcmp(head, "TYER", 4));
        if ((group || year || disc || number || art || title || artist || album || genre) &&
            (v22 || !head[9])) {
            unsigned char prefix[512];
            unsigned n = len > sizeof(prefix) ? sizeof(prefix) : len;
            long pos = ftell(f);
            if (pos < 0 || fread(prefix, 1, n, f) != n)
                return;
            if (art)
                picture_frame(info, prefix, n, len, pos, v22);
            else if (group)
                text_frame(info->album_artist, prefix, n);
            else if (year || disc || number) {
                char text[128] = {0};
                text_frame(text, prefix, n);
                unsigned value = tag_number((const unsigned char *)text, strlen(text));
                if (year)
                    info->year = value >= 1000 && value <= 9999 ? value : 0;
                else if (disc)
                    info->disc = value;
                else
                    info->number = value;
            } else
                text_frame(title    ? info->title
                           : artist ? info->artist
                           : album  ? info->album
                                    : info->genre,
                           prefix, n);
            if (fseek(f, pos + len, SEEK_SET))
                return;
        } else if (fseek(f, len, SEEK_CUR))
            return;
        left -= len;
    }
}

// Playlist tracks can live in another directory. Look next to the actual
// track without changing the working directory of the file browser.
bool art_path(const char *track, const char *leaf, char *out, size_t capacity)
{
    const char *slash = strrchr(track, '/');
    size_t prefix = slash ? (size_t)(slash + 1 - track) : 0;
    if (prefix >= capacity || strlen(leaf) >= capacity - prefix)
        return false;
    memcpy(out, track, prefix);
    strcpy(out + prefix, leaf);
    return true;
}

void album_label(const TrackInfo *t, char out[ALBUM_LABEL])
{
    const char *artist = *t->album_artist ? t->album_artist : t->artist;
    if (!*t->album) {
        *out = 0;
        return;
    }
    int n = snprintf(out, ALBUM_LABEL, "%s%s%s", t->album, *artist ? " / " : "", artist);
    if (t->year && n > 0 && n < ALBUM_LABEL)
        snprintf(out + n, ALBUM_LABEL - n, " (%u)", t->year);
}
