#include "../source/voice.h"
#include <assert.h>
#include <stdio.h>
#include <sys/stat.h>
int main(void)
{
    mkdir("notes", 0777);
    FILE *f = fopen("notes/Note0001.wav", "wb");
    assert(f);
    uint32_t h[] = {0x46464952, 40,    0x45564157, 0x20746d66, 16, 0x10001,
                    16000,      32000, 0x100002,   0x61746164, 4};
    fwrite(h, 1, 44, f);
    int16_t src[] = {64, -128}, dst[12];
    fwrite(src, 2, 2, f);
    fclose(f);
    assert(note_open(1));
    assert(note_pcm(dst, 6, 32000) == 4 && dst[1] == 64 && dst[7] == -128);
    assert(!note_ready());
    assert(note_save() == 2);
    note_close();
    assert(note_open(2));
    note_close();
    assert(!note_open(0) && !note_open(3));
    puts("PASS note WAV checks, collisions, mono conversion and memory release");
}
