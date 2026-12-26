#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define TRACKER_RATE 22050
bool tracker_file(const char *ext);
bool tracker_open(FILE *file, bool dsi);
bool tracker_seek(unsigned seconds);
unsigned tracker_length(void);
unsigned tracker_read(int16_t *dest, unsigned frames, bool *error);
void tracker_close(void);
