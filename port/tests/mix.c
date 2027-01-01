#include "../source/mix.h"
#include "../source/playlist.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    Mix m = {0};
    char name[48], path[MEDIA_PATH];
    assert(mix_add(&m, "sd:/Music", "星.mp3"));
    assert(mix_add(&m, "sd:/", "sd:/Books/Talk 01.opus"));
    assert(mix_add(&m, "sd:/Music", "星.mp3"));
    assert(!mix_add(&m, "sd:/", "../bad.mp3") && !mix_add(&m, "sd:/", "fat:/other.wav"));
    assert(mix_move(&m, 1, 0) && !mix_move(&m, 2, 3));
    assert(!mix_save(&m, "../name", name) && mix_save(&m, "Three songs", name));
    assert(!mix_save(&m, "Three songs", name));
    FILE *f = fopen("Three songs.m3u8", "rb");
    assert(f);
    for (unsigned i = 0; i < m.count; i++)
        assert(playlist_next(f, "fat:/", path) == 1 && !strcmp(path, m.path[i]));
    assert(!playlist_next(f, "fat:/", path));
    fclose(f);
    assert(mix_remove(&m, 1) && !mix_remove(&m, 2) && m.count == 2);
    assert(mix_save(&m, "", name) && !strcmp(name, "Mix001.m3u8"));
    assert(mix_save(&m, "", name) && !strcmp(name, "Mix002.m3u8"));
    mix_clear(&m);
    assert(!mix_save(&m, "", name));
    puts("PASS M3U8 creation, reorder, removal, Unicode, duplicates and overwrite refusal");
}
