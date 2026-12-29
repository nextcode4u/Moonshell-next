#include "../source/sleep_timer.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    SleepTimer timer = {0};
    const uint64_t start = UINT32_MAX - 100;
    const unsigned hz = 523655;
    const unsigned minutes[] = {5, 15, 30, 60, 90, 0};
    for (int i = 0; i < 6; i++) {
        sleep_cycle(&timer, start);
        assert(sleep_minutes(&timer) == minutes[i]);
        const uint64_t end = start + (uint64_t)minutes[i] * 60 * hz;
        assert(!sleep_remaining(&timer, end, hz));
        if (minutes[i]) {
            assert(sleep_remaining(&timer, end - 1, hz) == 1);
            assert(sleep_remaining(&timer, start, hz) == minutes[i] * 60);
        }
    }
    uint64_t since = start;
    assert(!browser_expired(&since, start + 100, hz, 0, false));
    assert(!browser_expired(&since, start + 100 + hz * 5, hz, 5, true));
    assert(!browser_expired(&since, start + 99 + hz * 10, hz, 5, false));
    assert(browser_expired(&since, start + 100 + hz * 10, hz, 5, false));
    assert(browser_expired(&since, since + 86400ULL * hz, hz, 86400, false));
    since = start;
    assert(browser_idle(&since, start + 5*hz-1, hz, 0, 5, false) == IDLE_NONE);
    assert(browser_idle(&since, start + 5*hz, hz, 0, 5, false) == IDLE_CLOCK);
    assert(browser_idle(&since, start + 5*hz, hz, 10, 5, false) == IDLE_CLOCK);
    assert(since == start);
    assert(browser_idle(&since, start + 10*hz, hz, 10, 5, false) == IDLE_POWER_OFF);
    assert(browser_idle(&since, start + 10*hz, hz, 10, 10, false) == IDLE_POWER_OFF);
    assert(browser_idle(&since, start + 10*hz, hz, 10, 5, true) == IDLE_NONE);
    assert(since == start + 10*hz);
    assert(browser_idle(&since, since + 90*hz, hz, 0, 0, false) == IDLE_NONE);
    puts("PASS clock and browser shutdown deadlines, including simultaneous expiry");
    puts("PASS playback timer, including off, expiry and 32-bit rollover");
}
