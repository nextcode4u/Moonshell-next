#pragma once
#include <stdbool.h>
void discover_apps(void);
const char *handler_for(const char *file);
const char *accessory(unsigned index);
bool publish_ext0(const char *application, const char *media);
