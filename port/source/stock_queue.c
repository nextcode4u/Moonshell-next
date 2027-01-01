#include "stock_queue.h"
#include <string.h>

static uint32_t word(const unsigned char *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool local(const char *s)
{
    if (*s != '/' || strstr(s, "//") || strchr(s, ':') || strchr(s, '\\'))
        return false;
    for (const char *p = s; *p; p++) {
        if ((unsigned char)*p < 32)
            return false;
        if (*p == '/' && p[1] == '.' &&
            (!p[2] || p[2] == '/' || (p[2] == '.' && (!p[3] || p[3] == '/'))))
            return false;
    }
    return true;
}

static bool decode(const unsigned char *src, unsigned count, bool exact, char *out)
{
    uint16_t units[256];
    for (unsigned i = 0; i < count; i++) {
        units[i] = src[2 * i] | src[2 * i + 1] << 8;
        if (!units[i])
            return (!exact || i + 1 == count) && path_from_utf16(units, out);
    }
    return false;
}

bool stock_begin(StockQueue *q, FILE *f)
{
    unsigned char header[512], tail[4];
    *q = (StockQueue){0};
    if (!f || fseek(f, 0, SEEK_END))
        return false;
    long size = ftell(f);
    if (size < 532 || size % 4 || size > 34 * 1024 * 1024 || fseek(f, -4, SEEK_END) ||
        fread(tail, 1, 4, f) != 4 || fseek(f, 0, SEEK_SET) || fread(header, 1, 512, f) != 512 ||
        memcmp(header, "PLS2", 4) || header[9] || !decode(header + 10, 251, false, q->current) ||
        (*q->current && !local(q->current)))
        return false;
    unsigned count = word(tail);
    if (!count || count > 32768 || count > (unsigned)(size - 516) / 12)
        return false;
    q->stream = f;
    q->remaining = count;
    q->position = word(header + 4);
    return true;
}

int stock_next(StockQueue *q, char path[MEDIA_PATH])
{
    FILE *f = q->stream;
    if (!f)
        return -1;
    if (!q->remaining) {
        // Final empty record, word alignment and the four-byte count.
        long pos = ftell(f);
        if (pos < 0 || pos % 2)
            return -1;
        int padding = (pos % 4) ? 2 : 4;
        for (int i = 0; i < padding; i++)
            if (fgetc(f) != 0)
                return -1;
        unsigned char tail[4];
        q->stream = NULL;
        return fread(tail, 1, 4, f) == 4 && fgetc(f) == EOF && !ferror(f) ? 0 : -1;
    }
    int folder = fgetc(f), name = fgetc(f);
    unsigned char raw[510];
    char leaf[MEDIA_PATH];
    if (folder < 2 || name < 2 || fread(raw, 2, folder, f) != (unsigned)folder ||
        !decode(raw, folder, true, path) || !local(path) ||
        fread(raw, 2, name, f) != (unsigned)name || !decode(raw, name, true, leaf) ||
        strchr(leaf, '/') || fgetc(f) != 0 || fgetc(f) != 0)
        return -1;
    size_t n = strlen(path);
    if (path[n - 1] != '/')
        path[n++] = '/';
    if (n + strlen(leaf) >= MEDIA_PATH)
        return -1;
    strcpy(path + n, leaf);
    if (!local(path))
        return -1;
    q->remaining--;
    return 1;
}
