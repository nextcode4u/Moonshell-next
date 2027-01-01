#pragma once
#include "launch.h"
enum { MAX_CHAPTERS = 128 };
typedef struct {
    unsigned second;
    char title[64];
} Chapter;
typedef struct {
    unsigned count;
    Chapter list[MAX_CHAPTERS];
} Chapters;
bool chapters_load(Chapters *c, const char *path, unsigned duration);
unsigned chapter_at(const Chapters *c, unsigned second);
