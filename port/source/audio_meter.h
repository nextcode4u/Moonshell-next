#pragma once
#include "performance.h"
#ifdef MOONSHELL_NEXT
#include <nds.h>
#include <nds/system_counter.h>
static inline uint64_t meter_now(void) { return systemCounterGetTicks(); }
static inline void meter_peak(unsigned *peak, uint64_t start)
{
    unsigned us = (meter_now() - start) * 1000000 / (BUS_CLOCK / 64);
    if (us > *peak)
        *peak = us;
}
#define METER(field, start) meter_peak(&timing.field, start)
#else
#define meter_now() 0
#define METER(field, start) ((void)(start))
#endif
