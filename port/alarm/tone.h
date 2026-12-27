#pragma once
#include <stdint.h>
#include <stdio.h>

typedef struct {
    int16_t *samples;
    unsigned bytes, rate;
} AlarmTone;

AlarmTone alarm_load(FILE *file);
