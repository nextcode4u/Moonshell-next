#include "edit_text.h"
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
