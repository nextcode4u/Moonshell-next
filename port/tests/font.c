#include "../source/reader.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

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
    puts("PASS glyph offsets and cached proportional and fixed bookmark layouts");
}
