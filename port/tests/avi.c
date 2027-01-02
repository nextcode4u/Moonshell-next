#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "../stb/stb_image.h"
#include "../source/avi.h"
#include "../source/jpeg_frame.h"
#include "../source/mkv.h"
#include <assert.h>
#include <string.h>
static uint16_t screen[49152];
static void bad_header(FILE *f, const char *chunk, unsigned field, unsigned value,
                       MediaIssue expected)
{
    unsigned char buf[4096];
    rewind(f);
    assert(fread(buf, 1, sizeof buf, f) == sizeof buf);
    unsigned i = 0;
    while (i + 64 < sizeof buf && memcmp(buf + i, chunk, 4))
        i++;
    assert(i + 64 < sizeof buf);
    long offset = i + 8 + field;
    assert(!fseek(f, offset, SEEK_SET));
    for (unsigned j = 0; j < 4; j++)
        assert(fputc((value >> (8 * j)) & 255, f) != EOF);
    rewind(f);
    assert(avi_open(f) == (expected == ISSUE_NONE) && avi_issue == expected);
    avi_close();
    assert(avi_issue == expected);
    assert(!fseek(f, offset, SEEK_SET) && fwrite(buf + offset, 1, 4, f) == 4);
    rewind(f);
}
int main(int argc, char **argv)
{
    unsigned shown = 0, dropped = 0;
    assert(argc == 2);
    FILE *f = fopen(argv[1], "rb");
    if (strstr(argv[1], "overlimit.")) {
        assert(f);
        if (strstr(argv[1], ".avi"))
            assert(!avi_open(f) && avi_issue == ISSUE_RATE);
        else
            assert(!mkv_open(f));
        fclose(f);
        puts("PASS rates over 60 fps rejected");
        return 0;
    }
    if (strstr(argv[1], "fast60.")) {
        bool mkv = strstr(argv[1], ".mkv") != NULL;
        assert(f && (mkv ? mkv_open(f) : avi_open(f)));
        unsigned rate = mkv ? mkv_rate() : avi_rate();
        assert((mkv ? mkv_length() : avi_length()) == rate * 2);
        for (unsigned ms = 0; ms < 2000; ms++) {
            assert(mkv ? mkv_draw(f, ms, screen, &shown, &dropped)
                       : avi_draw(f, ms, screen, &shown, &dropped));
        }
        assert(shown == 120 && !dropped);
        assert(mkv ? mkv_seek(0) : avi_seek(f, 0));
        assert(mkv ? mkv_draw(f, 0, screen, &shown, &dropped)
                   : avi_draw(f, 0, screen, &shown, &dropped));
        assert(shown == 121);
        assert(mkv ? mkv_seek(0) : avi_seek(f, 0));
        assert(mkv ? mkv_draw(f, 1, screen, &shown, &dropped)
                   : avi_draw(f, 1, screen, &shown, &dropped));
        assert(shown == 122);
        if (mkv)
            mkv_close();
        else
            avi_close();
        fclose(f);
        puts("PASS 60 fps MJPEG, 120 presentations in two seconds and repeated seek");
        return 0;
    }
    if (strstr(argv[1], "xvid.avi")) {
        FILE *copy = tmpfile();
        assert(f && copy);
        unsigned char buf[4096];
        size_t bytes;
        while ((bytes = fread(buf, 1, sizeof buf, f)))
            assert(fwrite(buf, 1, bytes, copy) == bytes);
        assert(!ferror(f));
        fclose(f);
        f = copy;
        const char *tags[] = {"FMP4", "mp4v", "DX50", "DivX", "xViD", "H264", "DIV3"};
        for (unsigned i = 0; i < sizeof tags / sizeof tags[0]; i++) {
            const char *t = tags[i];
            unsigned code = t[0] | t[1] << 8 | t[2] << 16 | (unsigned)t[3] << 24;
            bad_header(f, "strf", 16, code, i < 5 ? ISSUE_NONE : ISSUE_CODEC);
        }
        bad_header(f, "strh", 24, 99999999, ISSUE_RATE);
        bad_header(f, "strh", 0, 0, ISSUE_ORDER);
        bad_header(f, "strf", 4, 160, ISSUE_XWIDTH);
        bad_header(f, "strf", 8, 136, ISSUE_NONE);
        bad_header(f, "strf", 8, 194, ISSUE_XHEIGHT);
        bad_header(f, "strf", 8, 145, ISSUE_XHEIGHT);
        bad_header(f, "strf", 16, 0, ISSUE_CODEC);
        bad_header(f, "RIFF", 0, 0, ISSUE_AVI);
        assert(avi_open(f) && avi_issue == ISSUE_NONE && avi_mp3() && avi_rate() == 32000);
        // Alternate between the two AVI handles and force both page eviction
        // and reads spanning multiple page boundaries.
        FILE *second = fopen(argv[1], "rb");
        assert(second);
        static unsigned char expected[35000], actual[35000];
        const unsigned offsets[] = {16381, 49150, 16400, 16383, 65533, 16381};
        for (unsigned i = 0; i < sizeof offsets / sizeof offsets[0]; i++) {
            unsigned at = offsets[i];
            unsigned size = i == 0 ? sizeof actual : 512;
            assert(!fseek(second, at, SEEK_SET));
            assert(fread(expected, 1, size, second) == size);
            assert(avi_read_at(i % 2 ? f : second, at, actual, size));
            assert(!memcmp(actual, expected, size));
        }
        fclose(second);
        FILE *ref = fopen("reference.mp3", "rb");
        assert(ref);
        unsigned char a[901], b[901];
        unsigned total = 0, n;
        while ((n = avi_bytes(f, a, sizeof a))) {
            assert(fread(b, 1, n, ref) == n && !memcmp(a, b, n));
            total += n;
        }
        assert(total > 32000 && fgetc(ref) == EOF);
        assert(avi_seek(f, 32000) && !fseek(ref, 8000, SEEK_SET));
        assert(avi_bytes(f, a, 901) == 901 && fread(b, 1, 901, ref) == 901 && !memcmp(a, b, 901));
        avi_close();
        fclose(ref);
        fclose(f);
        puts("PASS Xvid AVI packet boundaries, MP3 bytes and constant-rate seeking");
        return 0;
    }
    if (strstr(argv[1], ".webm")) {
        assert(f && mkv_open(f));
        assert(mkv_rate() == 24000 && mkv_length() == 240000);
        int16_t pcm[512];
        unsigned pos = 0;
        bool fast = strstr(argv[1], "fast30") != NULL;
        for (unsigned ms = 0; ms < 10000; ms += 100) {
            assert(mkv_draw(f, ms + 10, screen, &shown, &dropped));
            for (int i = 0; i < 10; i++) {
                assert(mkv_read(f, pcm, 240) == 240);
                pos += 240;
            }
        }
        assert(pos == 240000 && !mkv_read(f, pcm, 1));
        if (fast)
            printf("VP8 frames %u, skipped %u\n", shown, dropped);
        assert(shown - dropped == 100 && (fast ? dropped > 180 : !dropped));
        assert(mkv_seek(72000) && mkv_read(f, pcm, 256) == 256 &&
               mkv_draw(f, 3000, screen, &shown, &dropped));
        mkv_close();
        fclose(f);
        puts("PASS WebM VP8 and Opus, 100 presentations, end padding and seek");
        return 0;
    }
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
