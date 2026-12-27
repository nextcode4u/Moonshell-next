#include "../source/playlist.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    assert(playlist_file("a.M3U") && playlist_file("x.m3u8") && !playlist_file("a.mp3"));
    FILE *f = tmpfile();
    assert(f);
    fputs("\xef\xbb\xbf#EXTM3U\r\n#EXTINF:7,Artist\n ./one.mp3\r../other\\星.ogg\n", f);
    fputs("https://invalid/test.mp3\n//server/a.wav\nfat:/wrong.mp3\n../../../"
          "escape.mp3\nloop.m3u8\n",
          f);
    for (int i = 0; i < 1100; i++)
        fputc('A', f);
    fputs("too-long.mp3\nsd:/music/two.mp3\n\"two words.wav\"\n/last.flac", f);
    rewind(f);
    char path[MEDIA_PATH];
    const char *expected[] = {"/music/lists/one.mp3", "/music/other/星.ogg", "/music/two.mp3",
                              "/music/lists/two words.wav", "/last.flac"};
    for (int i = 0; i < 5; i++) {
        assert(playlist_next(f, "sd:/music/lists", path) == 1);
        assert(!strcmp(path, expected[i]));
    }
    assert(!playlist_next(f, "sd:/music/lists", path));
    fclose(f);
    puts("PASS M3U paths, UTF-8, comments, long lines and local volume bounds");
}
