#pragma once
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    bool mp4, three_gp, interpolate, surround, hq;
    unsigned background, voices, channels, frequency, spc_seconds;
    unsigned repeat_delay, repeat_rate, game_seconds, hes_tracks, midi_voices, midi_volume;
    bool children, folder_player, player_choice, edit_text, slow_disk, manual_order, expansion, internal_ipk;
    char startup_buttons[13];
    bool legacy_buttons, invalid_buttons;
    unsigned gme_reverb, gme_filter, idle_seconds;
    unsigned midi_tone, midi_drum;
    bool midi_info, midi_events;
    bool cache_wall, car_supply;
    bool swap_browser, full_draw, debug_log, accurate_flac;
    bool disk_verbose, disk_skip_half, disk_auto, disk_off;
    bool nsf_multi, gbs_multi, ay_multi, kss_multi;
} PluginOptions;
unsigned plugin_tracks(const char *extension, unsigned count);
extern PluginOptions plugins;
void plugins_read(FILE *f);
void plugins_load(void);
bool plugin_extension(const char *ext);
