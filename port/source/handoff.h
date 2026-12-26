#pragma once
#include <stdbool.h>
#include <stdio.h>
bool homebrew_header(FILE *f, bool dsi);
const char *handoff(const char *application, const char *media);
void return_target(const char *exe);
