// Read-only port bring-up. Keep the historical source tree intact.
#include <dirent.h>
#include <errno.h>
#include <fat.h>
#include <nds.h>
#include <stddef.h>
#include <stdio.h>
#include "verify.h"
#include "../../source/arm9/source/extlink_filestruct.h"

_Static_assert(sizeof(TExtLinkBody) == 4624, "EXT0 size changed");
_Static_assert(offsetof(TExtLinkBody, DataFullPathFilenameUnicode) == 1552,
               "EXT0 Unicode field moved");

static bool progress(const Report *r, const char *path)
{
    static unsigned turns;
    if (!(turns++ % 16)) {
        swiWaitForVBlank();
        scanKeys();
        if (keysHeld() & KEY_B)
            return false;
        consoleClear();
        printf("Read-only scan   Hold B to stop\n%u files  %u MiB\n%u errors\n%.180s", r->files,
               (unsigned)(r->bytes >> 20), r->errors, path);
    }
    return true;
}
static void check(void)
{
    static Report result;
    verify_files(&result, "/", progress);
    consoleClear();
    printf("Read-only scan  %s\n%u folders  %u files\n%u MiB read\n%u errors\n",
           result.cancelled ? "Stopped" : "Done", result.folders, result.files,
           (unsigned)(result.bytes >> 20), result.errors);
    if (result.errors)
        printf("First problem\n%.220s\n", result.first_error);
    printf("\nA Overview   START Exit");
}

static void probe(void)
{
    consoleClear();
    printf("Moonshell-next / storage probe\nMode: %s\nEXT0: %u bytes\n", isDSiMode() ? "DSi" : "DS",
           (unsigned)sizeof(TExtLinkBody));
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
    printf("A Refresh   X Read all files\nSTART Exit\n");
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
            if (keysDown() & KEY_START)
                return 0;
            if (keysDown() & KEY_X)
                check();
            if (keysDown() & KEY_A)
                probe();
        }
    }
    printf("No FAT volume mounted\n");
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & KEY_START));
    return 1;
}
