#pragma once
#include <stdbool.h>

static inline unsigned clock_hour(unsigned hour, bool twelve)
{
    return twelve ? (hour + 11) % 12 + 1 : hour;
}

static inline int calendar_days(int year, int month)
{
    static const unsigned char days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12)
        return 0;
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return days[month - 1] + (month == 2 && leap);
}
// Gregorian months with Sunday as column zero.
static inline int calendar_start(int year, int month)
{
    static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 1 || month > 12 || year < 1 || year > 9999)
        return -1;
    year -= month < 3;
    return (year + year / 4 - year / 100 + year / 400 + offsets[month - 1] + 1) % 7;
}
