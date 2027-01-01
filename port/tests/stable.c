#include "../source/stable.h"
#include "../source/order.h"
#include <assert.h>
#include <string.h>

static unsigned char data[2049];
static Preferences p;
static StableLocation location;

static void put(unsigned at, const char *s)
{
    do {
        data[at] = *s;
        data[at + 1] = 0;
        at += 2;
    } while (*s++);
}

static bool read_state(unsigned n, const char *id)
{
    FILE *f = tmpfile(), *lang = tmpfile();
    assert(f && lang && fwrite(data, 1, n, f) == n);
    fputs(id, lang);
    rewind(f);
    rewind(lang);
    bool ok = stable_read(f, lang, &p, &location);
    fclose(f);
    fclose(lang);
    return ok;
}

int main(int argc, char **argv)
{
    data[0] = data[2] = 9;
    data[3] = 2;
    data[1584] = 1;
    put(24, "/Skins/Sky.skn");
    put(552, "/Music/Album");
    put(1064, "Track A.mp3");
    data[12] = 97;
    data[16] = 32;
    data[5] = data[6] = data[538] = data[1586] = data[1587] = data[1589] = 1;
    data[1592] = data[1593] = 1;
    data[1594] = 2;
    data[1596] = 30;
    data[1613] = data[1616] = 1;
    data[1585] = 2;
    p.music = 67;
    assert(read_state(2048, "101") && p.double_rows && p.language == 2 && p.music == 67);
    assert(p.order == SHUFFLE);
    assert(p.movie == 64 && p.menu_click && p.boot_check && p.lock_folder);
    assert(!p.clock_twelve && p.clock_style == 1 && p.clock_background == 2 && p.clock_delay == 30);
    assert(p.hide_sizes && p.hide_extensions && p.hide_nds && p.hide_covers && p.hide_thumbnails);
    assert(p.show_hidden && !p.hide_system && p.hide_readonly && p.hide_archive);
    assert(!strcmp(location.folder, "/Music/Album") && !strcmp(location.selection, "Track A.mp3"));
    assert(!strcmp(p.skin, "/Skins/Sky.skn"));
    data[1584] = 0;
    data[38] = 0x1f;
    data[39] = 0x66;
    assert(read_state(2048, "932") && p.language == 10 && !p.double_rows &&
           !strcmp(p.skin, "/Skins/星ky.skn"));
    put(24, "/../bad.skn");
    put(552, "fat:/folder");
    put(1064, "../Track.mp3");
    p.skin[0] = 0;
    assert(read_state(2048, "999") && !p.skin[0] && !location.folder[0] && !location.selection[0] &&
           p.language == 10);
    assert(!read_state(2047, "000") && !read_state(2049, "000"));
    data[1584] = 2;
    assert(!read_state(2048, "000"));
    data[1584] = 1;
    data[0] = 0;
    assert(!read_state(2048, "000") && !p.double_rows && p.language == 10);
    if (argc == 3) {
        for (int i = 1; i <= 2; i++) {
            FILE *in = fopen(argv[i], "rb");
            assert(in && stable_read(in, NULL, &p, &location));
            assert(p.double_rows == (i == 1));
            assert(!strcmp(p.skin, i == 1 ? "/A.skn" : "/MOONSHL2/INTERNAL/default.skn"));
            assert(!strcmp(location.selection, i == 1 ? "A.skn" : "moonshl2"));
            fclose(in);
        }
    }
    puts("PASS Stable skin, last folder, selection, language, row mode and malformed state");
}
