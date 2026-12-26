#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define ROCKBOX_LITTLE_ENDIAN 1
#define CONFIG_CPU (-1)
#define DEBUGF(...) ((void)0)
#define ICODE_ATTR
#define ICODE_ATTR_TREMOR_MDCT
#define ICONST_ATTR
#define IBSS_ATTR
#define IDATA_ATTR
#define MEM_ALIGN_ATTR __attribute__((aligned(4)))
#define NO_PROF_ATTR
#define LIKELY(x) __builtin_expect(!!(x), 1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)
#define swap16 __builtin_bswap16
#define swap32 __builtin_bswap32
static inline int av_log2(unsigned x) { return x ? 31 - __builtin_clz(x) : 0; }
