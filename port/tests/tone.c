#include "../alarm/tone.h"
#include <assert.h>
#include <stdlib.h>

static FILE *clip(unsigned frames, int level)
{
    FILE *f = tmpfile();
    unsigned bytes = frames * 4;
    uint32_t header[] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x20001,
                         16000, 64000, 0x100004, 0x61746164, bytes};
    assert(f && fwrite(header, sizeof header, 1, f) == 1);
    for (unsigned i = 0; i < frames; i++) {
        int16_t pair[] = {i & 1 ? level : -level, 0};
        assert(fwrite(pair, sizeof pair, 1, f) == 1);
    }
    return f;
}

int main(void)
{
    FILE *f = clip(16001, 2048);
    AlarmTone t = alarm_load(f);
    assert(t.samples && t.rate == 16000 && t.bytes == 32000);
    for (int i = 0; i < 16000; i++)
        assert(t.samples[i] == ((i & 1) ? 1024 : -1024));
    free(t.samples);
    fclose(f);
    f = clip(16000, 0);
    assert(!alarm_load(f).samples);
    fclose(f);
    f = clip(1599, 2048);
    assert(!alarm_load(f).samples);
    fclose(f);
    f = clip(480001, 2048);
    assert(!alarm_load(f).samples);
    fclose(f);
    assert(!alarm_load(NULL).samples);
    puts("PASS alarm mono mix, word alignment, duration limits and silent fallback");
}
