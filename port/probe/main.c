#include "../source/ui_locale.h"
#include "../source/expansion.h"
// Read-only port bring-up. Keep the historical source tree intact.
#include <dirent.h>
#include <errno.h>
#include <fat.h>
#include <nds.h>
#include <nds/system_counter.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/statvfs.h>
#include "verify.h"
#include "alignment.h"
#include "../source/plugins.h"
#include "../../source/arm9/source/extlink_filestruct.h"

_Static_assert(sizeof(TExtLinkBody) == 4624, "EXT0 size changed");
_Static_assert(offsetof(TExtLinkBody, DataFullPathFilenameUnicode) == 1552,
               "EXT0 Unicode field moved");

static bool progress(const Report *r, const char *path)
{
    static uint64_t last;
    uint64_t now = systemCounterGetTicks();
    if (!last || now - last >= (BUS_CLOCK / 64) / (plugins.disk_verbose ? 15 : 4)) {
        last = now;
        scanKeys();
        if (keysHeld() & KEY_B)
            return false;
        consoleClear();
        printf("%s\nB %s\n%u %s  %u MiB\n%u %s\n%.180s", ui(UI_SCAN), ui(UI_STOP), r->files,
               ui(UI_FILES), (unsigned)(r->bytes >> 20), r->errors, ui(UI_ERRORS), path);
    }
    return true;
}
static void alignment(void)
{
    consoleClear();
    Alignment status = alignment_probe(plugins.disk_skip_half);
    printf("FAT / CHK16BIT.BIN\n\n");
    if (status == ALIGN_MISSING)
        printf("%s\n/Moon tests/chk16bit.bin\n", ui(UI_MISSING));
    else {
        printf("32-bit  %s\n", ui(status == ALIGN_ERROR ? UI_FAILED : UI_DONE));
        if (status != ALIGN_ERROR)
            printf("16-bit  %s\n", ui(plugins.disk_skip_half ? UI_OFF
                                      : status == ALIGN_BOTH ? UI_DONE
                                                             : UI_FAILED));
    }
    printf("\nA %s   START %s", ui(UI_BACK), ui(UI_EXIT));
}

static void check(void)
{
    static Report result;
    consoleClear();
    printf("%s\nB %s", ui(UI_SCAN), ui(UI_STOP));
    verify_files(&result, "/", progress);
    consoleClear();
    printf("%s\n%s\n%s %u\n%s %u\n%u MiB\n%u %s\n", ui(UI_SCAN),
           ui(result.cancelled ? UI_STOPPED : UI_DONE), ui(UI_FILE_FOLDER), result.folders,
           ui(UI_FILES), result.files, (unsigned)(result.bytes >> 20), result.errors,
           ui(UI_ERRORS));
    if (result.errors)
        printf("%.220s\n", result.first_error);
    printf("\nA %s   START %s", ui(UI_BACK), ui(UI_EXIT));
}

static void volume(void)
{
    struct statvfs v;
    consoleClear();
    printf("MoonShell / %s\n\n", ui(UI_STORAGE));
    if (statvfs("/", &v) || !v.f_blocks || v.f_bfree > v.f_blocks || (!v.f_frsize && !v.f_bsize)) {
        printf("%s\n", ui(UI_FAILED));
    } else {
        uint64_t unit = v.f_frsize ? v.f_frsize : v.f_bsize;
        unsigned total = (unsigned)(v.f_blocks * unit >> 20);
        unsigned available = (unsigned)(v.f_bfree * unit >> 20);
        printf("%u / %u MiB %s\n", total - available, total, ui(UI_STORAGE));
        printf("%u MiB %s\n", available, ui(UI_FREE));
    }
    printf("\nA %s    START %s", ui(UI_BACK), ui(UI_EXIT));
}

static void probe(void)
{
    consoleClear();
    printf("MoonShell / %s\n%s\nEXT0 %u B\n", ui(UI_STORAGE), isDSiMode() ? "DSi" : "DS",
           (unsigned)sizeof(TExtLinkBody));
    DIR *dir = opendir(".");
    if (!dir) {
        printf("%s\n", ui(UI_BAD_DIR));
        return;
    }
    unsigned count = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry || !entry->d_name[0]) {
            if (errno)
                printf("%s %d\n", ui(UI_FAILED), errno);
            else
                printf("%s %u\n", ui(UI_FILES), count);
            break;
        }
        if (++count <= 10)
            printf("%.30s\n", entry->d_name);
    }
    closedir(dir);
    printf("A %s\nX %s\n", ui(UI_RESCAN), ui(UI_SCAN));
    if (!isDSiMode())
        printf("Y Slot-2 RAM\n");
    printf("L 16/32-bit FAT\n");
    printf("SELECT %s\nSTART %s\n", ui(UI_STORAGE), ui(UI_EXIT));
}

int main(void)
{
    consoleDemoInit()->PrintChar = label_character;
    printf("Moonshell-next / storage probe\nMounting storage...\n");
    if (fatInitDefault()) {
        settings_load();
        plugins_load();
        if (plugins.disk_auto && !plugins.disk_off)
            alignment();
        else
            probe();
        for (;;) {
            swiWaitForVBlank();
            scanKeys();
            if (keysDown() & KEY_START)
                return 0;
            if (keysDown() & KEY_L)
                alignment();
            if (keysDown() & KEY_SELECT)
                volume();
            if ((keysDown() & KEY_Y) && !isDSiMode()) {
                consoleClear();
                if (expansion_detect()) {
                    printf("Slot-2: %.23s\n%lu KiB\n", peripheralSlot2GetName(),
                           (unsigned long)peripheralSlot2RamSize() / 1024);
                    peripheralSlot2Close();
                } else
                    printf("Slot-2 RAM: %s\n", ui(UI_NONE));
                printf("A %s\nSTART %s", ui(UI_BACK), ui(UI_EXIT));
            }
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
