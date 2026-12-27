#include "../source/accessories.h"
#include "../source/launch.h"
#include <assert.h>
#include <string.h>
#include <sys/stat.h>
static void file(const char *path)
{
    FILE *f = fopen(path, "wb");
    assert(f && fputs("example", f) >= 0 && !fclose(f));
}
int main(void)
{
    mkdir("next", 0700);
    mkdir("classic", 0700);
    mkdir("classic/extlink", 0700);
    mkdir("classic/launch", 0700);
    mkdir("next/extlink", 0700);
    file("classic/launch/Timer.nds");
    file("classic/extlink/txt.demo.nds");
    discover_apps();
    assert(!strcmp(accessory(0), "classic/launch/Timer.nds") && !accessory(1));
    assert(!strcmp(handler_for("A.TXT"), "classic/extlink/txt.demo.nds"));
    file("classic/launch/Alarm.nds");
    file("classic/extlink/txt.nds");
    discover_apps();
    assert(!strcmp(accessory(0), "classic/launch/Alarm.nds"));
    assert(!strcmp(handler_for("a.txt"), "classic/extlink/txt.nds"));
    file("next/extlink/txt.test.nds");
    discover_apps();
    assert(!strcmp(handler_for("a.txt"), "next/extlink/txt.test.nds"));
    assert(!handler_for("a.nds") && !handler_for("a"));
    assert(!mkdir("classic/launch/folder.nds", 0700));
    assert(!mkdir("classic/extlink/jpg.nds", 0700));
    for (int i = 0; i < 21; i++) {
        char tool[64];
        snprintf(tool, sizeof tool, "classic/launch/Tool%02d.nds", i);
        file(tool);
    }
    discover_apps();
    assert(!handler_for("photo.jpg"));
    assert(!strcmp(accessory(22), "classic/launch/Tool20.nds") && !accessory(23));
    file("classic/extlink.dat");
    assert(publish_ext0("sd:/txt.nds", "sd:/a test.txt"));
    FILE *f = fopen("classic/extlink.dat", "rb");
    char path[MEDIA_PATH];
    assert(f && ext0_read(f, path) && !strcmp(path, "/a test.txt"));
    fclose(f);
    assert(publish_ext0("sd:/txt.nds", "sd:/星.txt"));
    f = fopen("classic/extlink.dat", "rb");
    assert(f && ext0_read(f, path) && !strcmp(path, "/星.txt"));
    fclose(f);
    f = fopen("classic/msnext.orig", "rb");
    assert(f && fgetc(f) == 'e');
    fclose(f);
    file("classic/msnext.tmp");
    assert(!publish_ext0("sd:/txt.nds", "sd:/file.txt"));
    puts("PASS handler precedence, accessories, Unicode EXT0, backup and collision");
}
