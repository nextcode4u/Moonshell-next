#pragma once
#include <stdio.h>
#include <stdbool.h>
int edit_legacy(FILE *f, char *dst, int limit);
int edit_utf16(FILE *f, bool be, char *dst, int limit);
int edit_normalize(char *buf, int bytes);
int edit_next(const char *buf, int pos, int len);
int edit_previous(const char *buf, int pos);
int edit_move_line(const char *buf, int pos, int length, int step);
int edit_line_start(const char *buf, int pos);
