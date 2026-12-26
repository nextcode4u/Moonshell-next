#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct {
    uint64_t bytes;
    unsigned files, folders, errors;
    char first_error[1024];
    bool cancelled;
} Report;
typedef bool (*Heartbeat)(const Report *, const char *);
void verify_files(Report *report, const char *root, Heartbeat poll);
