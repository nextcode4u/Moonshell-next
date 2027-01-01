#include "../source/reader.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static void pagination(uint16_t *screen)
{
    reader_language(10);
    for (int fmt = 0; fmt < 3; fmt++) {
        const char *newline[] = {"\n", "\r", "\r\n"};
        FILE *f = fopen("long.txt", "wb");
        assert(f);
        for (int i = 0; i < 13 * 256; i++) {
            for (int j = 0; j < 29; j++)
                fputs("星", f);
            fputs(newline[fmt], f);
        }
        assert(!fclose(f) && reader_open("long.txt"));
        for (page = 0; page < 256; page++) {
            assert(pages[page] == (long)(page * 13 * (87 + strlen(newline[fmt]))));
            assert(reader_render(screen, 65535) == READER_OK && more == (page < 255));
            assert(reader_percent() == (page + 1) * 100 / 256);
        }
        reader_close();
        assert(!reader_percent());
    }
    FILE *f = fopen("long.txt", "wb");
    assert(f);
    for (int i = 0; i < 13 * 29 + 1; i++)
        fputs("星", f);
    assert(!fclose(f) && reader_open("long.txt"));
    assert(reader_render(screen, 65535) == READER_OK && more && pages[1] == 13 * 29 * 3);
    long next = pages[1];
    assert(reader_preview(screen, 65535, next, LATIN1));
    assert(!reader_preview(screen, 65535, -1, UTF8));
    assert(!reader_preview(screen, 65535, next, ENCODINGS));
    assert(!page && more && pages[1] == next && encoding == UTF8);
    page++;
    assert(reader_render(screen, 65535) == READER_OK && !more);
    reader_close();
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    static uint16_t screen[192 * 256];
    unsigned char widths[65536];
    FILE *f = fopen("font12.glw", "rb");
    assert(f && fread(widths, 1, sizeof widths, f) == sizeof widths);
    fclose(f);
    for (unsigned profile = 10; profile <= 11; profile++) {
        reader_language(profile);
        assert(reader_open(argv[1]));
        uint32_t hash = 2166136261u;
        for (unsigned i = 0; i < 65536; i++)
            hash = (hash ^ (profile == 11 ? reader_advance(i,widths[i]) : widths[i])) * 16777619u;
        assert(reader_layout() == hash);
        assert(label_bitmap(screen, 0, 0, 12, 1, 65535, "é星"));
        assert(screen[0] == 65535 && screen[reader_advance(233,widths[233])+1] == 65535);
        reader_close();
        assert(!reader_layout());
    }
    pagination(screen);
    puts("PASS glyph offsets and cached proportional and fixed bookmark layouts");
}
