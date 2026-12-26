#include "../source/capture.h"
#include <assert.h>
int main(void)
{
    static uint16_t a[49152], b[49152], map[1024], tiles[12288], palette[256];
    CaptureLayer layers[] = {{a, map, tiles, palette}, {b, map, tiles, palette}};
    b[191 * 256] = 31 << 10;
    a[0] = 31;
    map[1] = 1 | (2 << 12);
    tiles[16] = 15;
    palette[47] = 31 << 5;
    FILE *f = tmpfile();
    assert(f && capture_write(f, layers) && ftell(f) == 54 + 384 * 768);
    rewind(f);
    assert(fgetc(f) == 'B' && fgetc(f) == 'M');
    assert(!fseek(f, 54, SEEK_SET) && fgetc(f) == 255 && fgetc(f) == 0 && fgetc(f) == 0);
    assert(!fseek(f, -768, SEEK_END) && fgetc(f) == 0 && fgetc(f) == 0 && fgetc(f) == 255);
    assert(!fseek(f, 21, SEEK_CUR) && fgetc(f) == 0 && fgetc(f) == 255 && fgetc(f) == 0);
    fclose(f);
    puts("PASS two-screen BMP layout, row order and text palette");
}
