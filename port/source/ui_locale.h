#pragma once
#include "labels.h"
#include "settings.h"
static inline const char *ui(Label id) { return translated(prefs.language, id); }
