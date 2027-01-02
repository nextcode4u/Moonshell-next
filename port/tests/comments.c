#include "../source/art.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    assert(argc > 1);
    for (int i = 1; i < argc; i++) {
        TrackInfo t;
        assert(!tags_read(argv[i], &t, false) && !strcmp(t.title, "Test") &&
               !strcmp(t.artist, "Abc") && !strcmp(t.album, "Album") && !strcmp(t.genre, "Rock") &&
               !t.bytes);
        char album[ALBUM_LABEL];
        album_label(&t, album);
        assert(!strcmp(album, "Album / Compilation (2026)"));
        t.album_artist[0] = 0;
        album_label(&t, album);
        assert(!strcmp(album, "Album / Abc (2026)"));
        assert(t.number == 7 && t.disc == 2);
        assert(t.gain[0] == 512 && t.gain[1] == 1280);
        unsigned char *pic = tags_read(argv[i], &t, true);
        assert(pic && t.bytes == 4 && !memcmp(pic, "abcd", 4));
        free(pic);
    }
    puts("PASS FLAC, Vorbis and Opus tags, images and text-only scans");
}
