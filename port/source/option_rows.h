#pragma once
#include "settings.h"
#include "labels.h"

typedef struct {
    const Label *items;
    int count;
} OptionPage;

OptionPage option_page(bool compact, int tab);
void option_change(Preferences *p, Label id, bool reverse);
const char *option_value(Preferences *p, Label id, char text[12], int *check);

enum { OPTION_ROWS = 4, OPTION_TOP = 88, OPTION_PITCH = 20 };
int option_tab_hit(int x, int y);
int option_row_hit(int y, int first, int count);
