#include "game_stream.h"
#include <string.h>
#include <stdlib.h>
#include "../stb/stb_image.h"
typedef uint8_t Byte;
static unsigned word(const Byte *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
}
static bool nsfe(const Byte *p, unsigned n)
{
    unsigned songs = 0;
    bool data = false;
    for (unsigned at = 4; n - at >= 8;) {
        unsigned len = word(p + at);
        const Byte *tag = p + at + 4;
        at += 8;
        if (len > n - at)
            return false;
        if (!memcmp(tag, "INFO", 4)) {
            if (songs || len < 8)
                return false;
            songs = len > 8 ? p[at + 8] : 1;
            if (!songs || (len > 9 && p[at + 9] >= songs))
                return false;
        } else if (!songs)
            return false;
        else if (!memcmp(tag, "DATA", 4)) {
            if (data || !len)
                return false;
            data = true;
        } else if (!memcmp(tag, "NEND", 4))
            return data && !len;
        else if (!memcmp(tag, "BANK", 4) && len > 8)
            return false;
        else if (!memcmp(tag, "time", 4) && (len % 4 || len > 1020))
            return false;
        else if (!memcmp(tag, "plst", 4)) {
            if (!len || len > 255)
                return false;
            for (unsigned i = 0; i < len; i++)
                if (p[at + i] >= songs)
                    return false;
        } else if (len > 65536)
            return false;
        at += len;
    }
    return false;
}
static bool gym(const Byte *p, unsigned n)
{
    if (n <= 428 || word(p + 424))
        return false;
    unsigned writes = 0;
    for (unsigned i = 428; i < n;) {
        unsigned op = p[i++];
        if (!op) {
            writes = 0;
            if (i == n)
                return true;
            continue;
        }
        unsigned size = op == 3 ? 1 : 2;
        if (op > 3 || size > n - i || ++writes > 1024)
            return false;
        i += size;
    }
    return false;
}
// GME 0.5.2 predates modern chip commands. Only admit audited byte lengths.
static bool vgm(const Byte *p, unsigned n)
{
    if (n <= 64 || word(p + 8) > 0x150 || word(p + 16) || p[42] > 16)
        return false;
    unsigned psg = word(p + 12), fm = word(p + 44);
    if ((psg && (psg < 1000000 || psg > 8000000)) || (fm && (fm < 3000000 || fm > 10000000)))
        return false;
    unsigned gd = word(p + 20), loop = word(p + 28), off = word(p + 52);
    if ((gd && gd > n - 32) || (loop && loop >= n - 28))
        return false;
    unsigned at = 64;
    if (word(p + 8) >= 0x150 && off) {
        if (off < 12 || off >= n - 52)
            return false;
        at = 52 + off;
    }
    bool inside = !loop, delay = false;
    unsigned burst = 0;
    while (at < n) {
        if (loop && at == 28 + loop) {
            inside = true;
            delay = false;
        }
        unsigned op = p[at++];
        if (op == 0x66)
            return inside && delay;
        if (op == 0x62 || op == 0x63 || (op >= 0x70 && op <= 0x7f)) {
            delay = true;
            burst = 0;
            continue;
        }
        unsigned extra = op == 0x50 || op == 0x4f ? 1 : 2;
        if (extra > n - at || ++burst > 4096)
            return false;
        if (op == 0x61) {
            if (p[at] || p[at + 1]) {
                delay = true;
                burst = 0;
            }
        } else if (op == 0x52 || op == 0x53) {
            if (!fm)
                return false;
        } else if (extra != 1)
            return false;
        at += extra;
    }
    return false;
}
static unsigned crc(const Byte *p, unsigned n)
{
    unsigned c = ~0u;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
    }
    return ~c;
}
bool game_stream(void **data, long *length, unsigned limit)
{
    if (*length < 4 || (unsigned long)*length > limit)
        return false;
    Byte *p = *data;
    unsigned n = *length;
    if (!memcmp(p, "NSFE", 4))
        return nsfe(p, n);
    if (!memcmp(p, "GYMX", 4))
        return gym(p, n);
    if (!memcmp(p, "Vgm ", 4))
        return vgm(p, n);
    if (memcmp(p, "\x1f\x8b", 2))
        return true;
    if (n <= 18 || p[2] != 8 || (p[3] & ~24))
        return false;
    unsigned at = 10, size = word(p + n - 4);
    if (size <= 64 || size > limit)
        return false;
    for (unsigned flag = 8; flag <= 16; flag *= 2)
        if (p[3] & flag) {
            while (at < n - 8 && p[at])
                at++;
            if (++at >= n - 8)
                return false;
        }
    Byte *q = malloc(size);
    if (!q)
        return false;
    if (stbi_zlib_decode_noheader_buffer((char *)q, size, (char *)p + at, n - 8 - at) !=
            (int)size ||
        crc(q, size) != word(p + n - 8) || memcmp(q, "Vgm ", 4) || !vgm(q, size)) {
        free(q);
        return false;
    }
    free(p);
    *data = q;
    *length = size;
    return true;
}
