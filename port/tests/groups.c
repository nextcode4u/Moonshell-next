#include "../source/groups.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    Groups g = {0};
    assert(!groups_init(&g, 0) && groups_init(&g, 32768));
    assert(groups_note(&g, 0, "Artist") == 1 && groups_note(&g, 1, "artist") == 1);
    assert(groups_note(&g, 1, "artist") == 1 && g.groups[0].tracks == 2);
    assert(groups_note(&g, 2, "") == 2 && !strcmp(g.groups[1].label, "(Untagged)"));
    for (unsigned i = 3; i < 32768; i++) {
        char label[32];
        snprintf(label, sizeof label, "Test %u", i);
        assert(groups_note(&g, i, label) == i);
    }
    assert(!groups_note(&g, 32768, "No"));
    groups_free(&g);
    assert(!g.ids && !g.count);
    assert(groups_init(&g, 2));
    assert(!groups_note(&g, 0,
                        "0123456789012345678901234567890123456789012345678901234567890123456789") &&
           g.full);
    groups_free(&g);
    puts("PASS artist grouping, untagged music, card limits and allocation bounds");
}
