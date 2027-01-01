#pragma once
#include <stdbool.h>

// A single timed text sidecar lives as long as the playing track.
bool captions_open(const char *song);
void captions_close(void);
int captions_at(unsigned ms);
const char *caption_line(int index);
int captions_adjust(int delta);
