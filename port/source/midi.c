#include "plugins.h"
#include "midi.h"
#include <sys/stat.h>
#define TSF_IMPLEMENTATION
#define TML_IMPLEMENTATION
#include "../tsf/tsf.h"
#include "../tsf/tml.h"

#ifndef BANK_PATH
#define BANK_PATH "/moonshell-next/bank.sf2"
#endif
static tsf *bank;
static tml_message *events, *cursor;
static unsigned elapsed, end;

void midi_close(void)
{
    if (bank)
        tsf_close(bank);
    if (events)
        tml_free(events);
    events = cursor = NULL;
    bank = NULL;
    elapsed = end = 0;
}

static void controls(const tml_message *m)
{
    switch (m->type) {
    case TML_PROGRAM_CHANGE:
        tsf_channel_set_presetnumber(bank, m->channel, m->program, m->channel == 9);
        break;
    case TML_CONTROL_CHANGE:
        tsf_channel_midi_control(bank, m->channel, m->control, m->control_value);
        break;
    case TML_PITCH_BEND:
        tsf_channel_set_pitchwheel(bank, m->channel, m->pitch_bend);
        break;
    }
}

bool midi_seek(unsigned seconds)
{
    if (!bank || seconds >= midi_length())
        return false;
    tsf_reset(bank);
    for (int c = 0; c < 16; c++) {
        if (!tsf_channel_set_presetindex(bank, c, 0))
            return false;
        tsf_channel_set_presetnumber(bank, c, 0, c == 9);
    }
    elapsed = seconds * MIDI_RATE;
    cursor = events;
    while (cursor && cursor->time < seconds * 1000) {
        controls(cursor);
        cursor = cursor->next;
    }
    return true;
}

const char *midi_open(const char *path, bool dsi)
{
    midi_close();
    struct stat st;
    if (stat(BANK_PATH, &st))
        return "Add moonshell-next/bank.sf2";
    if (st.st_size < 12 || st.st_size > (dsi ? 4096 : 768) * 1024)
        return "SoundFont outside size limit";
    if (stat(path, &st) || st.st_size < 14 || st.st_size > (dsi ? 256 : 64) * 1024)
        return "MIDI outside size limit";
    events = tml_load_filename(path);
    if (!events)
        return "Invalid MIDI";
    for (tml_message *m = events; m; m = m->next) {
        if (m->time > 3600000) {
            midi_close();
            return "MIDI exceeds one hour";
        }
        end = m->time * (MIDI_RATE / 1000) + MIDI_RATE;
    }
    bank = tsf_load_filename(BANK_PATH);
    unsigned cap = dsi ? 12 : 6;
    if (!bank || !tsf_set_max_voices(bank, plugins.midi_voices < cap ? plugins.midi_voices : cap)) {
        midi_close();
        return "Cannot load SoundFont";
    }
    tsf_set_output(bank, TSF_MONO, MIDI_RATE, -6);
    if (plugins.midi_volume && plugins.midi_volume != 100)
        tsf_set_volume(bank, plugins.midi_volume * 0.005011872f); // Preserve -6 dB headroom.
    if (!midi_seek(0)) {
        midi_close();
        return "No MIDI preset";
    }
    return NULL;
}

unsigned midi_length(void) { return (end + MIDI_RATE - 1) / MIDI_RATE; }

unsigned midi_read(int16_t *dst, unsigned frames)
{
    if (!bank || elapsed >= end)
        return 0;
    if (frames > end - elapsed)
        frames = end - elapsed;
    for (unsigned done = 0; done < frames;) {
        while (cursor && cursor->time * (MIDI_RATE / 1000) <= elapsed) {
            tml_message *m = cursor;
            if (m->type == TML_NOTE_ON && m->velocity)
                tsf_channel_note_on(bank, m->channel, m->key, m->velocity / 127.0f);
            else if (m->type == TML_NOTE_OFF || m->type == TML_NOTE_ON)
                tsf_channel_note_off(bank, m->channel, m->key);
            else
                controls(m);
            cursor = m->next;
        }
        unsigned n = frames - done;
        if (cursor && n > cursor->time * (MIDI_RATE / 1000) - elapsed)
            n = cursor->time * (MIDI_RATE / 1000) - elapsed;
        tsf_render_short(bank, dst + done, n, 0);
        done += n;
        elapsed += n;
    }
    for (unsigned i = frames; i; i--)
        dst[2 * i - 1] = dst[2 * i - 2] = plugins.midi_volume ? dst[i - 1] : 0;
    return frames;
}
