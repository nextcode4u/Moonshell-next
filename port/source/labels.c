#include "labels.h"

#include "label_tiles.inc"
static const char *const labels[LABEL_COUNT][8] = {
#define LABEL(key, width, ...) [key] = {__VA_ARGS__},
#include "labels.inc"
#undef LABEL
};

const char *translated(unsigned language, Label key)
{
    if ((unsigned)key >= LABEL_COUNT)
        return "";
    const char *text = language < 8           ? labels[key][language]
                       : language < LANGUAGES ? extra[language - 8][key]
                                              : 0;
    return text && *text ? text : labels[key][0];
}

unsigned label_cells(const char *text)
{
    unsigned n = 0;
    while (*text) {
        if ((unsigned char)*text >= 128 && text[1])
            text++;
        text++;
        n++;
    }
    return n;
}
const unsigned char *label_rows(unsigned id)
{
    return id < sizeof glyph_rows / sizeof *glyph_rows ? glyph_rows[id] : 0;
}
