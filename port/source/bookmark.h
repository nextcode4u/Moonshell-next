#pragma once
#include <stdbool.h>
bool bookmark_save(const char *name);
bool bookmark_load(const char *name);
bool bookmark_store(const char *name, unsigned slot);
bool bookmark_fetch(const char *name, unsigned slot, unsigned *preview);
