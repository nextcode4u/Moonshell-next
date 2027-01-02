#include <nds.h>
#include <stdio.h>
#include <string.h>
#include "movie.h"
#include "video_service.h"
#include "fv.h"
#include <strings.h>
#include "avi.h"
#include "mkv.h"
#include "aac.h"
#include "avc.h"
static bool fast, avi, mp4, mkv;
static unsigned next_jpeg;
#include "dpg_clock.h"
#include "performance.h"
#include "dpg_index.h"
#include "audio.h"
static DpgIndex seek_index;
#include <setjmp.h>
#include <stdlib.h>
#include "../../source/arm9/source/plugin/Video/libmpeg2/mpeg2.h"

// The inherited MPEG decoder assumes every allocation succeeds. Trap failure
// at its public boundary and reclaim even partially initialized frames.
static jmp_buf oom;
static void *blocks[24];

static void *movie_alloc(unsigned bytes, mpeg2_alloc_t reason)
{
    (void)reason;
    if (bytes && bytes <= 256 * 1024) {
        for (unsigned i = 0; i < 24; i++)
            if (!blocks[i]) {
                void *p = malloc(bytes + 63);
                if (!p)
                    break;
                blocks[i] = p;
                return (void *)(((uintptr_t)p + 63) & ~(uintptr_t)63);
            }
    }
    longjmp(oom, 1);
}
static int movie_free(void *p)
{
    for (unsigned i = 0; i < 24; i++) {
        if (blocks[i] && (((uintptr_t)blocks[i] + 63) & ~(uintptr_t)63) == (uintptr_t)p) {
            free(blocks[i]);
            blocks[i] = NULL;
            break;
        }
    }
    return 1;
}
static FILE *file;
static mpeg2dec_t *codec;
static unsigned left, fps, frames, index_frame;
static bool flushed;
static unsigned char buffer[8192];
static u16 *screen;
static u16 *pages[2];
static int video_bg = -1;
static uint8_t saved_bank_b;
static unsigned back_page;
static bool ready;

// Present only complete pictures at the start of VBlank. The decoder can
// spend multiple scanouts on a frame without exposing its intermediate writes.
void movie_vblank(void)
{
    if (video_bg < 0 || !ready)
        return;
    bgSetMapBase(video_bg, back_page * 8);
    back_page ^= 1;
    screen = pages[back_page];
    ready = false;
}

static int clamp(int n) { return n < 0 ? 0 : n > 255 ? 31 : n >> 3; }

static void present(const mpeg2_info_t *info)
{
    ready = true;
    stack_sample();
    const mpeg2_sequence_t *seq = info->sequence;
    unsigned w = seq->picture_width, h = seq->picture_height;
    const mpeg2_fbuf_t *frame = info->display_fbuf;
    for (unsigned y = 0; y < h; y++) {
        u16 *dst = screen + (y + (192 - h) / 2) * 256 + (256 - w) / 2;
        for (unsigned x = 0; x < w; x += 2) {
            unsigned c = (y / 2) * seq->chroma_width + x / 2;
            int u = frame->buf[1][c] - 128, v = frame->buf[2][c] - 128;
            int r = 409 * v, g = -100 * u - 208 * v, b = 516 * u;
            for (unsigned i = 0; i < 2 && x + i < w; i++) {
                int l = 298 * (frame->buf[0][y * seq->width + x + i] - 16) + 128;
                *dst++ =
                    BIT(15) | RGB15(clamp((l + r) >> 8), clamp((l + g) >> 8), clamp((l + b) >> 8));
            }
        }
    }
}

void movie_close(void)
{
    if (video_bg >= 0) {
        bgHide(video_bg);
        VRAM_B_CR = saved_bank_b;
        video_bg = -1;
        ready = false;
    }
    if (fast)
        fv_close();
    avc_close();
    mp4 = false;
    mkv = false;
    mkv_close();
    avi_close();
    avi = false;
    fast = false;
    if (codec)
        mpeg2_close(codec);
    mpeg2_malloc_hooks(NULL, NULL);
    for (unsigned i = 0; i < 24; i++) {
        free(blocks[i]);
        blocks[i] = NULL;
    }
    if (file)
        fclose(file);
    codec = NULL;
    file = NULL;
    videoSetMode(MODE_0_2D);
}

bool movie_open(const char *path)
{
    uint32_t h[9];
    file = fopen(path, "rb");
    if (!file)
        return false;
    const char *ext = strrchr(path, '.');
    if (aac_file(ext)) {
        mp4 = true;
        next_jpeg = 0;
        goto display;
    }
    if (ext && (!strcasecmp(ext,".mkv")||!strcasecmp(ext,".webm"))) {
        if (!mkv_open(file))
            goto fail;
        mkv = true;
        goto display;
    }
    if (ext && !strcasecmp(ext, ".avi")) {
        if (!avi_open(file))
            goto fail;
        avi = true;
        goto display;
    }
    if (ext && !strcasecmp(ext, ".fv")) {
        if (!fv_open(file))
            goto fail;
        fast = true;
        goto display;
    }
    if (fseek(file, 0, SEEK_END))
        goto fail;
    long size = ftell(file);
    rewind(file);
    if (size < 36 || fread(h, 1, sizeof(h), file) != sizeof(h) || h[0] < 0x30475044 ||
        h[0] > 0x34475044 || (h[0] & 0xffffff) != 0x475044 || !h[1] || !h[2] || h[2] > 60 * 256 ||
        h[5] < 36 || !h[6] || h[5] > size || h[6] > size - h[5] || h[7] < h[5] + h[6] ||
        h[7] > size || !h[8] || h[8] > size - h[7] || fseek(file, h[7], SEEK_SET))
        goto fail;
    seek_index = (DpgIndex){.start = h[7], .size = h[8]};
    if (h[0] >= 0x32475044 && h[5] >= 44) {
        uint32_t table[2];
        if (fseek(file, 36, SEEK_SET) || fread(table, 1, 8, file) != 8 ||
            fseek(file, h[7], SEEK_SET))
            goto fail;
        if (table[0] >= 44 && table[0] <= size && table[1] <= size - table[0] && !(table[1] % 8)) {
            seek_index.table = table[0];
            seek_index.entries = table[1] / 8;
        }
    }
    frames = h[1];
    fps = h[2];
    flushed = false;
    left = h[8];
    index_frame = 0;
    mpeg2_malloc_hooks(movie_alloc, movie_free);
    if (setjmp(oom))
        goto fail;
    codec = mpeg2_init();
    if (!codec)
        goto fail;
display:
    videoSetMode(MODE_5_2D);
    bgHide(0);
    saved_bank_b = VRAM_B_CR;
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    video_bg = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    pages[0] = bgGetGfxPtr(video_bg);
    pages[1] = pages[0] + 256 * 256;
    dmaFillHalfWords(0, pages[0], 256 * 192 * 2);
    dmaFillHalfWords(0, pages[1], 256 * 192 * 2);
    ready = false;
    back_page = 1;
    screen = pages[1];
    return true;
fail:
    movie_close();
    return false;
}

static bool advance(unsigned target, bool seeking)
{
    if (index_frame >= frames || index_frame > target)
        return true;
    if (setjmp(oom)) {
        codec = NULL;
        return false;
    }
    const mpeg2_info_t *info = mpeg2_info(codec);
    for (int i = 0; i < 32; i++) {
        switch (mpeg2_parse(codec)) {
        case STATE_BUFFER: {
            if (!left) {
                // Raw MPEG-1 may end in the final slice. Supply the delimiter
                // once so libmpeg2 releases that slice and its delayed picture.
                if (flushed)
                    return false;
                static uint8_t sequence_end[] = {0, 0, 1, 0xb7};
                mpeg2_buffer(codec, sequence_end, sequence_end + sizeof sequence_end);
                flushed = true;
                break;
            }
            unsigned n = left > sizeof(buffer) ? sizeof(buffer) : left;
            if (fread(buffer, 1, n, file) != n)
                return false;
            dpg_observe(&seek_index, buffer, n, seek_index.size - left, index_frame);
            left -= n;
            mpeg2_buffer(codec, buffer, buffer + n);
            break;
        }
        case STATE_SEQUENCE:
        case STATE_SEQUENCE_REPEATED: {
            const mpeg2_sequence_t *s = info->sequence;
            if (!s || !s->width || !s->height || s->width > 256 || s->height > 192 ||
                !s->picture_width || !s->picture_height || s->picture_width > s->width ||
                s->picture_height > s->height || s->chroma_width * 2 != s->width ||
                s->chroma_height * 2 != s->height)
                return false;
            break;
        }
        case STATE_SLICE:
        case STATE_END:
            if (info->display_fbuf && info->sequence) {
                if (seeking) {
                    if (index_frame == target)
                        present(info);
                } else {
                    unsigned lag = target - index_frame;
                    if (lag > timing.max_lag)
                        timing.max_lag = lag;
                    if (lag <= 1 || !(index_frame % 4))
                        present(info);
                    else
                        timing.skipped++;
                    timing.pictures++;
                }
                index_frame++;
                return true;
            }
            break;
        case STATE_INVALID:
        case STATE_INVALID_END:
            return false;
        default:
            break;
        }
    }
    return true;
}

static bool decode_picture(unsigned milliseconds)
{
    if (mp4) {
        MovieSample j;
        if (!aac_picture(milliseconds, &j))
            return false;
        if (j.avc)
            return avc_draw(file, &j, screen, &timing.pictures, &timing.skipped);
        if (next_jpeg == j.number + 1)
            return true;
        if (j.number > next_jpeg)
            timing.skipped += j.number - next_jpeg;
        next_jpeg = j.number + 1;
        return mjpeg_draw(file, j.offset, j.bytes, j.width, j.height, screen, &timing.pictures);
    }
    if (mkv)
        return mkv_draw(file, milliseconds, screen, &timing.pictures, &timing.skipped);
    if (avi)
        return avi_draw(file, milliseconds, screen, &timing.pictures, &timing.skipped);
    if (fast)
        return fv_draw(file, milliseconds, screen, &timing.pictures, &timing.skipped);
    unsigned target = dpg_frame(milliseconds, fps);
    if (target >= frames)
        target = frames - 1;
    return advance(target, false);
}

bool movie_update(unsigned milliseconds)
{
    unsigned pictures = timing.pictures, drops = timing.skipped;
    bool ok = decode_picture(milliseconds);
    // DPG marks ready in present(), including while stepping through a seek.
    // FV can reconstruct a reference without copying it to the display.
    if (ok && timing.pictures != pictures &&
        (mp4 || mkv || avi || (fast && drops == timing.skipped)))
        ready = true;
    return ok;
}

bool movie_service(void)
{
    // Feed silence instead of repeating a stale audio buffer while searching.
    return (REG_KEYINPUT & KEY_B) && audio_update();
}

bool movie_seek(int seconds)
{
    if (fast || avi || mp4 || mkv) {
        bool resume = !paused;
        if (resume)
            audio_pause();
        audio_seek(seconds);
        bool ok = !audio_error && movie_update(audio_milliseconds());
        if (resume)
            audio_pause();
        return ok;
    }
    int target = (int)audio_seconds() + seconds;
    int length = audio_length();
    if (target >= length)
        target = length - 1;
    if (target < 0)
        target = 0;
    uint32_t frame = (uint64_t)target * fps / 256;
    if (frame >= frames)
        frame = frames - 1;
    bool resume = !paused;
    if (resume)
        audio_pause();
    seek_index.poll = movie_service;
    DpgPoint point;
    if (!dpg_find(file, &seek_index, frame, &point) ||
        fseek(file, seek_index.start + point.offset, SEEK_SET))
        return false;
    mpeg2_close(codec);
    codec = NULL;
    if (setjmp(oom))
        return false;
    codec = mpeg2_init();
    if (!codec)
        return false;
    flushed = false;
    left = seek_index.size - point.offset;
    index_frame = point.frame;
    seek_index.observed_offset = ~0u;
    // A keyframe can precede the requested time. Decode the intervening pictures
    // without displaying them or waiting for the audio clock to catch up.
    while (index_frame <= frame) {
        if (!movie_service() || !advance(frame, true))
            return false;
    }
    if (index_frame != frame + 1)
        return false;
    audio_seek(target - (int)audio_seconds());
    if (resume)
        audio_pause();
    return !audio_error;
}
