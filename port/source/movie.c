#include <nds.h>
#include <stdio.h>
#include <string.h>
#include "movie.h"
#include "planar.h"
#include "video_service.h"
#include "fv.h"
#include <strings.h>
#include "avi.h"
#include "mkv.h"
#include "aac.h"
#include "avc.h"
MediaIssue movie_issue;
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
static bool ready, catching_up;
bool movie_wait_for_refresh(void)
{
    if (video_bg < 0)
        return true;
    if (!ready)
        return !catching_up;
    // If decode ran into VBlank, present now. Leave a scanline margin at
    // the end of blanking so the new base is set before visible scanout.
    unsigned line = REG_VCOUNT;
    return line < 192 || line >= 260;
}

// Present only complete pictures during VBlank. The decoder can
// spend multiple scanouts on a frame without exposing its intermediate writes.
void movie_vblank(void)
{
    if (video_bg < 0 || !ready)
        return;
    bgSetMapBase(video_bg, back_page * 8);
    timing.presented++;
    back_page ^= 1;
    screen = pages[back_page];
    ready = false;
}

// Movie bitmaps are 256 lines high. Keep the covered controls beneath
// the 192 visible lines instead of reserving another 15.5 KiB of main RAM.
void movie_footer(uint16_t *panel, bool restore)
{
    uint16_t *saved = pages[0] + 192 * 256;
    uint16_t *footer = panel + 161 * 256;
    if (restore)
        memcpy(footer, saved, 31 * 256 * 2);
    else
        memcpy(saved, footer, 31 * 256 * 2);
}

static __attribute__((section(".itcm.movie"), noinline)) void present(const mpeg2_info_t *info)
{
    ready = true;
    stack_sample();
    const mpeg2_sequence_t *seq = info->sequence;
    unsigned w = seq->picture_width, h = seq->picture_height;
    const mpeg2_fbuf_t *frame = info->display_fbuf;
    planar420(frame->buf[0], frame->buf[1], frame->buf[2], seq->width, seq->chroma_width, screen, w,
              h);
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
    movie_issue = ISSUE_READ;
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
        if (!mkv_open(file)) {
            movie_issue = mkv_cancelled ? ISSUE_CANCEL : ISSUE_MKV;
            goto fail;
        }
        mkv = true;
        goto display;
    }
    if (ext && !strcasecmp(ext, ".avi")) {
        if (!avi_open(file)) {
            movie_issue = avi_issue;
            goto fail;
        }
        avi = true;
        goto display;
    }
    if (ext && !strcasecmp(ext, ".fv")) {
        movie_issue = ISSUE_FV;
        if (!fv_open(file))
            goto fail;
        fast = true;
        goto display;
    }
    if (fseek(file, 0, SEEK_END))
        goto fail;
    long size = ftell(file);
    rewind(file);
    movie_issue = ISSUE_DPG;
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
    movie_issue = ISSUE_MEMORY;
    mpeg2_malloc_hooks(movie_alloc, movie_free);
    if (setjmp(oom))
        goto fail;
    codec = mpeg2_init();
    if (!codec)
        goto fail;
display:
    movie_issue = ISSUE_NONE;
    videoSetMode(MODE_5_2D);
    bgHide(0);
    saved_bank_b = VRAM_B_CR;
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    video_bg = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    pages[0] = bgGetGfxPtr(video_bg);
    pages[1] = pages[0] + 256 * 256;
    dmaFillHalfWords(0, pages[0], 256 * 192 * 2);
    dmaFillHalfWords(0, pages[1], 256 * 192 * 2);
    ready = catching_up = false;
    back_page = 1;
    screen = pages[1];
    return true;
fail:
    if (ferror(file))
        movie_issue = ISSUE_READ;
    movie_close();
    return false;
}

static bool advance(unsigned target, bool seeking)
{
    if (index_frame >= frames || index_frame > target)
        return true;
    if (setjmp(oom)) {
        codec = NULL;
        movie_issue = ISSUE_MEMORY;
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
            if (s && (s->width > 256 || s->height > 192)) {
                movie_issue = ISSUE_SIZE;
                return false;
            }
            if (s && (s->chroma_width * 2 != s->width || s->chroma_height * 2 != s->height)) {
                movie_issue = ISSUE_CHROMA;
                return false;
            }
            if (!s || !s->width || !s->height ||
                !s->picture_width || !s->picture_height || s->picture_width > s->width ||
                s->picture_height > s->height)
                return false;
            break;
        }
        case STATE_SLICE:
        case STATE_END:
            // The MPEG pipeline may decode two pictures before the first
            // page flip. Refill between them and before the initial conversion.
            if (!index_frame && !seeking && !paused && !movie_service())
                return false;
            if (info->display_fbuf && info->sequence) {
                if (seeking) {
                    if (index_frame == target)
                        present(info);
                } else {
                    unsigned lag = target - index_frame;
                    if (lag > timing.max_lag)
                        timing.max_lag = lag;
                    if (dpg_show(index_frame, lag))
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
    // If there was no new picture for scanout, the main loop can service
    // input and audio immediately instead of waiting another display period.
    unsigned previous = index_frame;
    bool ok = advance(target, false);
    catching_up = ok && index_frame > previous && index_frame <= target;
    return ok;
}

bool movie_update(unsigned milliseconds)
{
    unsigned pictures = timing.pictures, drops = timing.skipped;
    movie_issue = ISSUE_NONE;
    bool ok = decode_picture(milliseconds);
    if (!ok && movie_issue == ISSUE_NONE)
        movie_issue = ferror(file) ? ISSUE_READ : avi ? ISSUE_AVI_FRAME : mkv ? ISSUE_MKV_FRAME
                      : fast ? ISSUE_FV_FRAME : mp4 ? ISSUE_MP4_FRAME : ISSUE_DPG_FRAME;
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
    if (!(REG_KEYINPUT & KEY_B)) {
        movie_issue = ISSUE_CANCEL;
        return false;
    }
    return audio_update();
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
