// Short, explicitly initiated voice notes. Never replace or delete a saved clip.
#include "voice.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef MOONSHELL_NEXT
#include <nds.h>
#endif
#ifndef NOTES
#define NOTES "/Recordings"
#endif
enum { RATE = 16000, CAPACITY = RATE * 2 * 10 };
static int16_t *samples;
static volatile unsigned used;
static unsigned pos, phase;
static volatile bool recording;
#ifdef MOONSHELL_NEXT
static unsigned char mic[4096] __attribute__((aligned(32)));
static void capture(void *data, int bytes)
{
    if (!recording || bytes <= 0 || bytes > (int)sizeof mic / 2)
        return;
    unsigned start = used, n = bytes;
    if (n > CAPACITY - start)
        n = CAPACITY - start;
    if (n) {
        memcpy((char *)samples + start, memUncached(data), n);
        used = start + n;
    }
}
#endif
static void stop(void)
{
#ifdef MOONSHELL_NEXT
    if (recording) {
        recording = false;
        soundMicOff();
    }
#endif
}
void note_close(void)
{
    stop();
    free(samples);
    samples = NULL;
    used = pos = phase = 0;
}
bool note_record(void)
{
    note_close();
#ifdef MOONSHELL_NEXT
    samples = malloc(CAPACITY);
    if (!samples)
        return false;
    DC_FlushRange(mic, sizeof mic);
    recording = true;
    if (soundMicRecord(mic, sizeof mic, MicFormat_12Bit, RATE, capture))
        return true;
    note_close();
#endif
    return false;
}
static void name(char *path, unsigned id) { snprintf(path, 64, NOTES "/Note%04u.wav", id); }
unsigned note_save(void)
{
    stop();
    if (!used || !samples || (mkdir(NOTES, 0777) && errno != EEXIST))
        return 0;
    uint32_t header[] = {0x46464952, 36 + used, 0x45564157, 0x20746d66, 16,  0x10001,
                         RATE,       RATE * 2,  0x100002,   0x61746164, used};
    char path[64];
    struct stat st;
    for (unsigned id = 1; id <= 9999; id++) {
        name(path, id);
        if (!stat(path, &st))
            continue;
        if (errno != ENOENT)
            return 0;
        FILE *f = fopen(path, "wbx");
        if (!f)
            return 0;
        bool ok = fwrite(header, 1, 44, f) == 44 && fwrite(samples, 1, used, f) == used;
        if (fclose(f) || !ok || stat(path, &st) || st.st_size != 44 + used) {
            remove(path);
            return 0;
        }
        return id;
    }
    return 0;
}
bool note_open(unsigned id)
{
    note_close();
    if (!id || id > 9999)
        return false;
    char path[64];
    name(path, id);
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint32_t h[11];
    bool ok = fread(h, 1, 44, f) == 44 && h[0] == 0x46464952 && h[2] == 0x45564157 &&
              h[3] == 0x20746d66 && h[4] == 16 && h[5] == 0x10001 && h[6] == RATE &&
              h[8] == 0x100002 && h[9] == 0x61746164 && h[10] && h[10] <= CAPACITY && !(h[10] & 1);
    if (ok) {
        samples = malloc(h[10]);
        ok = samples && fread(samples, 1, h[10], f) == h[10];
    }
    if (fclose(f) || !ok) {
        note_close();
        return false;
    }
    used = h[10];
    return true;
}
bool note_ready(void) { return !recording && samples && pos < used / 2; }
unsigned note_pcm(int16_t *dst, unsigned count, unsigned rate)
{
    if (!rate || !note_ready())
        return 0;
    unsigned n = 0;
    while (n < count && pos < used / 2) {
        dst[2 * n] = dst[2 * n + 1] = samples[pos];
        n++;
        phase += RATE;
        while (phase >= rate) {
            phase -= rate;
            pos++;
        }
    }
    return n;
}
