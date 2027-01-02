#include "../source/catalog.h"
#include <assert.h>
#include <string.h>
static void file(const char *path)
{
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("sample", f);
    fclose(f);
}
int main(void)
{
    Catalog c = {0};
    file("a.wav");
    file("b.wav");
    assert(catalog_begin(&c, 8));
    assert(catalog_visit(&c, "a.wav", 6) && catalog_visit(&c, "b.wav", 6) && c.parsed == 2 &&
           catalog_finish(&c, true));
    assert(catalog_begin(&c, 8) && catalog_visit(&c, "a.wav", 6) && catalog_visit(&c, "b.wav", 6));
    assert(c.matched == 2 && !c.dirty && catalog_finish(&c, true));
    assert(catalog_begin(&c, 8) && catalog_visit(&c, "a.wav", 7) && c.parsed == 1 &&
           catalog_finish(&c, true));
    assert(catalog_begin(&c, 8) && c.count == 1 && c.song[0].added == 1);
    // The previous album cache has the same row layout. Keep discovery order
    // but refresh labels even when file metadata hasn't changed.
    FILE *old = fopen("albums.idx", "r+b");
    assert(old && fseek(old, 3, SEEK_SET) == 0 && fputc('1', old) != EOF && !fclose(old));
    assert(catalog_begin(&c, 8) && c.dirty && catalog_visit(&c, "a.wav", 7));
    assert(c.parsed == 1 && c.song[0].added == 1 && catalog_finish(&c, true));
    assert(catalog_begin(&c, 8) && catalog_visit(&c, "a.wav", 7) && c.matched == 1);
    // The previous generation filled the cap. Replace all of it before
    // rescanning, then ensure a partial refresh cannot discard the index.
    assert(catalog_finish(&c, true));
    assert(catalog_begin(&c, 1) && catalog_visit(&c, "b.wav", 6));
    assert(!catalog_visit(&c, "a.wav", 7) && catalog_finish(&c, false));
    assert(c.count == 1 && !strcmp(c.song[0].path, "b.wav"));
    assert(catalog_begin(&c, 1) && !strcmp(c.song[0].path, "a.wav"));
    assert(catalog_visit(&c, "b.wav", 6) && catalog_finish(&c, true));
    assert(catalog_begin(&c, 1) && catalog_visit(&c, "b.wav", 6) && c.matched == 1);
    file("albums.idx");
    assert(catalog_begin(&c, 8) && !c.count && catalog_visit(&c, "a.wav", 7) &&
           !catalog_finish(&c, true));
    catalog_free(&c);
    puts("PASS incremental library refresh, deleted tracks and unrelated cache preservation");
}
