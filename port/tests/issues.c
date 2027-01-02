#include "../source/issue_text.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    for (unsigned lang = 0; lang < LANGUAGES; lang++) {
        assert(!issue_text(ISSUE_NONE, lang));
        assert(!issue_text(ISSUE_COUNT, lang));
        for (MediaIssue id = 1; id < ISSUE_COUNT; id++) {
            const char *s = issue_text(id, lang);
            assert(s && *s && !strchr(s, '\n'));
            if (label_cells(s) > 29) {
                fprintf(stderr, "Message %d language %u exceeds 29 cells\n", id, lang);
                return 1;
            }
        }
    }
    puts("PASS browser diagnostics fit all 15 language layouts");
}
