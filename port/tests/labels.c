#include "../source/labels.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    const unsigned widths[] = {
#define LABEL(key, width, ...) width,
#include "../source/labels.inc"
#undef LABEL
    };
    for (unsigned k = 0; k < LABEL_COUNT; k++) {
        assert(!strcmp(translated(LANGUAGES, k), translated(0, k)));
        for (unsigned l = 0; l < LANGUAGES; l++) {
            const char *v = translated(l, k);
            assert(*v && strlen(v) <= widths[k]);
            for (; *v; v++)
                assert(*v >= 32 && *v <= 126);
        }
    }
    printf("PASS %d localized labels across %d languages and invalid-language fallback\n",
           LABEL_COUNT, LANGUAGES);
}
