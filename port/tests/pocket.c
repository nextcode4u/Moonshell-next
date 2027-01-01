#include "../source/pocket.h"
#include <assert.h>
#include <unistd.h>
#include <string.h>
int main(void)
{
    Pocket p = {0};
    assert(pocket_load(&p));
    assert(pocket_append(&p, "sd:/Songs", "A.wav", false));
    assert(pocket_append(&p, "sd:/Songs", "A.wav", false));
    assert(pocket_append(&p, "sd:/Songs", "B.wav", true));
    assert(!strcmp(p.queue.path[1], "/Songs/B.wav"));
    assert(pocket_store(&p));
    assert(!p.changed && pocket_store(&p));
    char file[MEDIA_PATH];
    assert(getcwd(file, sizeof file - 16));
    strcat(file, "/song.wav");
    FILE *f = fopen(file, "wb");
    assert(f);
    fputs("sample", f);
    fclose(f);
    assert(pocket_append(&p, "/", file, false));
    assert(pocket_mark(&p, 3, 12));
    pocket_move(&p, 3, 1);
    assert(p.index == 1 && p.second == 12);
    assert(pocket_record(&p, file, 23, 90, false));
    assert(pocket_store(&p));
    pocket_free(&p);
    assert(pocket_load(&p) && p.count == 1 && p.queue.count == 4 && p.index == 1 && p.second == 12);
    assert(p.recent[0].plays == 1 && pocket_valid(file, p.bytes, p.stamp));
    f = fopen(file, "ab");
    fputs("new", f);
    fclose(f);
    assert(!pocket_valid(file, p.bytes, p.stamp));
    pocket_remove(&p, 0);
    assert(p.index == 0);
    pocket_remove(&p, 0);
    assert(!p.second);
    f = fopen("./listen1.bin", "wb");
    assert(f);
    fputs("short", f);
    fclose(f);
    assert(pocket_load(&p) && p.queue.count == 3 && p.count == 0);
    assert(!pocket_append(&p, "sd:/Songs", "../bad", false));
    assert(pocket_append(&p, "sd:/Songs", "B.wav", false));
    assert(!pocket_store(&p));
    pocket_free(&p);
    puts("PASS queue generations, duplicate reorder, saved position, stale files and fallback");
}
