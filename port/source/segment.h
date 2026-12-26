#pragma once
#include <stdio.h>
#include <stdint.h>

typedef struct {
    FILE *stream;
    long start, size;
} Segment;

static inline long segment_tell(void *ctx)
{
    Segment *s = ctx;
    long n = ftell(s->stream);
    return n < s->start || n - s->start > s->size ? -1 : n - s->start;
}

static inline int segment_seek(void *ctx, int64_t delta, int origin)
{
    Segment *s = ctx;
    long pos = origin == SEEK_SET   ? 0
               : origin == SEEK_END ? s->size
               : origin == SEEK_CUR ? segment_tell(ctx)
                                    : -1;
    if (pos < 0 || delta < -pos || delta > s->size - pos)
        return -1;
    return fseek(s->stream, s->start + pos + (long)delta, SEEK_SET);
}

static inline size_t segment_read(void *dst, size_t size, size_t count, void *ctx)
{
    Segment *s = ctx;
    long pos = segment_tell(ctx);
    if (pos < 0 || !size)
        return 0;
    size_t left = (s->size - pos) / size;
    return fread(dst, size, count < left ? count : left, s->stream);
}
