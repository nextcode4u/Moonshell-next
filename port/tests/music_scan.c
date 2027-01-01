#include "../source/music_scan.h"
#include "../source/music_search.h"
#include "../source/folder.h"
#include "../source/hidden.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static int open_count, seen;
static bool abort_scan, full, failed, deep;
typedef struct {
    int index;
    bool child;
} Dir;

void *folder_open_at(const char *path)
{
    if (!strcmp(path, "sd:/bad"))
        return NULL;
    Dir *d = calloc(1, sizeof(*d));
    assert(d);
    d->child = strlen(path) > 4;
    open_count++;
    return d;
}
void folder_close(void *d)
{
    open_count--;
    free(d);
}
int folder_next(void *dir, FileInfo *f)
{
    Dir *d = dir;
    int n = d->index++;
    if (deep) {
        *f = (FileInfo){.name = "dir", .folder = true};
        return 1;
    }
    if (d->child) {
        if (failed)
            return -1;
        *f = (FileInfo){.name = "01.wav", .bytes = 128};
        return !n;
    }
    if (n >= 6)
        return 0;
    const char *list[] = {"..", "Music", "Secret", "moonshell-next", "skip", "02.wav"};
    *f = (FileInfo){.name = list[n], .folder = n < 4, .hidden = n == 4, .bytes = 32};
    return 1;
}
static bool progress(unsigned value)
{
    (void)value;
    return !abort_scan;
}
static bool visit(const char *path, unsigned bytes)
{
    if (full)
        return false;
    if (!seen)
        assert(!strcmp(path, "sd:/Music/01.wav") && bytes == 128);
    else
        assert(!strcmp(path, "sd:/02.wav") && bytes == 32);
    seen++;
    return true;
}
int main(void)
{
    assert(music_matches("/Music/Album 02/Track.mp3", "  TRACK  album   "));
    assert(music_matches("/Music/日本語.wav", "日本 wav"));
    assert(!music_matches("Test.opus", "test mix"));
    assert(music_matches("Test.opus", ""));
    FILE *rules = tmpfile();
    assert(rules);
    fputs("/Secret\n", rules);
    rewind(rules);
    hidden_read(rules);
    fclose(rules);
    Preferences p = {0};
    assert(music_scan("sd:/", &p, progress, visit) == SCAN_OK && !open_count && seen == 2);
    assert(music_scan("sd:/bad", &p, progress, visit) == SCAN_FAILED && !open_count);
    abort_scan = true;
    assert(music_scan("sd:/", &p, progress, visit) == SCAN_CANCELLED && !open_count);
    abort_scan = false;
    full = true;
    assert(music_scan("sd:/", &p, progress, visit) == SCAN_LIMIT && !open_count);
    full = false;
    failed = true;
    assert(music_scan("sd:/", &p, progress, visit) == SCAN_FAILED && !open_count);
    failed = false;
    full = false;
    seen = 0;
    assert(music_begin("sd:/") == SCAN_BUSY);
    assert(music_step(&p, 2, visit) == SCAN_BUSY && !seen && open_count == 2);
    music_cancel();
    assert(!open_count);
    assert(music_begin("sd:/") == SCAN_BUSY);
    unsigned slices = 0;
    while (music_step(&p, 1, visit) == SCAN_BUSY)
        assert(++slices < 20);
    assert(slices >= 6 && seen == 2 && !open_count);
    deep = true;
    assert(music_scan("sd:/", &p, progress, visit) == SCAN_LIMIT && !open_count);
    hidden_read(NULL);
    puts("PASS recursive scan paths, filters, depth bounds, cancellation and cleanup");
}
