#include "../source/performance.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    StreamStats stats = {.budget = 100};
    uint64_t start = UINT32_MAX - 5;
    sample_stream(&stats, start, false);
    sample_stream(&stats, start + 99, false);
    assert(!stats.late && stats.longest == 99);
    sample_stream(&stats, start + 199, false);
    sample_stream(&stats, start + 300, false);
    assert(stats.late == 2 && stats.longest == 101 && stats.count == 3);
    sample_stream(&stats, start + 301, true);
    sample_stream(&stats, start + 1200, false);
    sample_stream(&stats, start + 1201, false);
    assert(stats.count == 4 && stats.longest == 101 && stats.late == 2);
    stats.longest = 74;
    assert(!light_refresh(&stats,false,false));
    assert(light_refresh(&stats,true,false));
    stats.longest++;
    assert(light_refresh(&stats,false,false));
    assert(!light_refresh(&stats,true,true));
    puts("PASS audio service timing, pause exclusion and tick rollover");
}
