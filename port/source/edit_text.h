#pragma once
#include <stdbool.h>
int edit_normalize(char *buf, int bytes);
int edit_next(const char *buf, int pos, int len);
int edit_previous(const char *buf, int pos);
int edit_move_line(const char *buf, int pos, int length, int step);
int edit_line_start(const char *buf, int pos);
