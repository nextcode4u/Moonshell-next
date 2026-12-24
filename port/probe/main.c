// Read-only port bring-up. Keep the historical source tree intact.
#include <dirent.h>
#include <errno.h>
#include <fat.h>
#include <nds.h>
#include <stddef.h>
#include <stdio.h>
#include "../../source/arm9/source/extlink_filestruct.h"

_Static_assert(sizeof(TExtLinkBody) == 4624, "EXT0 size changed");
_Static_assert(offsetof(TExtLinkBody, DataFullPathFilenameUnicode) == 1552,
               "EXT0 Unicode field moved");

static void probe(void)
{
    consoleClear();
    printf("Moonshell-next / storage probe\nMode: %s\nEXT0: %u bytes\n",
           isDSiMode() ? "DSi" : "DS", (unsigned)sizeof(TExtLinkBody));
    DIR *dir = opendir(".");
    if (!dir) {
        printf("Cannot open working folder\n");
        return;
    }
    unsigned count = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry || !entry->d_name[0]) {
            if (errno)
                printf("Read error %d\n", errno);
            else
                printf("Entries: %u\n", count);
            break;
        }
        if (++count <= 10)
            printf("%.30s\n", entry->d_name);
    }
    closedir(dir);
    printf("A: scan again\n");
}

int main(void)
{
    consoleDemoInit();
    printf("Moonshell-next / storage probe\nMounting storage...\n");
    if (fatInitDefault()) {
        probe();
        for (;;) {
            swiWaitForVBlank();
            scanKeys();
            if (keysDown() & KEY_A)
                probe();
        }
    }
    printf("No FAT volume mounted\n");
    for (;;)
        swiWaitForVBlank();
}
