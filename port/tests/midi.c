#include "../source/midi.h"
#include "../source/midi_state.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    MidiState state = {0};
    midi_note(&state, 0, 60, 70);
    midi_note(&state, 1, 60, 80);
    midi_control(&state, 0, 64, 127);
    midi_note(&state, 0, 60, 0);
    assert(state.notes[0][60] == (128 | 70));
    midi_control(&state, 0, 64, 0);
    assert(!state.notes[0][60] && state.notes[1][60] == 80);
    midi_control(&state, 1, 123, 0);
    assert(!state.notes[1][60]);
    midi_note(&state, 15, 127, 127);
    midi_control(&state, 15, 120, 0);
    assert(!state.notes[15][127]);
    midi_note(&state, 16, 128, 128);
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
