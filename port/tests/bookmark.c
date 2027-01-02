#include "../source/bookmark.h"
#include "../source/reader.h"
#include <assert.h>
int main(void)
{
    const char *name = "sample.txt";
    FILE *f = fopen(name, "wb");
    assert(f);
    for (int i = 0; i < 100; i++)
        fprintf(f, "line %d\n", i);
    fclose(f);
    assert(!reader_open("missing-file.txt") && reader_issue == ISSUE_TEXT);
    assert(reader_open(name) && reader_issue == ISSUE_NONE);
    page = 1;
    pages[1] = 150;
    assert(bookmark_save(name));
    page = 0;
    assert(bookmark_load(name) && page == 1 && pages[1] == 150);
    BookmarkPreview info;
    assert(bookmark_preview(name, 0, &info) && info.number == 2 && info.offset == 150 &&
           info.enc == UTF8);
    assert(!bookmark_preview(name, 0, NULL));
    unsigned preview = 0;
    for (unsigned i = 1; i < 4; i++) {
        assert(!bookmark_fetch(name, i, NULL));
        page = 0;
        assert(bookmark_store(name, i));
        assert(bookmark_load(name) && page == 1);
        assert(bookmark_fetch(name, i, &preview) && preview == 1 && page == 1);
        assert(bookmark_fetch(name, i, NULL) && page == 0);
    }
    assert(!bookmark_store(name, 4) && !bookmark_fetch(name, 4, NULL));
    page = 512;
    assert(!bookmark_save(name));
    f = fopen(name, "wb");
    assert(f);
    fputs("changed", f);
    fclose(f);
    page = 0;
    assert(!bookmark_load(name) && !page);
    reader_close();
    assert(!pages && !page_capacity && !reader_reserve(READER_MAX_PAGES + 1));
    f = fopen(name, "wb");
    assert(f);
    for (unsigned i = 0; i < 18000; i++)
        fputc('x', f);
    fclose(f);
    assert(reader_open(name));
    assert(reader_reserve(READER_MAX_PAGES));
    for (unsigned i = 0; i < READER_MAX_PAGES; i++)
        pages[i] = i;
    page = READER_MAX_PAGES - 1;
    assert(bookmark_store(name, 2));
    reader_close();
    assert(reader_open(name) && page_capacity == 64);
    assert(bookmark_fetch(name, 2, &preview) && preview == READER_MAX_PAGES);
    assert(page_capacity == 64 && bookmark_fetch(name, 2, NULL));
    assert(page == READER_MAX_PAGES - 1 && pages[page] == page);
    reader_close();
    puts("PASS manual bookmark roundtrip, bounds and changed document");
}
