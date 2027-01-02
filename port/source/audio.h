#pragma once
#include <stdbool.h>
bool audio_open(const char *path);
void audio_close(void);
bool audio_update(void);
bool audio_finished(void);
void audio_pause(void);
void audio_seek(int seconds);
void audio_volume(int delta);
unsigned audio_seconds(void);
unsigned audio_length(void);
extern bool paused;
extern unsigned rate, volume;
extern const char *audio_error;
unsigned audio_milliseconds(void);
extern unsigned track, tracks;
bool game_step(int delta);
bool game_extension(const char *ext);
extern unsigned output_side;
int audio_trace(unsigned channel, unsigned x);
unsigned audio_peak(unsigned channel);
void audio_plan(const char *path, int id);
int audio_changed(void);
bool audio_music_open(const char *path, bool start_paused);
unsigned audio_stock_seconds(unsigned offset);

#include "music_fx.h"
extern LiveMix live_mix;
int audio_reserve(void);
