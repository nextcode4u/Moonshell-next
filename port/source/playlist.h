#pragma once
#include <stdbool.h>
#include "launch.h"

bool playlist_file(const char *name);
// Read a single local path at a time. 1 = path, 0 = EOF, -1 = I/O error.
int playlist_next(FILE *f, const char *folder, char path[MEDIA_PATH]);
