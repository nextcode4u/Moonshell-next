#include "../source/dpg_index.h"
#include <assert.h>
#include <string.h>
static bool cancel(void) { return false; }
int main(void)
{
    unsigned char data[2080] = {0};
    const char seq[] = {0, 0, 1, (char)0xb3, 0, 0, 1, 0, 0, 0, 1, 0};
    memcpy(data + 40, seq, sizeof(seq));
    memcpy(data + 40 + 1022, seq, sizeof(seq));
    DpgPoint table[] = {{0, 0}, {2, 1022}};
    memcpy(data + 2000, table, sizeof(table));
    FILE *f = tmpfile();
    assert(f && fwrite(data, 1, sizeof(data), f) == sizeof(data));
    DpgPoint p;
    DpgIndex idx = {.start = 40, .size = 1800};
    dpg_observe(&idx, data + 40, 1024, 0, 0);
    dpg_observe(&idx, data + 1064, 776, 1024, 0);
    assert(idx.slot == 2 && idx.recent[1].frame == 2 && idx.recent[1].offset == 1022);
    idx.poll = cancel;
    assert(!dpg_find(f, &idx, 3, &p));
    idx.poll = NULL;
    assert(dpg_find(f, &idx, 3, &p) && p.frame == 2 && p.offset == 1022);
    assert(dpg_find(f, &idx, 0, &p) && !p.frame && !p.offset);
    assert(!dpg_find(f, &idx, 4, &p));
    idx.table = 2000;
    idx.entries = 2;
    assert(dpg_find(f, &idx, 2, &p) && p.offset == 1022);
    idx.table = 2001;
    assert(dpg_find(f, &idx, 2, &p) && p.offset == 1022);
    assert(!idx.entries);
    dpg_observe(&idx, data + 40, 8, 1300, 4);
    assert(idx.recent[(idx.slot-1)%64].offset == 1300);
    fclose(f);
    puts("PASS DPG seek table, scan fallback, split start code, reverse seek and EOF");
}
