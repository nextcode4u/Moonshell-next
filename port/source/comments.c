#include "media_info.h"
#include "aac.h"
// Native FLAC and the first two Ogg packets only. No decoder or playback state.
#include "art.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <strings.h>
typedef unsigned char Byte;
static unsigned le(const Byte *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
}
static unsigned be(const Byte *p)
{
    return p[3] | (p[2] << 8) | (p[1] << 16) | ((unsigned)p[0] << 24);
}
static Byte *picture(Byte *p, unsigned n, TrackInfo *t)
{
    if (n < 32)
        return NULL;
    unsigned at = 4;
    for (int i = 0; i < 2; i++) {
        if (n - at < 4)
            return NULL;
        unsigned len = be(p + at);
        at += 4;
        if (len > n - at)
            return NULL;
        at += len;
    }
    if (n - at < 20)
        return NULL;
    at += 16;
    unsigned len = be(p + at);
    at += 4;
    if (!len || len > n - at || len > 524288)
        return NULL;
    t->bytes = len;
    memmove(p, p + at, len);
    return p;
}
static unsigned unpack(Byte *p, unsigned n)
{
    unsigned v = 0, bits = 0, out = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned b = p[i];
        if (b == '=')
            break;
        if (b >= 'A' && b <= 'Z')
            b -= 'A';
        else if (b >= 'a' && b <= 'z')
            b = b - 'a' + 26;
        else if (b >= '0' && b <= '9')
            b = b - '0' + 52;
        else if (b == '+')
            b = 62;
        else if (b == '/')
            b = 63;
        else
            return 0;
        v = v * 64 + b;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            p[out++] = v >> bits;
        }
    }
    return out;
}
// Decode tag numbers once, outside the audio callback. Q10 unity is 1024.
static bool parse_gain(const Byte *p, unsigned n, double *value, bool db)
{
    if (!n || n >= 32 || memchr(p, 0, n))
        return false;
    char buf[32], *end;
    memcpy(buf, p, n);
    buf[n] = 0;
    double v = strtod(buf, &end);
    if (end == buf || !isfinite(v))
        return false;
    end += strspn(end, " \t");
    if (db && !strncasecmp(end, "db", 2))
        end += 2;
    if (end[strspn(end, " \t")])
        return false;
    if (db ? (v < -40 || v > 20) : (v <= 0 || v > 32))
        return false;
    *value = v;
    return true;
}
static unsigned gain_q10(double db, double peak)
{
    double scale = pow(10, db / 20);
    if (peak > 0 && scale * peak > 1)
        scale = 1 / peak;
    if (peak == 0 && scale > 1)
        scale = 1;
    return (unsigned)(scale * 1024);
}

static Byte *comments(Byte *p, unsigned n, TrackInfo *t, bool cover)
{
    if (n < 8 || le(p) > n - 8)
        return NULL;
    unsigned at = 4 + le(p), count = le(p + at), picture_at = 0, bytes = 0;
    at += 4;
    if (count > 4096)
        return NULL;
    const char *tags[] = {"TITLE=", "ARTIST=", "ALBUM=", "GENRE=", "ALBUMARTIST=", "ALBUM ARTIST="};
    char *fields[] = {t->title, t->artist, t->album, t->genre, t->album_artist, t->album_artist};
    const char *gain_tags[] = {"REPLAYGAIN_TRACK_GAIN=", "REPLAYGAIN_ALBUM_GAIN=",
                               "REPLAYGAIN_TRACK_PEAK=", "REPLAYGAIN_ALBUM_PEAK="};
    double values[4] = {0};
    bool present[4] = {0};
    while (count--) {
        if (n - at < 4)
            return NULL;
        unsigned len = le(p + at);
        at += 4;
        if (len > n - at)
            return NULL;
        for (unsigned j = 0; j < sizeof tags / sizeof tags[0]; j++) {
            unsigned k = strlen(tags[j]);
            if (len <= k || *fields[j] || strncasecmp((char *)p + at, tags[j], k))
                continue;
            unsigned m = len - k;
            if (m > 127) {
                m = 127;
                while (m && (p[at + k + m] & 192) == 128)
                    m--;
            }
            for (unsigned b = 0; b < m; b++)
                fields[j][b] = p[at + k + b] < 32 ? ' ' : p[at + k + b];
            fields[j][m] = 0;
        }
        for (unsigned j = 0; j < 4; j++) {
            unsigned k = strlen(gain_tags[j]);
            if (len > k && !strncasecmp((char *)p + at, gain_tags[j], k))
                present[j] = parse_gain(p + at + k, len - k, &values[j], j < 2);
        }
        if (len >= 9 && (!strncasecmp((char *)p + at, "DATE=", 5) ||
                         !strncasecmp((char *)p + at, "YEAR=", 5))) {
            unsigned value = tag_number(p + at + 5, 4);
            if (value >= 1000)
                t->year = value;
        }
        if (len > 12 && !strncasecmp((char *)p + at, "TRACKNUMBER=", 12))
            t->number = tag_number(p + at + 12, len - 12);
        if (len > 11 && !strncasecmp((char *)p + at, "DISCNUMBER=", 11))
            t->disc = tag_number(p + at + 11, len - 11);
        if (cover && len > 23 && !strncasecmp((char *)p + at, "METADATA_BLOCK_PICTURE=", 23)) {
            picture_at = at + 23;
            bytes = len - 23;
        }
        at += len;
    }
    for (unsigned j = 0; j < 2; j++)
        if (present[j])
            t->gain[j] = gain_q10(values[j], present[j + 2] ? values[j + 2] : 0);
    if (!bytes)
        return NULL;
    memmove(p, p + picture_at, bytes);
    return picture(p, unpack(p, bytes), t);
}
static Byte *ogg(FILE *f, TrackInfo *t, bool cover, unsigned cap)
{
    Byte head[27], lace[255], *p = NULL;
    unsigned used = 0, serial = 0, id = 0;
    bool opus = false;
    for (unsigned page = 0; page < 64; page++) {
        if (fread(head, 1, 27, f) != 27 || memcmp(head, "OggS", 4) || head[4] ||
            fread(lace, 1, head[26], f) != head[26])
            break;
        if (!page)
            serial = le(head + 14);
        if (le(head + 14) != serial)
            break;
        unsigned start = 0;
        for (unsigned i = 0; i < head[26];) {
            unsigned len = 0;
            do {
                len += lace[i++];
            } while (i < head[26] && lace[i - 1] == 255);
            if (len > cap - used)
                goto done;
            if (len) {
                Byte *q = realloc(p, used + len);
                if (!q)
                    goto done;
                p = q;
                if (fread(p + used, 1, len, f) != len)
                    goto done;
                used += len;
            }
            if (lace[i - 1] == 255)
                continue;
            if (!id++) {
                opus = used >= 8 && !memcmp(p, "OpusHead", 8);
                if (!opus && (used < 7 || memcmp(p, "\001vorbis", 7)))
                    goto done;
                used = 0;
                continue;
            }
            start = opus ? 8 : 7;
            if (used < start || memcmp(p, opus ? "OpusTags" : "\003vorbis", start))
                goto done;
            memmove(p, p + start, used - start);
            if (comments(p, used - start, t, cover))
                return p;
            goto done;
        }
    }
done:
    free(p);
    return NULL;
}
Byte *tags_read(const char *path, TrackInfo *t, bool cover)
{
    *t = (TrackInfo){0};
    const char *ext = strrchr(path, '.');
    if (!ext)
        return NULL;
#ifdef MOONSHELL_NEXT
    if (aac_file(ext)) {
        mp4_probe(path, NULL, t);
        return NULL;
    }
#endif
    bool mp3 = !strcasecmp(ext, ".mp3");
    if (!mp3 && strcasecmp(ext, ".flac") && strcasecmp(ext, ".ogg") && strcasecmp(ext, ".opus") &&
        strcasecmp(ext, ".oga"))
        return NULL;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    Byte h[4], *result = NULL;
    unsigned cap = cover ? 720896 : 65536;
    if (mp3)
        id3_scan(f, t, false);
    else if (fread(h, 1, 4, f) == 4) {
        if (!memcmp(h, "OggS", 4)) {
            rewind(f);
            result = ogg(f, t, cover, cap);
        } else if (!memcmp(h, "fLaC", 4)) {
            bool tags = false;
            for (int i = 0; i < 64 && fread(h, 1, 4, f) == 4; i++) {
                unsigned kind = h[0] & 127, len = be(h) & 0xffffff;
                if (len && len <= cap &&
                    ((kind == 4 && !tags) || (kind == 6 && cover && !result))) {
                    Byte *b = malloc(len);
                    if (!b)
                        break;
                    if (fread(b, 1, len, f) != len) {
                        free(b);
                        break;
                    }
                    if (kind == 6) {
                        result = picture(b, len, t);
                        if (!result)
                            free(b);
                    } else {
                        tags = true;
                        if (comments(b, len, t, cover && !result))
                            result = b;
                        else
                            free(b);
                    }
                } else if (fseek(f, len, SEEK_CUR))
                    break;
                if ((h[0] & 128) || (tags && (!cover || result)))
                    break;
            }
        }
    }
    fclose(f);
    return result;
}
