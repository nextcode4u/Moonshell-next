#pragma once
enum { LANGUAGES = 8 };
typedef enum {
#define LABEL(key, width, ...) key,
#include "labels.inc"
#undef LABEL
    LABEL_COUNT
} Label;
const char *translated(unsigned language, Label key);
