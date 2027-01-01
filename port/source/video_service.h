#pragma once
#include <stdbool.h>

// Call after consuming a picture. Matroska reuses packet storage for audio.
#ifdef MOONSHELL_NEXT
bool movie_service(void);
#else
static inline bool movie_service(void) { return true; }
#endif
