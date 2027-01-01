#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

bool opus_identify(FILE *file);
bool opus_track_open(FILE *file, unsigned *rate, unsigned *frames);
void opus_track_close(void);
bool opus_track_seek(unsigned frame);
unsigned opus_track_read(int16_t *out, unsigned count);
bool opus_track_error(void);
bool opus_stage(const char *path, int id);
unsigned opus_continue(FILE **file, unsigned *position, unsigned *length, int *changed,
                       int16_t *dst, unsigned count);
