#include "../source/midi.h"
#include "../source/midi_state.h"
#include <assert.h>
#include <stdio.h>
#include "../source/plugins.h"
#include "../source/midi_fx.h"
int main(void)
{
    MidiRoom room = {0};
    assert(midi_send(&room, 0, 64, 48) == 2048 && midi_send(&room, 9, 64, 48) == 1536);
    room.send[1] = 127;
    assert(midi_send(&room, 1, 127, 0) == 32258 && !midi_send(&room, 16, 127, 127));
    assert(midi_mix(&room, 20000, 16000) == 20000);
    for (int i = 1; i < 709; i++)
        assert(!midi_mix(&room, 0, 0));
    assert(midi_mix(&room, 0, 0) == 8000);
    assert(midi_clip(70000) == 32767 && midi_clip(-70000) == -32768);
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
    char info[32], event[32];
    assert(!midi_status(info, event));
    plugins.midi_info = plugins.midi_events = true;
    plugins.midi_tone = 64;
    plugins.midi_drum = 48;
    assert(!midi_open("empty.mid", true));
    assert(midi_read(out, 512) == 512 && midi_status(info, event));
    assert(strstr(info, "120 BPM") && strstr(event, "CH 1"));
    assert(midi_seek(0) && midi_status(info, event) && !event[0]);
    midi_close();
    assert(!remove("bank.sf2"));
    assert(midi_open("empty.mid", true));
    midi_close();
    puts("PASS silent MIDI event timing, seeking and missing bank");
}
