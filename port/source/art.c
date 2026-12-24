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

// Accept a bounded, uncompressed ID3v2.3 or v2.4 APIC. Leave unsupported
// tags to the audio decoder so missing artwork never blocks playback.
bool id3_cover(FILE *f, long *start, unsigned *length)
{
    unsigned char head[10];
    if (fseek(f, 0, SEEK_END))
        return false;
    long size = ftell(f);
    if (size < 20 || fseek(f, 0, SEEK_SET) || fread(head, 1, 10, f) != 10 ||
        memcmp(head, "ID3", 3) || (head[3] != 3 && head[3] != 4) || head[5])
        return false;
    bool sync = head[3] == 4;
    unsigned left = number(head + 6, true);
    if (left > size - 10 || left > 16 * 1024 * 1024)
        return false;
    for (int i = 0; left >= 10 && i < 256; i++) {
        if (fread(head, 1, 10, f) != 10 || head[0] == 0)
            return false;
        left -= 10;
        unsigned len = number(head + 4, sync);
        if (len > left || !len)
            return false;
        if (!memcmp(head, "APIC", 4) && !head[9]) {
            unsigned char prefix[512];
            unsigned n = len > sizeof(prefix) ? sizeof(prefix) : len;
            long pos = ftell(f);
            if (pos < 0 || fread(prefix, 1, n, f) != n || prefix[0] > 3)
                return false;
            unsigned p = 1;
            while (p < n && prefix[p])
                p++;
            p += 2; // MIME terminator and picture type
            unsigned step = (prefix[0] == 1 || prefix[0] == 2) ? 2 : 1;
            while (p + step <= n && (prefix[p] || (step == 2 && prefix[p + 1])))
                p += step;
            p += step;
            if (p > n || p >= len || len - p > 512 * 1024)
                return false;
            *start = pos + p;
            *length = len - p;
            return true;
        }
        if (fseek(f, len, SEEK_CUR))
            return false;
        left -= len;
    }
    return false;
}
