#include <nds.h>
#include <nds/system_counter.h>
#include <stdio.h>
#include "performance.h"

StreamStats timing;
static unsigned smallest = ~0u;

void heap_sample(void)
{
    uintptr_t end = (uintptr_t)getHeapEnd(), limit = (uintptr_t)getHeapLimit();
    unsigned room = limit > end ? limit - end : 0;
    if (room < smallest)
        smallest = room;
}

static unsigned milliseconds(uint64_t ticks) { return ticks * 1000 / (BUS_CLOCK / 64); }

void performance_view(void)
{
    heap_sample();
    consoleClear();
    printf(" Playback checks\n ------------------------------\n\n");
    printf(" Mode: %s\n Heap growth left (min)\n %u KiB\n\n", isDSiMode() ? "DSi" : "DS",
           smallest / 1024);
    if (timing.count) {
        printf(" Last stream\n Buffer: %u ms\n Longest service gap: %u ms\n Late gaps: %u / %u\n\n",
               milliseconds(timing.budget), milliseconds(timing.longest), timing.late,
               timing.count);
        printf(" Late gaps can mean skips.\n Retest without lid changes.\n");
    } else
        printf(" Play audio or a video first.\n");
    if (timing.pictures)
        printf("\n DPG frames: %u\n Skipped draws: %u\n Peak lag: %u frames\n", timing.pictures,
               timing.skipped, timing.max_lag);
    printf("\n B Back");
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & (KEY_B | KEY_START)));
}
