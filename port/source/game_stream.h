#pragma once
#include "launch.h"
// On success a gzip input is replaced by a caller-owned plain VGM buffer.
bool game_stream(void **data, long *length, unsigned limit);
