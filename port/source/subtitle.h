#pragma once
#include <stdbool.h>
#include <stdint.h>
bool subtitle_open(const char *name);
void subtitle_close(void);
bool subtitle_update(int64_t ms);
const char *subtitle_text(void);
