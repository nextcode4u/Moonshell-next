#include "../source/art.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    char dest[32];
    assert(art_path("song.mp3", "jacket.bmp", dest, sizeof dest) && !strcmp(dest, "jacket.bmp"));
    assert(art_path("/a/sub/song.mp3", "cover.jpg", dest, sizeof dest));
    assert(!strcmp(dest, "/a/sub/cover.jpg"));
    assert(!art_path("/a/sub/song.mp3", "cover.jpg", dest, strlen(dest)));
    unsigned char tag[] = "ID3\002\0\0\0\0\0\041"
                          "TT2\0\0\003\0HiTP1\0\0\003\0Me"
                          "PIC\0\0\011\0JPG\003\0abc";
    FILE *f = tmpfile();
    TrackInfo info;
    assert(f && fwrite(tag, 1, sizeof(tag) - 1, f) == sizeof(tag) - 1);
    id3_scan(f, &info, true);
    assert(!strcmp(info.title, "Hi") && !strcmp(info.artist, "Me"));
    assert(info.bytes == 3 && info.offset == 40);
    id3_scan(f, &info, false);
    assert(!info.bytes && !strcmp(info.title, "Hi"));
    fclose(f);
    unsigned char release[] = "ID3\002\0\0\0\0\0\036"
                              "TAL\0\0\005\0HitsTP2\0\0\002\0ATYE\0\0\005\0"
                              "2026";
    release[9] = sizeof release - 11;
    f = tmpfile();
    assert(f && fwrite(release, 1, sizeof release - 1, f) == sizeof release - 1);
    id3_scan(f, &info, false);
    char label[ALBUM_LABEL];
    album_label(&info, label);
    assert(!strcmp(label, "Hits / A (2026)"));
    fclose(f);
    for (int v = 3; v <= 4; v++) {
        unsigned char ext[48] = {'I', 'D', '3', v, 0, 64};
        unsigned extra = v == 3 ? 10 : 6;
        ext[9] = extra + 13;
        ext[13] = 6;
        memcpy(ext + 10 + extra, "TIT2\0\0\0\003\0\0\0Hi", 13);
        f = tmpfile();
        assert(f && fwrite(ext, 1, sizeof ext, f) == sizeof ext);
        id3_scan(f, &info, true);
        assert(!strcmp(info.title, "Hi"));
        rewind(f);
        ext[13] = 64;
        assert(fwrite(ext, 1, sizeof ext, f) == sizeof ext);
        id3_scan(f, &info, true);
        assert(!info.title[0]);
        fclose(f);
    }
    puts("PASS ID3v2.2 text and pictures, v2.3/v2.4 extended header bounds");
}
