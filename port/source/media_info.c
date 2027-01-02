#include "media_info.h"
#include "avi_tags.h"
#include "video_rate.h"
#include "wave.h"
#include "aac.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
static unsigned le(const uint8_t *b)
{
    return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24);
}
static const uint8_t *find(const uint8_t *b, size_t n, const char *s, size_t after)
{
    size_t len = strlen(s);
    if (n < len + after)
        return NULL;
    for (size_t i = 0; i <= n - len - after; i++)
        if (!memcmp(b + i, s, len))
            return b + i + len;
    return NULL;
}
bool media_probe(const char *path, MediaInfo *m)
{
    *m = (MediaInfo){0};
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    if (fseek(f, 0, SEEK_END) || (m->bytes = ftell(f)) < 4 || fseek(f, 0, SEEK_SET)) {
        fclose(f);
        return false;
    }
    uint8_t *b = malloc(16384);
    if (!b) {
        fclose(f);
        return false;
    }
    size_t n = fread(b, 1, 16384, f);
    bool ok = !ferror(f) && n >= 4;
    const char *ext = strrchr(path, '.');
    if (!ok)
        goto done;
    if ((n >= 8 && !memcmp(b + 4, "ftyp", 4)) || aac_file(ext)) {
        free(b);
        fclose(f);
        ok = mp4_probe(path, m, NULL);
        goto check;
    }
    Wave wave;
    if (n >= 28 && !memcmp(b, "FVDS", 4)) {
        m->container = "FastVideoDS";
        m->video = "FVDS";
        m->audio = "ADPCM";
        m->width = le(b + 4) & 65535;
        m->height = le(b + 4) >> 16;
        m->hz = le(b + 16) & 65535;
        m->channels = le(b + 16) >> 16;
        if (le(b + 12))
            m->fps10 = 10ull * le(b + 8) / le(b + 12);
    } else if (n >= 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "AVI ", 4)) {
        m->container = "AVI";
        const uint8_t *a = find(b, n, "avih", 44);
        if (a) {
            m->width = le(a + 36);
            m->height = le(a + 40);
            if (le(a + 4))
                m->fps10 = 10000000 / le(a + 4);
        }
        const uint8_t *format = find(b, n, "strf", 24);
        m->video = format && mpeg4_part2(format + 20) ? "Xvid"
                   : format && avi_mjpeg(format + 20) ? "MJPEG" : "Other AVI";
        const uint8_t *audio = find(b, n, "auds", 0);
        if (audio) {
            const uint8_t *fmt = find(audio, n - (audio - b), "strf", 12);
            if (fmt) {
                m->audio = fmt[4] == 0x55 ? "MP3" : fmt[4] == 1 ? "PCM" : "Other audio";
                m->channels = fmt[6];
                m->hz = le(fmt + 8);
            }
        }
        if (!strcmp(m->video, "Xvid") && (m->width != 256 || m->height % 2))
            m->advice = "Xvid needs 256 x even height";
    } else if (le(b) == 0xa3df451a) {
        m->container = find(b, n, "webm", 0) ? "WebM" : "Matroska";
        m->video = find(b, n, "V_VP8", 0)     ? "VP8"
                   : find(b, n, "V_MJPEG", 0) ? "MJPEG"
                   : find(b, n, "V_VP9", 0)   ? "VP9"
                   : find(b, n, "V_AV1", 0)   ? "AV1"
                                              : "Other video";
        m->audio = find(b, n, "A_OPUS", 0)          ? "Opus"
                   : find(b, n, "A_PCM/INT/LIT", 0) ? "PCM"
                                                    : "Other audio";
        if (strcmp(m->video, "VP8") && strcmp(m->video, "MJPEG"))
            m->advice = "Video requires VP8 or MJPEG";
        else if (!strcmp(m->audio, "Opus"))
            m->advice = "DSi mode recommended";
    } else if (n >= 20 && !memcmp(b, "DPG", 3)) {
        m->container = "DPG";
        m->video = "MPEG";
        m->fps10 = (uint64_t)le(b + 8) * 10 / 256;
        m->hz = le(b + 12);
    } else if (!memcmp(b, "fLaC", 4)) {
        m->container = "FLAC";
        m->audio = "FLAC";
        if (n >= 26 && !b[4]) {
            m->hz = ((unsigned)b[18] << 12) | (b[19] << 4) | (b[20] >> 4);
            m->channels = 1 + ((b[20] >> 1) & 7);
        }
    } else if (!memcmp(b, "wvpk", 4)) {
        m->container = "WavPack";
        m->audio = "WavPack";
    } else if (!memcmp(b, "OggS", 4)) {
        m->container = "Ogg";
        m->audio = find(b, n, "OpusHead", 0) ? "Opus"
                   : find(b, n, "vorbis", 0) ? "Vorbis"
                                             : "Other audio";
    } else if (wave_open(f, &wave)) {
        m->container = !memcmp(b, "RIFF", 4) ? "WAV" : !memcmp(b, "FORM", 4) ? "AIFF / AIFC" : "AU";
        m->audio = wave.floating ? "Float PCM" : "PCM";
        m->channels = wave.channels;
        m->hz = wave.rate;
    } else if (ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".mp2"))) {
        m->container = "MPEG audio";
        m->audio = !strcasecmp(ext, ".mp3") ? "MP3 extension" : "MP2 extension";
    } else
        m->advice = "Unknown header";
done:
    free(b);
    fclose(f);
check:
    if (!ok)
        m->advice = "Cannot read header";
    else if (m->video && strcmp(m->video, "FVDS") && strcmp(m->video, "MPEG") &&
             (m->width > 256 || m->height > 192))
        m->advice = "Over 256x192";
    else if (!m->advice && m->video && strcmp(m->video, "FVDS") && strcmp(m->video, "MPEG") &&
             m->fps10 > 10 * VIDEO_GUIDE_FPS && m->channels <= 2)
        m->advice = m->fps10 > 10 * VIDEO_INPUT_FPS ? "Over 60 fps" : "Auto frame skip";
    else if (m->channels > 2)
        m->advice = "Only mono and stereo";
    return ok;
}
