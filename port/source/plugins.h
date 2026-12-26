#pragma once
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    bool mp4, three_gp, interpolate, surround, hq;
    unsigned background, voices, channels, frequency, spc_seconds;
} PluginOptions;
extern PluginOptions plugins;
void plugins_read(FILE *f);
void plugins_load(void);
bool plugin_extension(const char *ext);
