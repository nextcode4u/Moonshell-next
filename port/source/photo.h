#pragma once
#include <stdint.h>
#include <stdio.h>
typedef struct {
    unsigned orientation, offset, bytes;
} Photo;
Photo photo_info(FILE *f);
unsigned photo_index(unsigned orientation, unsigned w, unsigned h, unsigned x, unsigned y);
