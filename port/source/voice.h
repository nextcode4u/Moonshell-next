#pragma once
#include <stdint.h>
#include <stdbool.h>
bool note_record(void);
unsigned note_save(void);
bool note_open(unsigned id);
unsigned note_pcm(int16_t *dst, unsigned count, unsigned rate);
void note_close(void);
bool note_ready(void);
