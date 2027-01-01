#include "chapters.h"
#include <string.h>
static bool parse(char *text, unsigned *second, char **title)
{
    char *t = text;
    unsigned stamp = 0;
    for (int i = 0; i < 3; i++) {
        size_t n = strspn(t, "0123456789");
        if (n < 1 || n > (i ? 2 : 3))
            return false;
        unsigned v = 0;
        while (n--)
            v = v * 10 + *t++ - '0';
        if ((i && v >= 60) || (!i && v >= 168))
            return false;
        stamp = stamp * 60 + v;
        if (i != 2 && *t++ != ':')
            return false;
    }
    if (*t != ' ' && *t != '\t')
        return false;
    t += strspn(t, " \t");
    t[strcspn(t, "\r\n")] = 0;
    if (!*t)
        return false;
    *second = stamp;
    *title = t;
    return true;
}
bool chapters_load(Chapters *c, const char *path, unsigned duration)
{
    c->count = 0;
    char name[MEDIA_PATH];
    const char *dot = strrchr(path, '.'), *slash = strrchr(path, '/');
    if (!dot || (slash && dot < slash) || (dot - path) + sizeof ".chapters.txt" > sizeof name)
        return false;
    memcpy(name, path, dot - path);
    strcpy(name + (dot - path), ".chapters.txt");
    FILE *f = fopen(name, "rb");
    if (!f)
        return false;
    if (fseek(f, 0, SEEK_END) || ftell(f) > 65536 || fseek(f, 0, SEEK_SET)) {
        fclose(f);
        return false;
    }
    char line[256];
    while (c->count < MAX_CHAPTERS && fgets(line, sizeof line, f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int v;
            while ((v = fgetc(f)) != EOF && v != '\n') {
            }
            continue;
        }
        char *s = line;
        if (!strncmp(s, "\xef\xbb\xbf", 3))
            s += 3;
        unsigned sec;
        char *title;
        if (!parse(s, &sec, &title) || sec >= duration ||
            (c->count && c->list[c->count - 1].second >= sec))
            continue;
        if (!c->count && sec)
            c->list[c->count++] = (Chapter){0, "Beginning"};
        Chapter *item = c->list + c->count++;
        item->second = sec;
        unsigned n = strlen(title);
        if (n > 63) {
            n = 63;
            while (n && ((unsigned char)title[n] & 192) == 128)
                n--;
        }
        for (unsigned j = 0; j < n; j++)
            item->title[j] = (unsigned char)title[j] < 32 ? ' ' : title[j];
        item->title[n] = 0;
    }
    if (ferror(f))
        c->count = 0;
    fclose(f);
    return c->count != 0;
}
unsigned chapter_at(const Chapters *c, unsigned second)
{
    unsigned i = 0;
    while (i + 1 < c->count && c->list[i + 1].second <= second)
        i++;
    return i;
}
