#include "../source/pocket.h"
#include <assert.h>
#include <unistd.h>
#include <string.h>
int main(void)
{
    Pocket p = {0};
    assert(pocket_enqueue_live(&p, "sd:/Music", "Intro.wav", -1, "Intro.wav", false));
    assert(pocket_enqueue_live(&p, "sd:/Music", "Intro.wav", 1, "End.wav", true));
    assert(p.queue.count == 3 && p.index == 1 && !strcmp(p.queue.path[2], "/Music/End.wav"));
    assert(pocket_enqueue_live(&p, "sd:/Music", "Intro.wav", -1, "Middle.wav", true));
    assert(p.index == 1 && !strcmp(p.queue.path[2], "/Music/Middle.wav"));
    assert(!pocket_enqueue_live(&p, "sd:/Music", "Other.wav", 1, "x.wav", true));
    assert(!pocket_enqueue_live(&p, "sd:/Music", "Other.wav", -1, "fat:/x.wav", true));
    assert(p.index == 1 && p.queue.count == 4);
    while (p.queue.count < MIX_CAPACITY - 1)
        assert(pocket_append(&p, "/", "Song.wav", false));
    assert(!pocket_enqueue_live(&p, "/", "New.wav", -1, "Last.wav", false));
    assert(p.queue.count == MIX_CAPACITY - 1 && p.index == 1);
    assert(pocket_enqueue_live(&p, "sd:/Music", "Intro.wav", 1, "Final.wav", false));
    assert(p.queue.count == MIX_CAPACITY &&
           !pocket_enqueue_live(&p, "/", "A.wav", -1, "B.wav", true));
    pocket_free(&p);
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
    assert(!remove("listen1.bin"));
    assert(pocket_record(&p, file, 15, 90, false) && pocket_store(&p));
    pocket_forget(&p, 0);
    assert(pocket_store(&p) && !p.forget_pending);
    assert(!remove("listen1.bin"));
    assert(pocket_load(&p) && !p.count && p.queue.count == 4);
    pocket_free(&p);
    puts("PASS queue generations, duplicate reorder, saved position, stale files and fallback");
}
