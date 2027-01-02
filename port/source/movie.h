#pragma once
#include "issue.h"
extern MediaIssue movie_issue;
#include <stdbool.h>
#include <stdint.h>
bool movie_open(const char *path);
bool movie_update(unsigned milliseconds);
void movie_close(void);
bool movie_seek(int seconds);
void movie_vblank(void);
bool movie_wait_for_refresh(void);
void movie_footer(uint16_t *panel, bool restore);
