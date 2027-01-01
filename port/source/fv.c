// FVDS container, independent bounded video and sound cursors on the same card.
// File offsets and frame words are little endian on DS and host tests.
#include "fv.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
typedef struct {
    uint32_t frame, offset;
} Key;
typedef struct {
    unsigned height, num, den, frames, keys, limit, samples;
    FILE *video;
    unsigned next, record, blocks, used;
    bool failed, reference;
    int16_t pcm[512];
    uint16_t *front, *back;
    uint8_t data[65536];
} Player;
static Player *v;
static bool key(unsigned n, Key *k)
{
    return n < v->keys && !fseek(v->video, 28 + 8 * n, SEEK_SET) && fread(k, 8, 1, v->video) == 1 &&
           k->frame < v->frames && (n ? k->frame > 0 : k->frame == 0) &&
           k->offset >= 28 + v->keys * 8 && k->offset <= v->limit - 4;
}
// Sequential reads avoid a seek per entry on large, fragmented cards.
static bool index_ok(FILE *f, Key *first)
{
    Key keys[64], prev = {0};
    for (unsigned i = 0; i < v->keys;) {
        unsigned count = v->keys - i;
        if (count > 64)
            count = 64;
        if (fread(keys, sizeof *keys, count, f) != count)
            return false;
        for (unsigned j = 0; j < count; j++, i++) {
            Key k = keys[j];
            if (k.frame >= v->frames || k.offset < 28 + 8 * v->keys || k.offset > v->limit - 8 ||
                (v->limit - k.offset) / 8 < v->frames - k.frame)
                return false;
            if (!i) {
                if (k.frame)
                    return false;
                *first = k;
            } else if (k.frame <= prev.frame || k.offset <= prev.offset ||
                       (k.offset - prev.offset) / 8 < k.frame - prev.frame)
                return false;
            prev = k;
        }
    }
    return true;
}
static bool packet(FILE *f, unsigned *video, unsigned *audio)
{
    uint32_t tag;
    long pos = ftell(f);
    if (pos < 0 || fread(&tag, 4, 1, f) != 1)
        return false;
    *video = tag & 131071;
    *audio = tag >> 17;
    return *video >= 4 && *video <= 65532 && !(*video & 1) && *audio <= 64 &&
           (uint64_t)pos + 4 + *video + 264 * (*audio) <= v->limit;
}
void fv_close(void)
{
    if (!v)
        return;
    free(v->front);
    free(v->back);
    free(v);
    v = NULL;
}
unsigned fv_length(void) { return v ? v->samples : 0; }
bool fv_open(FILE *f)
{
    fv_close();
    uint32_t h[7];
    if (!f || fseek(f, 0, SEEK_END))
        return false;
    long bytes = ftell(f);
    if (bytes < 40 || bytes > INT32_MAX || fseek(f, 0, SEEK_SET) || fread(h, 4, 7, f) != 7 ||
        h[0] != 0x53445646 || (h[1] & 65535) != 256 || !(h[1] >> 16) || h[1] >> 16 > 192 ||
        (h[1] >> 16) & 7 || !h[3] || h[2] < h[3] || h[2] > 1000000 || h[3] > 1000000 ||
        h[2] > h[3] * 60 || h[4] != (FV_RATE | 2u << 16) || !h[6] || h[6] > h[5] ||
        h[5] > (unsigned)bytes / 8 || h[6] > ((unsigned)bytes - 32) / 8)
        return false;
    uint64_t ticks = (uint64_t)h[5] * h[3];
    if (ticks > ((uint64_t)UINT32_MAX * h[2]) / FV_RATE)
        return false;
    v = calloc(1, sizeof *v);
    if (!v)
        return false;
    v->height = h[1] >> 16;
    v->num = h[2];
    v->den = h[3];
    v->frames = h[5];
    v->keys = h[6];
    v->limit = bytes;
    v->samples = ticks * FV_RATE / v->num;
    v->video = f;
    v->used = 256;
    v->front = malloc(512 * v->height);
    v->back = malloc(512 * v->height);
    Key first = {0};
    if (!v->front || !v->back || !index_ok(f, &first) || fseek(f, first.offset, SEEK_SET)) {
        fv_close();
        return false;
    }
    v->record = first.offset;
    return true;
}
static bool channel(const uint8_t *p, int16_t *out)
{
    static const unsigned short step[] = {
        7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,   21,    23,
        25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,   73,    80,
        88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,  253,   279,
        307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,  876,   963,
        1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749, 3024,  3327,
        3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487,
        12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static const int adjust[] = {-3, -3, -2, -1, 2, 4, 6, 8};
    int sample = (int16_t)(p[0] + 256 * p[1]), index = p[2] + 256 * p[3];
    if (index > 88)
        return false;
    for (unsigned i = 0; i < 256; i++) {
        unsigned nibble = (p[4 + i / 2] >> (4 * (i & 1))) & 15;
        int diff = ((2 * (nibble & 7) + 1) * step[index]) >> 3;
        sample += nibble & 8 ? -diff : diff;
        if (sample > 32767)
            sample = 32767;
        if (sample < -32767)
            sample = -32767;
        out[2 * i] = sample;
        index += adjust[nibble & 7];
        if (index < 0)
            index = 0;
        if (index > 88)
            index = 88;
    }
    return true;
}
unsigned fv_audio(FILE *f, int16_t *dst, unsigned count)
{
    unsigned done = 0;
    while (v && !v->failed && done < count) {
        if (v->used == 256) {
            unsigned attempts = 0;
            while (!v->blocks) {
                unsigned video;
                if (v->record >= v->limit)
                    return done;
                if (++attempts > 64 || fseek(f, v->record, SEEK_SET) ||
                    !packet(f, &video, &v->blocks) || fseek(f, video, SEEK_CUR)) {
                    v->failed = true;
                    return done;
                }
                v->record += 4 + video + 264 * v->blocks;
            }
            uint8_t block[264];
            if (fread(block, 1, sizeof block, f) != sizeof block || !channel(block, v->pcm) ||
                !channel(block + 132, v->pcm + 1)) {
                v->failed = true;
                return done;
            }
            v->blocks--;
            v->used = 0;
        }
        unsigned n = 256 - v->used;
        if (n > count - done)
            n = count - done;
        memcpy(dst + 2 * done, v->pcm + 2 * v->used, 4 * n);
        done += n;
        v->used += n;
    }
    return done;
}
bool fv_seek(FILE *audio, unsigned second, unsigned *base)
{
    if (!v || !audio || second >= ((uint64_t)v->frames * v->den + v->num - 1) / v->num)
        return false;
    unsigned target = (uint64_t)second * v->num / v->den, low = 0, high = v->keys;
    Key k;
    while (low + 1 < high) {
        unsigned middle = low + (high - low) / 2;
        if (!key(middle, &k))
            return false;
        if (k.frame <= target)
            low = middle;
        else
            high = middle;
    }
    if (!key(low, &k) || k.frame > target || fseek(v->video, k.offset, SEEK_SET) ||
        fseek(audio, k.offset, SEEK_SET))
        return false;
    v->next = k.frame;
    v->record = k.offset;
    v->blocks = 0;
    v->used = 256;
    v->reference = false;
    v->failed = false;
    *base = (uint64_t)k.frame * v->den * FV_RATE / v->num;
    return true;
}
bool fv_draw(FILE *f, unsigned ms, uint16_t *screen, unsigned *pictures, unsigned *dropped)
{
    if (!v || v->failed || f != v->video)
        return false;
    unsigned target = (uint64_t)ms * v->num / (1000 * v->den);
    if (target >= v->frames)
        target = v->frames - 1;
    if (v->next > target && v->reference)
        return true;
    unsigned bytes, blocks;
    if (!packet(f, &bytes, &blocks) || fread(v->data, 1, bytes, f) != bytes ||
        fseek(f, blocks * 264, SEEK_CUR) ||
        !fv_decode(v->data, bytes, v->height, v->back, v->reference ? v->front : NULL))
        return false;
    uint16_t *tmp = v->front;
    v->front = v->back;
    v->back = tmp;
    if (!v->reference || v->next + 1 >= target || !(v->next % 4))
        memcpy(screen + ((192 - v->height) / 2) * 256, v->front, v->height * 512);
    else
        (*dropped)++;
    v->reference = true;
    v->next++;
    (*pictures)++;
    return true;
}
