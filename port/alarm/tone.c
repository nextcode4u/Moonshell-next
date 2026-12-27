#include "tone.h"
#include "../source/wave.h"
#include <stdlib.h>

// Keep the entire alarm in RAM. Never wait for the SD card when the alarm fires.
AlarmTone alarm_load(FILE *file)
{
    Wave wave;
    if (!file || !wave_open(file, &wave) || fseek(file, wave.start, SEEK_SET))
        return (AlarmTone){0};
    unsigned frames = wave.bytes / wave.stride;
    if (frames < wave.rate / 10 || frames > wave.rate * 30 || frames > 512 * 1024)
        return (AlarmTone){0};
    unsigned count = frames & ~1u; // PCM loop lengths are whole words.
    int16_t *mono = malloc(count * sizeof *mono);
    if (!mono)
        return (AlarmTone){0};
    int16_t temp[512];
    int low = 32767, high = -32768;
    for (unsigned at = 0; at < count;) {
        unsigned n = count - at;
        if (n > 256)
            n = 256;
        if (wave_read(file, &wave, at, temp, n) != n) {
            free(mono);
            return (AlarmTone){0};
        }
        for (unsigned i = 0; i < n; i++) {
            int value = (temp[i * 2] + temp[i * 2 + 1]) / 2;
            mono[at++] = value;
            if (low > value)
                low = value;
            if (high < value)
                high = value;
        }
    }
    if (low == high || ferror(file)) {
        free(mono);
        return (AlarmTone){0};
    }
    return (AlarmTone){mono, count * sizeof *mono, wave.rate};
}
