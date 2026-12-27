#include "../source/ui_locale.h"
#include <string.h>
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

enum { RATE = 16000, CAPACITY = RATE * 2 * 30 };
static unsigned char mic[4096] __attribute__((aligned(32)));
static unsigned char *samples;
static volatile unsigned used;
static volatile bool recording;

static void capture(void *data, int bytes)
{
    if (!recording || bytes <= 0 || bytes > (int)sizeof(mic) / 2)
        return;
    unsigned pos = used, n = bytes;
    if (n > CAPACITY - pos)
        n = CAPACITY - pos;
    if (n) {
        memcpy(samples + pos, memUncached(data), n);
        used = pos + n;
    }
}

static bool save_clip(char *path)
{
    const uint32_t header[] = {0x46464952, 36 + used, 0x45564157, 0x20746d66, 16,  0x10001,
                               RATE,       RATE * 2,  0x100002,   0x61746164, used};
    if (mkdir("/Recordings", 0777) && errno != EEXIST)
        return false;
    for (int i = 1; i <= 9999; i++) {
        snprintf(path, 48, "/Recordings/Voice%04d.wav", i);
        // Some FAT backends ignore O_EXCL. Check independently before creating.
        struct stat previous;
        if (!stat(path, &previous))
            continue;
        if (errno != ENOENT)
            return false;
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            return false;
        }
        bool ok = write(fd, header, sizeof(header)) == (ssize_t)sizeof(header) &&
                  write(fd, samples, used) == (ssize_t)used;
        if (fsync(fd) && errno != ENOSYS)
            ok = false;
        if (close(fd))
            ok = false;
        struct stat saved;
        if (stat(path, &saved) || saved.st_size != (off_t)(sizeof(header) + used))
            ok = false;
        if (!ok)
            remove(path);
        return ok;
    }
    return false;
}

static void stop(void)
{
    recording = false;
    soundMicOff();
}

int main(void)
{
    consoleDemoInit()->PrintChar = label_character;
    bool mounted = fatInitDefault();
    if (mounted)
        settings_load();
    printf(" MoonShell-next\n %s\n\n", ui(UI_VOICE));
    if (!mounted || !(samples = malloc(CAPACITY))) {
        if (!mounted)
            printf(" %s: %s", ui(UI_STORAGE), ui(UI_FAILED));
        else
            printf(" %s", ui(UI_MEMORY));
        printf("\n START %s", ui(UI_EXIT));
        for (;;) {
            swiWaitForVBlank();
            scanKeys();
            if (keysDown() & KEY_START)
                return 1;
        }
    }
    soundEnable();
    int channel = -1;
    unsigned remaining = 0;
    const char *message = ui(UI_READY);
    char path[48];
    unsigned last = ~0u;
    for (;;) {
        swiWaitForVBlank();
        scanKeys();
        unsigned k = keysDown();
        // A preview never changes the captured clip. Stop it before saving,
        // discarding or allowing the microphone to reuse the sample buffer.
        bool playing = channel >= 0;
        if (playing && ((k & (KEY_X | KEY_A | KEY_B | KEY_START)) || !--remaining)) {
            soundKill(channel);
            channel = -1;
            message = ui(UI_STOPPED);
            last = ~0u;
        }
        if ((k & KEY_START) && !used && !recording)
            break;
        if (recording && ((k & (KEY_A | KEY_B | KEY_START)) || used >= CAPACITY)) {
            stop();
            last = ~0u;
            message = used ? ui(UI_STOPPED) : ui(UI_MIC);
        } else if (!recording && used) {
            if (k & KEY_A) {
                if (save_clip(path)) {
                    message = path;
                    used = 0;
                } else
                    message = ui(UI_FAILED);
            } else if (k & KEY_B) {
                used = 0;
                message = ui(UI_BACK_OUT);
            } else if ((k & KEY_X) && !playing && used >= 4) {
                unsigned bytes = used & ~3u;
                DC_FlushRange(samples, bytes);
                channel = soundPlaySample(samples, SoundFormat_16Bit, bytes, RATE, 96, 64, false, 0);
                remaining = (bytes * 60 + 2 * RATE - 1) / (2 * RATE);
                message = ui(channel < 0 ? UI_FAILED : UI_LISTEN);
            }
        } else if (!recording && (k & KEY_A)) {
            DC_FlushRange(mic, sizeof(mic));
            recording = true;
            if (!soundMicRecord(mic, sizeof(mic), MicFormat_12Bit, RATE, capture)) {
                recording = false;
                message = ui(UI_MIC);
            } else
                message = ui(UI_RECORDING);
        }
        unsigned sec = used / (2 * RATE);
        if (last == sec && !k)
            continue;
        last = sec;
        consoleClear();
        printf(" Moonshell-next\n %s\n\n %s\n\n %u / 30 s\n\n", ui(UI_VOICE), message, sec);
        if (recording)
            printf(" A %s", ui(UI_STOP));
        else if (used)
            printf(" X %s\n A %s WAV\n B %s", ui(channel < 0 ? UI_LISTEN : UI_STOP),
                   ui(UI_SAVE_COPY), ui(UI_DISCARD));
        else
            printf(" A %s\n START %s", ui(UI_RECORD), ui(UI_EXIT));
    }
    free(samples);
    return 0;
}
