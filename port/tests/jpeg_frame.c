#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "../stb/stb_image.h"
#include "../source/jpeg_frame.h"
#include <assert.h>

int main(int argc, char **argv)
{
    static unsigned char data[98304];
    static uint16_t screen[256 * 192];
    assert(argc > 1);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        assert(f);
        size_t size = fread(data, 1, sizeof data, f);
        fclose(f);
        int w, h, n;
        unsigned char *rgb = stbi_load_from_memory(data, size, &w, &h, &n, 3);
        assert(rgb);
        memset(screen, 0, sizeof screen);
        assert(!jpeg_frame420(data, 12, screen, w, h));
        assert(!jpeg_frame420(data, size, screen, w + 1, h));
        if (strstr(argv[i], "444")) {
            assert(!jpeg_frame420(data, size, screen, w, h));
            stbi_image_free(rgb);
            continue;
        }
        assert(jpeg_frame420(data, size, screen, w, h));
        unsigned char *p = rgb;
        for (int y = 0; y < 192; y++) {
            for (int x = 0; x < 256; x++) {
                int dx = x - (256 - w) / 2, dy = y - (192 - h) / 2;
                unsigned expected = 0;
                if (dx >= 0 && dx < w && dy >= 0 && dy < h) {
                    expected = 0x8000 | (p[0] >> 3) | ((p[1] >> 3) << 5) | ((p[2] >> 3) << 10);
                    p += 3;
                }
                assert(screen[256 * y + x] == expected);
            }
        }
        stbi_image_free(rgb);
    }
    puts("PASS direct MJPEG RGB555 matches stb, including margins, fallback and malformed input");
}
