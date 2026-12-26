#include "../source/gallery.h"
#include <assert.h>
#include <stdlib.h>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"
int main(void)
{
    int w, h;
    FILE *f = fopen("sample.ipk", "rb");
    assert(f && gallery_count(f) == 2);
    unsigned char data[1024];
    rewind(f);
    size_t bytes = fread(data, 1, sizeof data, f);
    assert(bytes > 520 && bytes < sizeof data);
    FILE *bad = tmpfile();
    assert(bad);
    for (size_t i = 0; i < bytes; i++) {
        if (i)
            assert(fputc(data[i - 1], bad) != EOF);
        fflush(bad);
        assert(!gallery_page(bad, 1, &w, &h));
        fseek(bad, 0, SEEK_END);
    }
    fclose(bad);
    for (int i = 0; i < 2; i++) {
        uint8_t *p = gallery_page(f, i, &w, &h);
        assert(p && w == 2 && h == 1 && p[0] == 248 && p[4] == 248);
        free(p);
    }
    assert(!gallery_page(f, 2, &w, &h));
    fclose(f);
    f = fopen("bad.ipk", "rb");
    assert(f && !gallery_page(f, 0, &w, &h));
    fclose(f);
    f = fopen("huge.bmp", "rb");
    assert(f);
    uint8_t *p = bmp_preview(f, &w, &h);
    assert(p && w == 512 && h == 256 && p[0] == 255 && p[(h - 1) * w * 3 + 2] == 255);
    free(p);
    fclose(f);
    static uint16_t small[64 * 48], row[256];
    f = tmpfile();
    unsigned header[13] = {0x34475044, 0, 0, 0, 0, 98356, 0, 0, 0, 0, 0, 0, 0x304d4854};
    assert(f && fwrite(header, 1, 52, f) == 52);
    rewind(f);
    assert(!gallery_movie(f, small));
    fseek(f, 0, SEEK_END);
    for (int i = 0; i < 192; i++) {
        row[2] = i;
        assert(fwrite(row, 1, 512, f) == 512);
    }
    rewind(f);
    assert(gallery_movie(f, small));
    assert(small[0] == 0x8002 && small[47 * 64] == (0x8000 | 190));
    fclose(f);
    puts("PASS DPG4 thumbnail offsets, truncation and downsampling");
    puts("PASS IPK direct and indexed color previews, bad offsets and large BMP sampling");
}
