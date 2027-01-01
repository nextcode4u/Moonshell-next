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
    // Each active language maps IDs to a shared bank of 672 hardware slots.
    // Two distinct IDs in one profile must never overwrite the same tile.
    unsigned tiles[LANGUAGES][LABEL_TILE_CAP] = {{0}};
    for (unsigned k = 0; k < LABEL_COUNT; k++) {
        assert(!strcmp(translated(LANGUAGES, k), translated(0, k)));
        for (unsigned l = 0; l < LANGUAGES; l++) {
            const char *v = translated(l, k);
            assert(*v && label_cells(v) <= widths[k]);
            for (; *v; v++)
                if ((unsigned char)*v >= 128) {
                    unsigned high = (unsigned char)*v++ - 128;
                    assert((unsigned char)*v >= 128);
                    unsigned id = high * 128 + (unsigned char)*v - 128;
                    assert(label_rows(id));
                    assert(!tiles[l][id % LABEL_TILE_CAP] || tiles[l][id % LABEL_TILE_CAP] == id + 1);
                    tiles[l][id % LABEL_TILE_CAP] = id + 1;
                } else
                    assert(*v >= 32 && *v <= 126);
        }
    }
    printf("PASS %d localized labels across %d languages and invalid-language fallback\n",
           LABEL_COUNT, LANGUAGES);
}
