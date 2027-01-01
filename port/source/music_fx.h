#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int bass[2], body[2];
    unsigned peak[2];
    int8_t trace[2][116];
} MusicFX;

static inline void music_process(MusicFX *fx, int16_t *pcm, unsigned frames, unsigned preset,
                                 unsigned meter, unsigned hz)
{
    // Two one-pole filters split each channel into bass, voice and treble.
    // Q15 coefficients track changes in output rate. Flat bypasses the filters.
    if (!preset && !meter)
        return;
    int low = 32768u * 1100 / (hz + 1100), high = 32768u * 16000 / (hz + 16000);
    for (unsigned i = 0; i < frames * 2; i++) {
        int s = pcm[i], c = i & 1;
        if (preset) {
            fx->bass[c] += ((s - fx->bass[c]) * low) >> 15;
            fx->body[c] += ((s - fx->body[c]) * high) >> 15;
            int band = preset == 1   ? fx->bass[c]
                       : preset == 2 ? s - fx->body[c]
                                     : fx->body[c] - fx->bass[c];
            s = (s * 3 + band * 2) / 4;
            s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
            pcm[i] = s;
        }
        unsigned a = s < 0 ? -s : s;
        if (meter && a > fx->peak[c])
            fx->peak[c] = a;
    }
    if (meter == 2 && frames) {
        // 116 stereo points, sampled from just the current audio block.
        for (unsigned c = 0; c < 2; c++) {
            for (unsigned x = 0; x < 116; x++) {
                int value = pcm[2 * (x * frames / 116) + c];
                fx->trace[c][x] = value < -10240 ? -5 : value > 10240 ? 5 : value / 2048;
            }
        }
    }
}

enum { AHEAD_FRAMES = 4096 };
typedef struct {
    unsigned head, used;
    int16_t data[AHEAD_FRAMES * 2];
} Ahead;
typedef unsigned (*DecodePCM)(int16_t *, unsigned);

static inline void ahead_fill(Ahead *r, DecodePCM read)
{
    unsigned tail = (r->head + r->used) % AHEAD_FRAMES;
    unsigned n = AHEAD_FRAMES - r->used;
    if (n > AHEAD_FRAMES - tail)
        n = AHEAD_FRAMES - tail;
    if (n > 1152)
        n = 1152;
    if (n)
        r->used += read(r->data + 2 * tail, n);
}
static inline unsigned ahead_read(Ahead *r, int16_t *dst, unsigned n)
{
    unsigned got = n < r->used ? n : r->used;
    for (unsigned i = 0; i < got; i++) {
        unsigned j = (i + r->head) % AHEAD_FRAMES;
        dst[2 * i] = r->data[2 * j];
        dst[2 * i + 1] = r->data[2 * j + 1];
    }
    r->head = (r->head + got) % AHEAD_FRAMES;
    r->used -= got;
    return got;
}
typedef struct {
    int band[3], balance;
    bool mono, meter;
    unsigned gain;
    unsigned peak[3];
    int bass[2], body[2];
} LiveMix;

// Session-only processing following the classic preset. The default path is bit exact.
static inline void mix_pcm(LiveMix *m, int16_t *p, unsigned frames, unsigned rate)
{
    bool eq = m->band[0] || m->band[1] || m->band[2];
    if (!eq && !m->balance && !m->mono && !m->meter && !m->gain)
        return;
    int low = 32768u * 1100 / (rate + 1100), high = 32768u * 16000 / (rate + 16000);
    for (unsigned i = 0; i < frames; i++, p += 2) {
        int mono = (p[0] + p[1]) / 2;
        for (unsigned c = 0; c < 2; c++) {
            int sample = m->mono ? mono : p[c];
            if (eq || m->meter) {
                m->bass[c] += ((sample - m->bass[c]) * low) >> 15;
                m->body[c] += ((sample - m->body[c]) * high) >> 15;
                int part[] = {m->bass[c], m->body[c] - m->bass[c], sample - m->body[c]};
                int change = 0;
                for (int b = 0; b < 3; b++) {
                    unsigned level = part[b] < 0 ? -part[b] : part[b];
                    if (m->meter && level > m->peak[b])
                        m->peak[b] = level;
                    change += part[b] * m->band[b];
                }
                sample += change / 8;
            }
            if (m->gain)
                sample = sample * (int)m->gain / 1024;
            int attenuation = c ? -m->balance : m->balance;
            if (attenuation > 0)
                sample = sample * (8 - attenuation) / 8;
            p[c] = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
        }
    }
}
