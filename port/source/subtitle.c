#include "subtitle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "launch.h"

enum { MAX_TEXT = 192 * 1024, MAX_CUES = 2048 };
typedef struct {
    unsigned start, end, offset;
} Cue;
static char *text;
static Cue *list;
static unsigned count;
static int current = -1;
static char *line(char **cursor)
{
    char *s = *cursor;
    if (!*s)
        return NULL;
    char *end = s + strcspn(s, "\r\n");
    if (*end) {
        char ch = *end;
        *end++ = 0;
        if (ch == '\r' && *end == '\n')
            end++;
    }
    *cursor = end;
    return s + strspn(s, " \t");
}
static bool stamp(const char *s, unsigned *out)
{
    if (strlen(s) < 12 || s[2] != ':' || s[5] != ':' || (s[8] != ',' && s[8] != '.'))
        return false;
    unsigned digits = 0;
    for (int i = 0; i < 12; i++) {
        if (i == 2 || i == 5 || i == 8)
            continue;
        if (s[i] < '0' || s[i] > '9')
            return false;
        digits = digits * 10 + s[i] - '0';
    }
    unsigned m = digits / 100000 % 100, sec = digits / 1000 % 100;
    if (m >= 60 || sec >= 60)
        return false;
    *out = ((digits / 10000000 * 60 + m) * 60 + sec) * 1000 + digits % 1000;
    return true;
}
void subtitle_close(void)
{
    free(list);
    free(text);
    text = NULL;
    list = NULL;
    count = 0;
    current = -1;
}
bool subtitle_open(const char *name)
{
    subtitle_close();
    const char *ext = strrchr(name, '.');
    if (!ext || ext - name > MEDIA_PATH - 5)
        return false;
    char path[MEDIA_PATH];
    memcpy(path, name, ext - name);
    strcpy(path + (ext - name), ".srt");
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    if (size < 27 || size > MAX_TEXT || fseek(f, 0, SEEK_SET)) {
        fclose(f);
        return false;
    }
    text = malloc(size + 1);
    bool valid = text && fread(text, 1, size, f) == (size_t)size && !memchr(text, 0, size);
    fclose(f);
    if (!valid)
        goto fail;
    text[size] = 0;
    unsigned capacity = 16;
    list = malloc(sizeof(Cue) * capacity);
    if (!list)
        goto fail;
    char *p = text + (!memcmp(text, "\xef\xbb\xbf", 3) ? 3 : 0), *s;
    while ((s = line(&p))) {
        if (!*s)
            continue;
        if (!strstr(s, "-->") && !s[strspn(s, "0123456789 \t")])
            s = line(&p);
        if (!s)
            break;
        char *arrow = strstr(s, "-->");
        unsigned a, b;
        if (!arrow || !stamp(s, &a) || !stamp(arrow + 3 + strspn(arrow + 3, " \t"), &b) || b <= a ||
            (count && a < list[count - 1].start)) {
            while ((s = line(&p)) && *s) {
            }
            continue;
        }
        char *start = p, *dest = start;
        while ((s = line(&p)) && *s) {
            if (dest > start)
                *dest++ = '\n';
            bool tag = false;
            for (; *s; s++) {
                if (*s == '<')
                    tag = true;
                if (!tag)
                    *dest++ = *s;
                if (*s == '>')
                    tag = false;
            }
        }
        if (dest == start)
            continue;
        *dest = 0;
        if (count == MAX_CUES)
            goto fail;
        if (count == capacity) {
            capacity *= 2;
            Cue *more = realloc(list, capacity * sizeof(Cue));
            if (!more)
                goto fail;
            list = more;
        }
        list[count++] = (Cue){a, b, start - text};
    }
    if (count)
        return true;
fail:
    subtitle_close();
    return false;
}
bool subtitle_update(int64_t ms)
{
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (list[mid].start <= ms)
            lo = mid + 1;
        else
            hi = mid;
    }
    int next = (int)lo - 1;
    // Newer lines take priority during overlaps. An older cue may still
    // have time remaining after a short overlapping line ends.
    while (next >= 0 && list[next].end <= ms)
        next--;
    bool changed = current != next;
    current = next;
    return changed;
}
const char *subtitle_text(void) { return current < 0 ? NULL : text + list[current].offset; }
