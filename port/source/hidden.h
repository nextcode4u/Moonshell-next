#pragma once
#include <stdbool.h>
#include <stdio.h>

void hidden_read(FILE *f);
void hidden_load(void);
void hidden_folder(const char *cwd);
bool hidden_child(const char *name);
