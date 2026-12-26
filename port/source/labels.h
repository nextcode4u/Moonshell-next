#pragma once
#include <stdbool.h>
enum { LANGUAGES = 15 };
typedef enum {
#define LABEL(key, width, ...) key,
#include "labels.inc"
#undef LABEL
    LABEL_COUNT
} Label;
const char *translated(unsigned language, Label key);
unsigned label_cells(const char *text);
const unsigned char *label_rows(unsigned id);
bool label_character(void *context, char c);
