#pragma once
#include <stdbool.h>
bool movie_open(const char *path);
bool movie_update(unsigned milliseconds);
void movie_close(void);
bool movie_seek(int seconds);
void movie_vblank(void);
bool movie_catching_up(void);
