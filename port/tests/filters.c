#include "../source/filters.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    FileInfo file = {.name = "Track.MP3", .archive = true, .bytes = 5000};
    Preferences prefs = {.hide_empty = true, .hide_system = true};
    assert(!file_filters(&file, &prefs, false));
    prefs.hide_archive = prefs.hide_readonly = true;
    assert(file_filters(&file, &prefs, false) == FILTER_ARCHIVE);
    for (int flags = 0; flags < 32; flags++) {
        file.hidden = flags & FILTER_HIDDEN;
        file.system = flags & FILTER_SYSTEM;
        file.empty = flags & FILTER_EMPTY;
        file.readonly = flags & FILTER_READONLY;
        file.archive = flags & FILTER_ARCHIVE;
        file.folder = false;
        assert(file_filters(&file, &prefs, false) == (unsigned)flags);
        file.folder = true;
        assert(file_filters(&file, &prefs, false) == (flags & 3u));
    }
    file = (FileInfo){.name = ".hidden.mp3"};
    assert(file_filters(&file, &prefs, true) == FILTER_HIDDEN);
    prefs.show_hidden = true;
    assert(!file_filters(&file, &prefs, true));
    prefs = (Preferences){.hide_nds = true};
    file = (FileInfo){.name = "Mixed.NdS"};
    assert(file_filters(&file, &prefs, false) == FILTER_NDS);
    file.folder = true;
    assert(!file_filters(&file, &prefs, false));
    char row[20];
    assert(!strcmp(row_caption("星.v2.nds", true, row, sizeof row), "星.v2"));
    assert(!strcmp(row_caption(".hidden", true, row, sizeof row), ".hidden"));
    assert(!strcmp(row_caption("ab.nds", true, row, 2), "ab.nds"));
    puts("PASS MP3 archive visibility and all attribute combinations");
}
