#include "../source/option_rows.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    unsigned seen[LABEL_COUNT] = {0};
    for (int layout = 0; layout < 2; layout++) {
        int ntabs = layout ? 3 : 4;
        assert(!option_page(layout, ntabs).count && !option_page(layout, -1).count);
        int rows = 0;
        for (int tab = 0; tab < ntabs; tab++) {
            OptionPage group = option_page(layout, tab);
            rows += group.count;
            for (int i = 0; i < group.count; i++) {
                Label id = group.items[i];
                assert(!(seen[id] & (1 << layout)));
                seen[id] |= 1 << layout;
                for (int language = 0; language < LANGUAGES; language++) {
                    Preferences p = {.language = language};
                    Preferences before = p;
                    char text[12];
                    int checked;
                    assert(*option_value(&p, id, text, &checked));
                    bool viewer = id == UI_KEEP_ZOOM || id == UI_FAST_PAN || id == UI_FAST_DRAG;
                    if (viewer)
                        assert(checked == 0);
                    option_change(&p, id, false);
                    assert(memcmp(&p, &before, sizeof p) != 0);
                    assert(*option_value(&p, id, text, &checked));
                    if (viewer)
                        assert(checked == 1);
                    option_change(&p, id, true);
                    assert(!memcmp(&p, &before, sizeof p));
                }
            }
        }
        assert(rows == 25);
    }
    for (int i = 0; i < LABEL_COUNT; i++)
        assert(!seen[i] || seen[i] == 3);
    Preferences p = {0};
    for (int i = 0; i < 2; i++) {
        int checked;
        char text[12];
        option_value(&p, UI_CLASSIC, text, &checked);
        assert(checked == !i);
        option_change(&p, UI_CLASSIC, true);
        option_change(&p, UI_CLOCK_DELAY, false);
        assert(p.clock_delay == (i ? 10 : 5));
    }
    for (int y = 0; y < 192; y++) {
        int row = option_row_hit(y, 5, 9);
        assert(row == (y >= 88 && y < 168 ? 5 + (y - 88) / 20 : -1));
    }
    assert(option_tab_hit(150, 38) == 0 && option_tab_hit(40, 67) == 1);
    assert(option_tab_hit(145, 67) == 2 && option_tab_hit(190, 67) == 3);
    puts("PASS both options layouts expose the same 25 preferences, reversible changes and touch "
         "bounds");
}
