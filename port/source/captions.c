#include "captions.h"
#include "launch.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { MAX_LINES = 1024, MAX_BYTES = 65535, OFFSET_LIMIT = 60000 };
typedef struct {
    unsigned ms;
    unsigned text;
} Cue;

static char *data;
static Cue *cues;
static int count, offset;

static int compare(const void *a, const void *b)
{
    const Cue *x = a, *y = b;
    if (x->ms != y->ms)
        return x->ms < y->ms ? -1 : 1;
    return (int)x->text - (int)y->text;
}

void captions_close(void)
{
    free(data);
    free(cues);
    data = NULL;
    cues = NULL;
    count = offset = 0;
}

static bool number(const char **s, unsigned length, unsigned *value)
{
    *value = 0;
    const char *start = *s;
    while (**s >= '0' && **s <= '9' && length--) {
        *value = *value * 10 + (**s - '0');
        ++*s;
    }
    return start != *s;
}

static const char *timestamp(const char *s, unsigned *ms)
{
    unsigned m, sec, frac = 0;
    if (*s++ != '[' || !number(&s, 4, &m) || *s++ != ':' || !number(&s, 2, &sec) || sec >= 60)
        return NULL;
    if (*s == '.' || *s == ':') {
        const char *start = ++s;
        if (!number(&s, 3, &frac))
            return NULL;
        if (s - start == 1)
            frac *= 100;
        else if (s - start == 2)
            frac *= 10;
    }
    if (*s != ']')
        return NULL;
    *ms = (m * 60 + sec) * 1000 + frac;
    return s + 1;
}

static void parse_line(const char *s)
{
    if (!strncasecmp(s, "[offset:", 8)) {
        s += 8;
        int sign = *s == '-' ? -1 : 1;
        if (*s == '-' || *s == '+')
            ++s;
        unsigned v;
        if (number(&s, 5, &v) && v <= OFFSET_LIMIT && *s == ']' && !s[1])
            offset = sign * (int)v;
        return;
    }
    int start = count;
    const char *next;
    unsigned ms;
    while (count < MAX_LINES && (next = timestamp(s, &ms))) {
        cues[count++].ms = ms;
        s = next;
    }
    while (*s == ' ' || *s == '\t')
        ++s;
    for (int i = start; i < count; i++)
        cues[i].text = s - data;
}

bool captions_open(const char *song)
{
    captions_close();
    const char *ext = strrchr(song, '.');
    if (!ext || strchr(ext, '/') || ext - song > MEDIA_PATH - 5)
        return false;
    char path[MEDIA_PATH];
    memcpy(path, song, ext - song);
    memcpy(path + (ext - song), ".lrc", 5);
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    long n = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    if (n > 0 && n <= MAX_BYTES && !fseek(f, 0, SEEK_SET)) {
        data = malloc(n + 1);
        if (data && fread(data, 1, n, f) == (size_t)n && !memchr(data, 0, n)) {
            data[n] = 0;
            // Each cue consumes at least five bytes, including its brackets.
            unsigned capacity = n / 5;
            if (capacity)
                cues = malloc(sizeof *cues * (capacity < MAX_LINES ? capacity : MAX_LINES));
        }
    }
    fclose(f);
    if (cues) {
        char *s = data;
        if (n >= 3 && !memcmp(s, "\xef\xbb\xbf", 3))
            s += 3;
        while (*s && count < MAX_LINES) {
            char *end = s + strcspn(s, "\r\n");
            if (*end)
                *end++ = 0;
            parse_line(s);
            s = end;
        }
    }
    if (!count) {
        captions_close();
        return false;
    }
    qsort(cues, count, sizeof *cues, compare);
    return true;
}

int captions_at(unsigned ms)
{
    int lo = 0, hi = count;
    int64_t position = (int64_t)ms + offset;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (cues[mid].ms <= position)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo - 1;
}

const char *caption_line(int index)
{
    return index >= 0 && index < count ? data + cues[index].text : NULL;
}

int captions_adjust(int delta)
{
    int64_t v = (int64_t)offset + delta;
    offset = v < -OFFSET_LIMIT ? -OFFSET_LIMIT : v > OFFSET_LIMIT ? OFFSET_LIMIT : (int)v;
    return offset;
}
