#include "../alarm/schedule.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct tm t = {
        .tm_year = 124, .tm_mon = 1, .tm_mday = 28, .tm_hour = 23, .tm_min = 58, .tm_sec = 29};
    time_t now = mktime(&t);
    assert(alarm_next(now, 1439) == now + 31);
    assert(alarm_next(now, 0) == now + 91);
    assert(alarm_next(now, 1438) == now + 86400 - 29);
    assert(alarm_next(now, 1440) == (time_t)-1);
    t.tm_mon = 11;
    t.tm_mday = 31;
    t.tm_min = 59;
    now = mktime(&t);
    assert(alarm_next(now, 0) == now + 31);
    puts("PASS alarm scheduling across leap day, midnight and year boundaries");
}
