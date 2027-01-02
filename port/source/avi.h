#pragma once
#include "issue.h"
extern MediaIssue avi_issue;
#include "launch.h"
bool avi_read_at(FILE *f, unsigned at, void *buf, unsigned size);
bool avi_open(FILE *f);
void avi_close(void);
unsigned avi_rate(void);
unsigned avi_length(void);
unsigned avi_read(FILE *f, int16_t *dst, unsigned count);
bool avi_seek(FILE *f, unsigned sample);
bool avi_draw(FILE *f, unsigned ms, uint16_t *dst, unsigned *pictures, unsigned *dropped);
bool jpeg_frame420(const uint8_t *src, unsigned bytes, uint16_t *dst, int w, int h);
bool mjpeg_draw(FILE *f, unsigned offset, unsigned n, unsigned width, unsigned height,
                uint16_t *dst, unsigned *pictures);

bool avi_mp3(void);
unsigned avi_bytes(FILE *f, uint8_t *dst, unsigned n);
