#pragma once
#include <stdbool.h>
#include <stdint.h>
#define MIDI_RATE 16000
const char *midi_open(const char *path, bool dsi);
void midi_close(void);
unsigned midi_read(int16_t *dst, unsigned frames);
bool midi_seek(unsigned seconds);
unsigned midi_length(void);
bool midi_status(char info[32], char event[32]);
