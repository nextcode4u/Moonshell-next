#include "plugins.h"
#include "midi.h"
#include "midi_state.h"
#include "midi_fx.h"
#include <stdio.h>
#include <stdlib.h>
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
static unsigned elapsed, end, event_count, tempo, last_channel, last_type;
static MidiRoom *room;

bool midi_status(char info[32], char event[32])
{
    info[0] = event[0] = 0;
    if (!bank)
        return false;
    if (plugins.midi_info)
        snprintf(info, 32, "MIDI %u BPM %u/%u", 60000000 / tempo,
                 (uint8_t)tsf_active_voice_count(bank), (uint8_t)bank->voiceNum);
    if (plugins.midi_events && event_count) {
        if (last_type == TML_SET_TEMPO)
            snprintf(event, 32, "#%u  Tempo %u", event_count, 60000000 / tempo);
        else
            snprintf(event, 32, "#%u  CH %u  %02X", event_count, last_channel + 1, last_type);
    }
    return *info || *event;
}

static void observe(tml_message *m)
{
    event_count++;
    last_channel = m->channel;
    last_type = m->type;
    if (m->type == TML_SET_TEMPO) {
        int value = tml_get_tempo_value(m);
        if (value > 0)
            tempo = value;
    } else if (room && m->type == TML_CONTROL_CHANGE && (unsigned)m->channel < 16) {
        if (m->control == 91)
            room->send[(unsigned)m->channel] = m->control_value;
        if (m->control == 121)
            room->send[(unsigned)m->channel] = 0;
    }
}

// Render each active voice exactly once. TinySoundFont normally sums all
// voices immediately, which would lose the percussion and channel sends.
static void render(int16_t *dst, unsigned count)
{
    if (!room) {
        tsf_render_short(bank, dst, count, 0);
        return;
    }
    enum { CHUNK = 64 };
    while (count) {
        unsigned n = count > CHUNK ? CHUNK : count;
        int dry[CHUNK] = {0}, wet[CHUNK] = {0};
        for (int v = 0; v < bank->voiceNum; v++) {
            struct tsf_voice *voice = bank->voices + v;
            if (voice->playingPreset == -1)
                continue;
            unsigned send =
                midi_send(room, voice->playingChannel, plugins.midi_tone, plugins.midi_drum);
            float samples[CHUNK] = {0};
            tsf_voice_render(bank, voice, samples, n);
            for (unsigned i = 0; i < n; i++) {
                float value = samples[i];
                int x = value >= 1 ? 32767 : value <= -1 ? -32768 : (int)(value * 32767);
                dry[i] += x;
                wet[i] += x * (int)send / 32768;
            }
        }
        for (unsigned i = 0; i < n; i++)
            *dst++ = midi_mix(room, dry[i], wet[i]);
        count -= n;
    }
}

void midi_close(void)
{
    if (bank)
        tsf_close(bank);
    if (events)
        tml_free(events);
    free(room);
    room = NULL;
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
    if (room)
        memset(room, 0, sizeof *room);
    tempo = 500000;
    event_count = 0;
    for (int c = 0; c < 16; c++) {
        if (!tsf_channel_set_presetindex(bank, c, 0))
            return false;
        tsf_channel_set_presetnumber(bank, c, 0, c == 9);
    }
    elapsed = seconds * MIDI_RATE;
    cursor = events;
    if (!seconds)
        return true;
    MidiState state = {0};
    while (cursor && cursor->time < seconds * 1000) {
        observe(cursor);
        if (cursor->type == TML_NOTE_ON || cursor->type == TML_NOTE_OFF)
            midi_note(&state, cursor->channel, cursor->key,
                      cursor->type == TML_NOTE_OFF ? 0 : cursor->velocity);
        if (cursor->type == TML_CONTROL_CHANGE)
            midi_control(&state, cursor->channel, cursor->control, cursor->control_value);
        controls(cursor);
        cursor = cursor->next;
    }
    // Restart voices at the current program and controller state. Never
    // render the entire preceding track just to move the seek bar.
    for (int ch = 0; ch < 16; ch++)
        for (int key = 0; key < 128; key++) {
            unsigned v = state.notes[ch][key];
            if (!v)
                continue;
            tsf_channel_note_on(bank, ch, key, (v & 127) / 127.0f);
            if (v & 128)
                tsf_channel_note_off(bank, ch, key);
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
    if (plugins.midi_tone || plugins.midi_drum) {
        room = calloc(1, sizeof *room);
        if (!room) {
            midi_close();
            return "Not enough memory";
        }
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
            observe(m);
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
        render(dst + done, n);
        done += n;
        elapsed += n;
    }
    for (unsigned i = frames; i; i--)
        dst[2 * i - 1] = dst[2 * i - 2] = plugins.midi_volume ? dst[i - 1] : 0;
    return frames;
}
