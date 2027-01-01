#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "art.h"
bool aac_file(const char *ext);
bool aac_open(FILE *file, unsigned *rate);
void aac_close(void);
unsigned aac_read(int16_t *dest, unsigned count, bool *error);
unsigned aac_length(void);
bool aac_seek(unsigned seconds);
void aac_metadata(TrackInfo *out);
typedef struct {
    unsigned number, width, height, offset, bytes;
} JpegSample;
bool aac_picture(unsigned ms, JpegSample *out);
