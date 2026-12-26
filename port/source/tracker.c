#include "tracker.h"
#include <string.h>
#include <strings.h>
#include <xmp.h>

static xmp_context player;
static struct xmp_frame_info tick;
static unsigned consumed, duration;
static bool finished;

bool tracker_file(const char *ext)
{
    return ext && (!strcasecmp(ext, ".mod") || !strcasecmp(ext, ".xm") ||
                   !strcasecmp(ext, ".s3m") || !strcasecmp(ext, ".it"));
}

void tracker_close(void)
{
    if (player)
        xmp_free_context(player);
    player = NULL;
    consumed = duration = 0;
    finished = false;
    memset(&tick, 0, sizeof(tick));
}

static bool advance(bool *error)
{
    int ret = xmp_play_frame(player);
    if (ret) {
        *error = ret != -XMP_END;
        return false;
    }
    xmp_get_frame_info(player, &tick);
    consumed = 0;
    if (tick.loop_count)
        return false;
    if (!tick.buffer || tick.buffer_size <= 0 || tick.buffer_size % 4) {
        *error = true;
        return false;
    }
    return true;
}

bool tracker_open(FILE *file, bool dsi)
{
    tracker_close();
    if (fseek(file, 0, SEEK_END))
        return false;
    long size = ftell(file);
    if (size < 16 || size > (dsi ? 4194304 : 524288) || fseek(file, 0, SEEK_SET))
        return false;
    player = xmp_create_context();
    if (!player)
        return false;
    xmp_set_player(player, XMP_PLAYER_VOICES, dsi ? 32 : 16);
    bool error = false;
    if (xmp_load_module_from_file(player, file, size) ||
        xmp_start_player(player, TRACKER_RATE, 0) || !advance(&error) || tick.total_time <= 0 ||
        tick.total_time > 86400000) {
        tracker_close();
        return false;
    }
    duration = (tick.total_time + 999) / 1000;
    return true;
}

unsigned tracker_length(void) { return duration; }

bool tracker_seek(unsigned seconds)
{
    if (!player || seconds >= duration)
        return false;
    if (finished)
        xmp_restart_module(player);
    if (xmp_seek_time(player, seconds * 1000) < 0)
        return false;
    finished = false;
    bool error = false;
    // libxmp seeks to a pattern. Discard its leading ticks up to the target.
    for (unsigned i = 0; i < 4096; i++) {
        if (!advance(&error))
            return false;
        if (tick.time >= (int)(seconds * 1000))
            return true;
    }
    return false;
}

unsigned tracker_read(int16_t *dest, unsigned frames, bool *error)
{
    unsigned done = 0;
    while (!finished && done < frames) {
        if (consumed == (unsigned)tick.buffer_size / 4 && !advance(error)) {
            finished = true;
            break;
        }
        unsigned n = tick.buffer_size / 4 - consumed;
        if (n > frames - done)
            n = frames - done;
        memcpy(dest + 2 * done, (uint8_t *)tick.buffer + 4 * consumed, 4 * n);
        done += n;
        consumed += n;
    }
    return done;
}
