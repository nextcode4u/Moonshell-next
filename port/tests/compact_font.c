#include "../source/reader.h"
#include <assert.h>
#include <string.h>

static uint16_t screen[256 * 192];

static void fixture(unsigned width, int bytes)
{
    FILE *out = fopen("reader.fnt", "wb");
    assert(out);
    static unsigned char table[65536];
    table['?'] = 4;
    table[0x661f] = width;
    assert(fwrite("MSFONT01", 1, 8, out) == 8);
    assert(fwrite(table, 1, sizeof table, out) == sizeof table);
    for (int i = 0; i < bytes; i++)
        fputc(i < 8 ? 1 : 128, out);
    assert(!fclose(out));
}

int main(void)
{
    fixture(8, 16);
    assert(reader_cell(screen, 248, 184, "星"));
    assert(screen[191*256+255] == 65535 && !screen[191*256+248]);
    assert(label_bitmap(screen, 0, 0, 8, 1, 42, "星"));
    assert(screen[7] == 42 && screen[7*256+7] == 42);
    assert(!reader_cell(screen, 249, 184, "星"));
    reader_close();
    for (int i = 0; i < 3; i++) {
        reader_language(i + 1);
        fixture(i == 2 ? 9 : 8, 15 + 2 * (i == 1) + (i == 2));
        assert(!reader_cell(screen, 0, 0, "星"));
        reader_close();
    }
    puts("PASS compact reader font, corner pixels, invalid widths and length checks");
}
