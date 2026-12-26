#include <fat.h>
#include "../source/ui_locale.h"
#include <nds.h>
#include <stdio.h>
#include "schedule.h"
int main(void)
{
    consoleDemoInit()->PrintChar = label_character;
    if (fatInitDefault())
        settings_load();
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
        printf("\n  MoonShell / %s\n  --------------------------\n", ui(UI_ALARM));
        if (clock)
            printf("\n  %s    %02d:%02d:%02d\n", ui(UI_CLOCK), clock->tm_hour, clock->tm_min,
                   clock->tm_sec);
        struct tm *target = armed ? localtime(&due) : NULL;
        printf("\n  %s  %02d:%02d\n\n", ui(UI_ALARM), target ? target->tm_hour : minutes / 60,
               target ? target->tm_min : minutes % 60);
        if (ringing)
            printf("  %s!\n  A %s 5 min\n  B %s", ui(UI_ALARM), ui(UI_SNOOZE), ui(UI_STOP));
        else if (armed)
            printf("  %s  %02d/%02d\n  B %s", ui(UI_ON), target ? target->tm_mon + 1 : 0,
                   target ? target->tm_mday : 0, ui(UI_BACK_OUT));
        else
            printf("  < > %s\n  ^ v %s\n  A %s", ui(UI_HOURS), ui(UI_MINUTES), ui(UI_ARM));
        printf("\n\n  %s\n  START %s", ui(UI_LID), ui(UI_EXIT));
    }
    if (channel >= 0)
        soundKill(channel);
    return 0;
}
