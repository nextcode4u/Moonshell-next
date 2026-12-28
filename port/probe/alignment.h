#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { ALIGN_MISSING, ALIGN_ERROR, ALIGN_WORD, ALIGN_BOTH } Alignment;
typedef int (*PatternRead)(const char *path, uint8_t *dst);
Alignment alignment_test(const char *path, bool skip_half, PatternRead read_pattern);
Alignment alignment_probe(bool skip_half);
