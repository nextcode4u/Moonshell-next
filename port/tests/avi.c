#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "../stb/stb_image.h"
#include "../source/avi.h"
#include "../source/mkv.h"
#include <assert.h>
#include <string.h>
static uint16_t screen[49152];
int main(int argc, char **argv)
{
    unsigned shown = 0, dropped = 0;
    assert(argc == 2);
    FILE *f = fopen(argv[1], "rb");
    if (strstr(argv[1], ".mkv")) {
        assert(f);
        if (strstr(argv[1], "bad")) {
            assert(!mkv_open(f));
            fclose(f);
            return 0;
        }
        assert(mkv_open(f) && mkv_length() == mkv_rate() * 8);
        int16_t l[512], r[512];
        assert(mkv_read(f, l, 256) == 256 && mkv_draw(f, 0, screen, &shown, &dropped));
        assert(mkv_seek(mkv_rate() * 5) && mkv_draw(f, 5000, screen, &shown, &dropped));
        assert(shown == 2 && mkv_seek(0) && mkv_read(f, r, 256) == 256 && !memcmp(l, r, sizeof l));
        mkv_close();
        fclose(f);
        puts("PASS Matroska MJPEG and interleaved PCM seek");
        return 0;
    }
    assert(f && avi_open(f));
    assert(avi_length() == avi_rate() * 8);
    int16_t left[512], right[512];
    assert(avi_read(f, left, 256) == 256);
    assert(avi_draw(f, 0, screen, &shown, &dropped) && screen[96 * 256 + 128]);
    assert(avi_draw(f, 5000, screen, &shown, &dropped) && shown == 2 && dropped == 49);
    assert(avi_seek(f, avi_rate() * 6) && avi_read(f, right, 256) == 256);
    assert(avi_seek(f, 0) && avi_read(f, right, 256) == 256 && !memcmp(left, right, sizeof left));
    assert(avi_draw(f, 0, screen, &shown, &dropped));
    fclose(f);
    avi_close();
    f = tmpfile();
    assert(f);
    fputs("RIFF\xff\xff\xff\x7f"
          "AVI ",
          f);
    assert(!avi_open(f));
    fclose(f);
    puts("PASS AVI MJPEG, PCM or silent clock, picture skip and reverse seek");
}
