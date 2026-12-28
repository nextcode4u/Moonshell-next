#include "edit_text.h"
#include "reader.h"
static bool continuation(unsigned char c) { return (c & 192) == 128; }
int edit_next(const char *buf, int pos, int len)
{
    if (pos < len) {
        pos++;
        while (pos < len && continuation(buf[pos]))
            pos++;
    }
    return pos;
}
int edit_previous(const char *buf, int pos)
{
    if (pos) {
        pos--;
        while (pos && continuation(buf[pos]))
            pos--;
    }
    return pos;
}
// Normalize line endings without splitting UTF-8 sequences or accepting binary data.
int edit_normalize(char *buf, int bytes)
{
    int len = 0;
    for (int i = 0; i < bytes;) {
        unsigned char c = buf[i++];
        if (c == '\r') {
            if (i < bytes && buf[i] == '\n')
                i++;
            c = '\n';
        }
        if ((c < 32 && c != '\n' && c != '\t') || c == 127)
            return -1;
        buf[len++] = c;
        if (c < 128)
            continue;
        if (c < 194 || c > 244)
            return -1;
        int left = c < 224 ? 1 : c < 240 ? 2 : 3;
        if (bytes - i < left)
            return -1;
        unsigned char second = buf[i];
        if ((c == 224 && second < 160) || (c == 237 && second >= 160) ||
            (c == 240 && second < 144) || (c == 244 && second >= 144))
            return -1;
        while (left--) {
            if (!continuation(buf[i]))
                return -1;
            buf[len++] = buf[i++];
        }
    }
    return len;
}
int edit_line_start(const char *buf, int pos)
{
    while (pos > 0 && buf[pos - 1] != '\n')
        pos--;
    return pos;
}
static int line_end(const char *buf, int pos, int length)
{
    while (pos < length && buf[pos] != '\n')
        pos++;
    return pos;
}
int edit_move_line(const char *buf, int pos, int length, int step)
{
    int start = edit_line_start(buf, pos), col = 0;
    for (int i = start; i < pos; i = edit_next(buf, i, pos))
        col++;
    if (step < 0) {
        if (!start)
            return 0;
        start = edit_line_start(buf, start - 1);
    } else {
        start = line_end(buf, pos, length);
        if (start >= length)
            return length;
        start++;
    }
    int end = line_end(buf, start, length);
    while (col-- && start < end)
        start = edit_next(buf, start, end);
    return start;
}

static int emit_utf8(char *dst, int limit, int c)
{
    int n = c < 128 ? 1 : c < 2048 ? 2 : c < 65536 ? 3 : 4;
    if (n > limit)
        return -2;
    for (int i = n - 1; i > 0; i--) {
        dst[i] = 128 | (c & 63);
        c >>= 6;
    }
    dst[0] = c | (int[]){0, 0, 192, 224, 240}[n];
    return n;
}

// Only use the active reader map. Refuse unmapped bytes instead of saving a lossy copy.
int edit_legacy(FILE *f, char *dst, int limit)
{
    if (encoding < LATIN1 || encoding >= ENCODINGS)
        return -1;
    int used = 0, c;
    while ((c = read_codepoint(f, encoding)) != EOF) {
        if (c == 0xfffd)
            return -1;
        int n = emit_utf8(dst + used, limit - used, c);
        if (n < 0)
            return n;
        used += n;
    }
    return ferror(f) ? -1 : used;
}

// Read a BOM-marked UTF-16 document into the editor's existing UTF-8 buffer.
// The caller saves a separate UTF-8 copy. Never replace invalid code units.
static int unit16(FILE *f, bool be)
{
    int a = fgetc(f);
    if (a == EOF)
        return -1;
    int b = fgetc(f);
    if (b == EOF)
        return -2;
    return be ? a * 256 + b : b * 256 + a;
}

int edit_utf16(FILE *f, bool be, char *dst, int limit)
{
    int used = 0;
    for (;;) {
        int c = unit16(f, be);
        if (c == -1)
            return ferror(f) ? -1 : used;
        if (c < 0 || (c >= 0xdc00 && c <= 0xdfff))
            return -1;
        if (c >= 0xd800 && c <= 0xdbff) {
            int d = unit16(f, be);
            if (d < 0xdc00 || d > 0xdfff)
                return -1;
            c = 65536 + (c - 0xd800) * 1024 + (d - 0xdc00);
        }
        int n = emit_utf8(dst + used, limit - used, c);
        if (n < 0)
            return n;
        used += n;
    }
}
