#include <nds.h>
#include <stdio.h>
#include "schedule.h"
int main(void)
{
    consoleDemoInit();
    soundEnable();
    keysSetRepeat(20, 4);
    int minutes = 420, channel = -1;
    time_t due = 0, last = 0;
    bool armed = false, ringing = false;
    for (;;) {
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown() | (keysDownRepeat() & (KEY_UP | KEY_DOWN | KEY_RIGHT | KEY_LEFT));
        time_t now = time(NULL);
        if (k & KEY_START)
            break;
        if (!k && last == now)
            continue;
        last = now;
        if (armed && now >= due)
            ringing = true;
        if (k & KEY_B)
            armed = ringing = false;
        else if (ringing && (k & KEY_A)) {
            due = now + 300;
            ringing = false;
        } else if (!armed) {
            if (k & KEY_RIGHT)
                minutes += 60;
            if (k & KEY_LEFT)
                minutes -= 60;
            if (k & KEY_UP)
                minutes++;
            if (k & KEY_DOWN)
                minutes--;
            minutes = (minutes + 1440) % 1440;
            if (k & KEY_A) {
                due = alarm_next(now, minutes);
                armed = due > now;
            }
        }
        if (channel >= 0) {
            soundKill(channel);
            channel = -1;
        }
        if (ringing && !((now - due) % 2))
            channel = soundPlayPSG(DutyCycle_50, 880, 28, 64);
        struct tm *clock = localtime(&now);
        consoleClear();
        printf("\n  MoonShell / Morning timer\n  --------------------------\n");
        if (clock)
            printf("\n  Now    %02d:%02d:%02d\n", clock->tm_hour, clock->tm_min, clock->tm_sec);
        struct tm *target = armed ? localtime(&due) : NULL;
        printf("\n  Alarm  %02d:%02d\n\n", target ? target->tm_hour : minutes / 60,
               target ? target->tm_min : minutes % 60);
        if (ringing)
            printf("  Wake up!\n  A Snooze 5 min   B Stop");
        else if (armed)
            printf("  Armed for %02d/%02d\n  B Cancel", target ? target->tm_mon + 1 : 0,
                   target ? target->tm_mday : 0);
        else
            printf("  Left/Right  Hour\n  Up/Down     Minute\n  A Arm");
        printf("\n\n  Keep lid open and power on.\n  START Exit");
    }
    if (channel >= 0)
        soundKill(channel);
    return 0;
}
