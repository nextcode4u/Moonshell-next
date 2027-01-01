#include "flac_pair.h"
#include <limits.h>
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_SIMD
#define DR_FLAC_NO_OGG
#include "../dr_libs/dr_flac.h"
static size_t flac_read(void *f, void *out, size_t count) { return fread(out, 1, count, f); }
static drflac_bool32 flac_seek(void *f, int offset, drflac_seek_origin origin)
{
    return !fseek(f, offset,
                  origin == DRFLAC_SEEK_SET   ? SEEK_SET
                  : origin == DRFLAC_SEEK_CUR ? SEEK_CUR
                                              : SEEK_END);
}
static drflac_bool32 flac_tell(void *f, drflac_int64 *cursor)
{
    *cursor = ftell(f);
    return *cursor >= 0;
}

static drflac *active, *next;
static FILE *staged;
static int next_id;
static bool precise;

static void cancel(void)
{
    if (next)
        drflac_close(next);
    if (staged)
        fclose(staged);
    next = NULL;
    staged = NULL;
}

void flac_end(void)
{
    cancel();
    if (active)
        drflac_close(active);
    active = NULL;
}

static drflac *load(FILE *file)
{
    drflac *f = drflac_open(flac_read, flac_seek, flac_tell, file, NULL);
    if (!f)
        return NULL;
    if (!f->totalPCMFrameCount || f->totalPCMFrameCount > UINT_MAX || f->sampleRate < 8000 ||
        f->sampleRate > 48000 || f->channels < 1 || f->channels > 2) {
        drflac_close(f);
        return NULL;
    }
    if (precise)
        f->_noSeekTableSeek = 1;
    return f;
}

bool flac_begin(FILE *file, bool accurate, unsigned *rate, unsigned *frames)
{
    flac_end();
    precise = accurate;
    active = load(file);
    if (!active)
        return false;
    *rate = active->sampleRate;
    *frames = active->totalPCMFrameCount;
    return true;
}

bool flac_stage(const char *path, int id)
{
    cancel();
    if (!active || !path || id < 0 || !(staged = fopen(path, "rb")))
        return false;
    next = load(staged);
    if (!next || next->sampleRate != active->sampleRate) {
        cancel();
        return false;
    }
    next_id = id;
    return true;
}

bool flac_jump(unsigned frame) { return active && drflac_seek_to_pcm_frame(active, frame); }

static unsigned stereo(int16_t *dst, unsigned count)
{
    unsigned got = drflac_read_pcm_frames_s16(active, count, dst);
    if (active->channels == 1)
        for (unsigned j = got; j; j--)
            dst[2 * j - 1] = dst[2 * j - 2] = dst[j - 1];
    return got;
}

unsigned flac_continue(FILE **file, unsigned *position, unsigned *length, int *changed,
                       int16_t *dst, unsigned count)
{
    unsigned got = stereo(dst, count);
    *position += got;
    if (got == count || !next || *position != *length || ferror(*file))
        return got;
    drflac_close(active);
    fclose(*file);
    *file = staged;
    active = next;
    staged = NULL;
    next = NULL;
    *changed = next_id + 1;
    *length = active->totalPCMFrameCount;
    *position = stereo(dst + got * 2, count - got);
    return got + *position;
}
