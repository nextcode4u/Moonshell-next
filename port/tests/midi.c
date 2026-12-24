#include "../source/midi.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    int16_t out[1024];
    assert(!midi_open("empty.mid", false));
    assert(midi_length() == 11);
    assert(midi_read(out, 512) == 512);
    for (int i = 0; i < 1024; i++)
        assert(!out[i]);
    assert(midi_seek(10));
    assert(midi_read(out, 512) == 512);
    assert(!midi_seek(12));
    midi_close();
    assert(!remove("bank.sf2"));
    assert(midi_open("empty.mid", true));
    midi_close();
    puts("PASS silent MIDI event timing, seeking and missing bank");
}
