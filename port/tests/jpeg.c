#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"
#include "../source/jpeg_preview.h"

int main(int argc, char **argv)
{
    assert(argc == 4);
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    int w = -1, h = -1;
    unsigned char *p = jpeg_preview(f, &w, &h);
    assert(p && w == atoi(argv[2]) && h == atoi(argv[3]));
    for (int y = 0; y < h; y++) {
        unsigned char *row = p + y * w * 3;
        assert(row[0] > 200 && row[1] < 30 && row[2] < 30);
        unsigned char *end = row + (w - 1) * 3;
        assert(end[2] > 200 && end[0] < 30 && end[1] < 30);
    }
    free(p);
    assert(!fseek(f, 0, SEEK_END));
    long length = ftell(f);
    assert(length > 200 && length < 10000000);
    rewind(f);
    p = malloc(length);
    assert(p && fread(p, 1, length, f) == (size_t)length);
    fclose(f);
    if (strstr(argv[1], "album.jpg")) {
        unsigned char *art = jpeg_reduced(NULL, p, length, &w, &h);
        assert(art && w == 80 && h == 80);
        assert(art[0] > 200 && art[3*w*h - 1] > 200);
        free(art);
        assert(!jpeg_reduced(NULL, p, length / 2, &w, &h));
    }
    for (int i = 0; i < 4; i++) {
        FILE *cut = tmpfile();
        long size = i == 0 ? 10 : i == 1 ? length / 2 : length - 2;
        if (i == 3 && strstr(argv[1], "progressive.jpg")) {
            fclose(cut);
            break;
        }
        if (i == 3)
            size = length;
        if (i == 3)
            for (long j = 0; j < size - 1; j++)
                if (p[j] == 255 && p[j + 1] == 192) {
                    p[j + 1] = 194;
                    break;
                }
        assert(cut && fwrite(p, 1, size, cut) == (size_t)size);
        assert(!jpeg_preview(cut, &w, &h));
        fclose(cut);
    }
    free(p);
    printf("PASS reduced JPEG %d x %d, cropped edges and incomplete input\n", w, h);
}
