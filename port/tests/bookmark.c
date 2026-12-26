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
    assert(reader_open(name));
    page = 1;
    pages[1] = 150;
    assert(bookmark_save(name));
    page = 0;
    assert(bookmark_load(name) && page == 1 && pages[1] == 150);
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
    puts("PASS manual bookmark roundtrip, bounds and changed document");
}
