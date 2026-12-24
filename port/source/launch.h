#pragma once
#include <stdbool.h>
#include <stdio.h>
#define MEDIA_PATH 1024
bool ext0_read(FILE *f, char path[MEDIA_PATH]);
bool split_media_path(const char *path, char folder[MEDIA_PATH], const char **name);
