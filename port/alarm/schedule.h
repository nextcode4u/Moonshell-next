#pragma once
#include <time.h>
static inline time_t alarm_next(time_t now, int minutes)
{
    struct tm *local = localtime(&now);
    if (!local || minutes < 0 || minutes >= 1440)
        return (time_t)-1;
    struct tm target = *local;
    if (minutes <= target.tm_hour * 60 + target.tm_min)
        target.tm_mday++;
    target.tm_hour = minutes / 60;
    target.tm_min = minutes % 60;
    target.tm_sec = 0;
    target.tm_isdst = -1;
    return mktime(&target);
}
