#include "../source/history.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    History h;
    assert(history_read(&h) && !h.count);
    assert(!history_add("/../oops") && !history_add("relative") && !history_add("/file\nother"));
    for (int i = 0; i < 12; i++) {
        char p[100];
        snprintf(p, sizeof p, "/Album/曲 %d.wav", i);
        assert(history_add(p));
    }
    assert(history_read(&h) && h.count == 8 && !strcmp(h.files[7], "/Album/曲 4.wav"));
    assert(history_add("/Album/曲 7.wav") && history_read(&h) && h.count == 8 &&
           !strcmp(h.files[1], "/Album/曲 11.wav"));
    FILE *bad = fopen("recent/recent.txt", "wb");
    assert(bad);
    fputs("MSN1\n/incomplete", bad);
    fclose(bad);
    assert(history_read(&h) && h.count == 8 && !strcmp(h.files[0], "/Album/曲 11.wav"));
    assert(history_add("/ok") && history_clear() && history_read(&h) && !h.count);
    FILE *other = fopen("recent/recent.txt", "wb");
    assert(other && fputs("unrelated", other) >= 0 && !fclose(other));
    assert(!history_clear() && !history_add("/sample"));
    other = fopen("recent/recent.txt", "rb");
    assert(other && fgetc(other) == 'u' && !fclose(other));
    puts("PASS recent list deduplication, bounds, Unicode, interrupted saves and clear");
}
