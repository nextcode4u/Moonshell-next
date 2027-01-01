#include "../source/bookmark.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    unsigned char mark[112] = {6, 0, 0, 0};
    memcpy(mark + 4, "MoonShell2 bookmark file.", 26);
    FILE *f = fopen("book.txt", "wb");
    assert(f);
    for (int i = 0; i < 100; i++)
        fputs("123456789\n", f);
    fclose(f);
    assert(reader_open("book.txt"));
    for (unsigned i = 0; i < 4; i++) {
        unsigned off = 100 + 200 * i;
        mark[48 + 16 * i] = off;
        mark[49 + 16 * i] = off >> 8;
        mark[60 + 16 * i] = off / 10;
    }
    f = fopen("book.bkm", "wb");
    assert(f && fwrite(mark, 1, 112, f) == 112);
    fclose(f);
    for (unsigned i = 0; i < 4; i++) {
        BookmarkPreview info;
        assert(bookmark_preview("book.txt", i, &info) && info.classic &&
               info.number == 11 + i * 20);
        assert(bookmark_fetch("book.txt", i, NULL) && pages[page] == 100 + 200 * i);
    }
    assert(bookmark_store("book.txt", 0));
    BookmarkPreview info;
    assert(bookmark_preview("book.txt", 0, &info) && !info.classic && info.offset == 700);
    unsigned char after[112];
    f = fopen("book.bkm", "rb");
    assert(f && fread(after, 1, 112, f) == 112 && !memcmp(mark, after, 112));
    fclose(f);
    mark[65] = 255;
    f = fopen("book.bkm", "wb");
    assert(f && fwrite(mark, 1, 112, f) == 112);
    fclose(f);
    assert(!bookmark_fetch("book.txt", 1, NULL) && pages[page] == 700);
    reader_close();
    puts("PASS read-only 2.10 bookmarks, four slots, precedence and bounds");
}
