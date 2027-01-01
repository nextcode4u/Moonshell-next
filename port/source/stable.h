#pragma once
#include "settings.h"
#include "launch.h"

// Borrow the last folder and selection only while opening a stock installation.
typedef struct {
    char folder[MEDIA_PATH], selection[MEDIA_PATH];
} StableLocation;

bool stable_read(FILE *state, FILE *language, Preferences *prefs, StableLocation *location);
bool stable_load(Preferences *prefs, StableLocation *location);
