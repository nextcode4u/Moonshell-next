#pragma once
#include <stdint.h>
#define ASF_CODEC_ID_WMAV1 0x160
#define ASF_CODEC_ID_WMAV2 0x161
typedef struct {
    unsigned codec_id, channels, rate, bitrate, blockalign, datalen;
    uint8_t data[10];
} asf_waveformatex_t;
