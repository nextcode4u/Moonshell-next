#include "ui_locale.h"
#include <nds.h>
#include <nds/system_counter.h>
#include <stdio.h>
#include "performance.h"

StreamStats timing;
static unsigned smallest = ~0u, stack_high, folder_ms, files, chunks;
extern unsigned char __sp_usr[];

// ARM9 main-thread checkpoints only. No writes into the SDK stack guard.
void stack_sample(void)
{
    uintptr_t current;
    __asm__ volatile("mov %0, sp" : "=r"(current));
    uintptr_t base = (uintptr_t)__sp_usr;
    if (current <= base && base - current < 128 * 1024 && base - current > stack_high)
        stack_high = base - current;
}
void folder_profile(uint64_t start, unsigned entries, unsigned blocks)
{
    uint64_t elapsed = systemCounterGetTicks() - start;
    folder_ms = (unsigned)(elapsed * 1000 / (BUS_CLOCK / 64));
    files = entries;
    chunks = blocks;
    heap_sample();
}

void heap_sample(void)
{
    stack_sample();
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
    printf(" %s   %s\n ------------------------------\n\n", ui(UI_CHECKS),
           isDSiMode() ? "DSi" : "DS");
    printf(" %s\n %u KiB\n\n", ui(UI_ROOM), smallest / 1024);
    if (timing.count) {
        printf(" %s   %u ms\n %s   %u ms\n %s   %u/%u\n\n", ui(UI_BUFFER),
               milliseconds(timing.budget), ui(UI_GAP), milliseconds(timing.longest), ui(UI_LATE),
               timing.late, timing.count);
        printf(" %s\n", ui(UI_CHECK_LATE));
    } else
        printf(" %s\n", ui(UI_FIRST));
    if (timing.pictures)
        printf("\n DPG %s %u\n %s %u\n %s %u\n", ui(UI_FRAMES), timing.pictures, ui(UI_DROPS),
               timing.skipped, ui(UI_LAG), timing.max_lag);
    printf("\n ARM9 SP* %u B\n VRAM A+C 256 KiB\n %s %u / %u ms\n RAM %u x 4 KiB\n", stack_high,
           ui(UI_FILES), files, folder_ms, chunks);
    printf(" B %s", ui(UI_BACK));
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & (KEY_B | KEY_START)));
}
