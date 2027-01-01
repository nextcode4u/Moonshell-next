#pragma once
#include "launch.h"

bool resume_music_store(const char *path, unsigned second);
bool resume_music_read(char path[MEDIA_PATH], unsigned *second);
void resume_music_clear(void);
