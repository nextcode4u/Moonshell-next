#pragma once
#include "settings.h"

enum ScanResult { SCAN_OK, SCAN_CANCELLED, SCAN_FAILED, SCAN_LIMIT };
typedef bool (*ScanProgress)(unsigned checked);
typedef bool (*ScanFile)(const char *path, unsigned bytes);
enum ScanResult music_scan(const char *root, const Preferences *filters, ScanProgress progress,
                           ScanFile visit);
