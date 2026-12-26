#include "labels.h"

static const char *const labels[LABEL_COUNT][LANGUAGES] = {
#define LABEL(key, width, ...) [key] = {__VA_ARGS__},
#include "labels.inc"
#undef LABEL
};

const char *translated(unsigned language, Label key)
{
    if ((unsigned)key >= LABEL_COUNT)
        return "";
    const char *text = language < LANGUAGES ? labels[key][language] : 0;
    return text && *text ? text : labels[key][0];
}
