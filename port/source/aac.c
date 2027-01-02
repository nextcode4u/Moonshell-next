#include "aac.h"
#include "video_rate.h"
#include "alac.h"
#include <limits.h>
#include <strings.h>
#include <string.h>
#include <neaacdec.h>
#define MINIMP4_IMPLEMENTATION
#define NDEBUG
#include "../codecs/minimp4/minimp4.h"

// Code from FAAD2 is copyright (c) Nero AG, www.nero.com
// The demuxer requests individual bytes. Keep sequential reads off the FAT path.
static struct {
    FILE *file;
    long size, base;
    unsigned cached;
    uint8_t page[8192], packet[8192];
    MP4D_demux_t demux;
    NeAACDecHandle decoder;
    Alac *lossless;
    unsigned frames;
    unsigned track, index, total, priming, hz, channels, pos, available;
    int16_t *pcm;
    bool opened;
} aac;

static int fetch(int64_t offset, void *buffer, size_t n, void *token)
{
    (void)token;
    if (offset < 0 || offset > aac.size || n > (size_t)(aac.size - offset))
        return 1;
    uint8_t *out = buffer;
    while (n) {
        if (offset < aac.base || offset >= aac.base + aac.cached) {
            long base = (long)offset & ~8191L;
            if (base != aac.base + (long)aac.cached || !aac.cached)
                if (fseek(aac.file, base, SEEK_SET))
                    return 1;
            aac.base = base;
            aac.cached = fread(aac.page, 1, sizeof(aac.page), aac.file);
            if (ferror(aac.file) || offset - base >= aac.cached)
                return 1;
        }
        unsigned start = (unsigned)(offset - aac.base);
        size_t part = aac.cached - start;
        if (part > n)
            part = n;
        memcpy(out, aac.page + start, part);
        n -= part;
        out += part;
        offset += part;
    }
    return 0;
}

bool aac_file(const char *ext)
{
    return ext &&
           (!strcasecmp(ext, ".m4a") || (!strcasecmp(ext, ".mp4") || !strcasecmp(ext, ".m4v")) ||
            !strcasecmp(ext, ".3gp"));
}

void aac_close(void)
{
    free(aac.lossless);
    if (aac.decoder)
        NeAACDecClose(aac.decoder);
    if (aac.opened)
        MP4D_close(&aac.demux);
    memset(&aac, 0, sizeof(aac));
}

static bool next_block(void)
{
    while (aac.index < aac.total) {
        unsigned bytes = 0, dts = 0, pts = 0, duration = 0;
        int sync = 0;
        uint64_t offset = MP4D_frame_offset(&aac.demux, aac.track, aac.index++, &bytes, &dts, &pts,
                                            &duration, &sync);
        if (aac.lossless) {
            Alac *s = aac.lossless;
            if (bytes > sizeof s->packet || offset > (uint64_t)aac.size ||
                fetch(offset, s->packet, bytes, NULL))
                return false;
            unsigned got = alac_decode(s, bytes);
            unsigned expected =
                aac.index < aac.total ? s->frames : aac.frames - (aac.total - 1) * s->frames;
            if (!got || got != expected)
                return false;
            aac.pcm = s->pcm;
            aac.pos = 0;
            aac.available = got;
            return true;
        }
        if (!bytes || bytes > sizeof(aac.packet) || offset > (uint64_t)aac.size ||
            fetch(offset, aac.packet, bytes, NULL))
            return false;
        NeAACDecFrameInfo info = {0};
        aac.pcm = NeAACDecDecode(aac.decoder, &info, aac.packet, bytes);
        if (info.error)
            return false;
        if (!info.samples)
            continue;
        if (!aac.pcm || info.channels != aac.channels || info.samplerate != aac.hz ||
            info.samples % aac.channels || info.samples / aac.channels > 1024)
            return false;
        aac.pos = 0;
        aac.available = info.samples / aac.channels;
        return true;
    }
    return false;
}

bool aac_open(FILE *file, unsigned *rate)
{
    aac_close();
    aac.file = file;
    if (fseek(file, 0, SEEK_END) || (aac.size = ftell(file)) < 16 ||
        !MP4D_open(&aac.demux, fetch, NULL, aac.size))
        goto fail;
    aac.opened = true;
    for (unsigned i = 0; i < aac.demux.track_count; i++) {
        MP4D_track_t *t = &aac.demux.track[i];
        if (t->handler_type == MP4D_HANDLER_TYPE_SOUN && t->sample_entry == 0x616c6163) {
            if (!t->sample_count || t->duration_hi || !t->dsi || t->dsi_bytes != 24)
                goto fail;
            Alac *s = aac.lossless = alac_new(t->dsi);
            if (!s || t->timescale != s->rate || !t->duration_lo ||
                (t->duration_lo - 1) / s->frames + 1 != t->sample_count)
                goto fail;
            aac.track = i;
            aac.total = t->sample_count;
            aac.frames = t->duration_lo;
            aac.channels = s->channels;
            aac.hz = s->rate;
            if (!next_block())
                goto fail;
            *rate = aac.hz;
            return true;
        }
        if (t->handler_type != MP4D_HANDLER_TYPE_SOUN || !t->dsi || t->dsi_bytes < 2 ||
            t->dsi_bytes > 64 || !t->sample_count || (t->dsi[0] >> 3) != 2 || (t->dsi[1] & 4))
            continue;
        unsigned ch = (t->dsi[1] >> 3) & 15;
        if (ch != 1 && ch != 2)
            continue;
        unsigned long hz = 0;
        unsigned char channels = 0;
        aac.decoder = NeAACDecOpen();
        if (!aac.decoder || NeAACDecInit2(aac.decoder, t->dsi, t->dsi_bytes, &hz, &channels) != 0 ||
            channels < 1 || channels > 2 || hz < 8000 || hz > 48000)
            goto fail;
        aac.track = i;
        aac.total = t->sample_count;
        aac.channels = channels;
        aac.hz = hz;
        if (!next_block())
            goto fail;
        aac.priming = aac.index - 1;
        *rate = hz;
        return true;
    }
fail:
    aac_close();
    return false;
}

unsigned aac_length(void)
{
    if (aac.lossless)
        return ((uint64_t)aac.frames + aac.hz - 1) / aac.hz;
    return aac.hz ? ((uint64_t)(aac.total - aac.priming) * 1024 + aac.hz / 2) / aac.hz : 0;
}

unsigned aac_read(int16_t *dst, unsigned count, bool *error)
{
    unsigned done = 0;
    while (done < count) {
        if (aac.pos == aac.available) {
            if (aac.index == aac.total)
                break;
            if (!next_block()) {
                *error = true;
                break;
            }
        }
        unsigned n = aac.available - aac.pos;
        if (n > count - done)
            n = count - done;
        if (aac.channels == 2)
            memcpy(dst + done * 2, aac.pcm + 2 * aac.pos, n * 4);
        else
            for (unsigned i = 0; i < n; i++)
                dst[(done + i) * 2] = dst[(done + i) * 2 + 1] = aac.pcm[aac.pos + i];
        done += n;
        aac.pos += n;
    }
    return done;
}

bool aac_seek(unsigned seconds)
{
    if (aac.lossless) {
        if (seconds >= aac_length())
            return false;
        unsigned sample = seconds * aac.hz;
        aac.index = sample / aac.lossless->frames;
        if (!next_block())
            return false;
        aac.pos = sample % aac.lossless->frames;
        return aac.pos < aac.available;
    }
    if (!aac.decoder || seconds >= aac_length())
        return false;
    uint64_t sample = (uint64_t)seconds * aac.hz;
    unsigned index = aac.priming + sample / 1024;
    aac.index = index ? index - 1 : 0;
    NeAACDecPostSeekReset(aac.decoder, aac.index);
    do {
        if (!next_block())
            return false;
    } while (aac.index <= index);
    aac.pos = sample % 1024;
    return aac.pos < aac.available;
}

void aac_metadata(TrackInfo *out)
{
    *out = (TrackInfo){0};
    if (!aac.opened)
        return;
    if (aac.demux.tag.title)
        snprintf(out->title, sizeof(out->title), "%s", aac.demux.tag.title);
    if (aac.demux.tag.artist)
        snprintf(out->artist, sizeof(out->artist), "%s", aac.demux.tag.artist);
    if (aac.demux.tag.album_artist)
        snprintf(out->album_artist, sizeof out->album_artist, "%s", aac.demux.tag.album_artist);
    if (aac.demux.tag.year) {
        unsigned value = tag_number(aac.demux.tag.year, 4);
        if (value >= 1000)
            out->year = value;
    }
    if (aac.demux.tag.genre)
        snprintf(out->genre, sizeof out->genre, "%s", aac.demux.tag.genre);
    if (aac.demux.tag.album)
        snprintf(out->album, sizeof out->album, "%s", aac.demux.tag.album);
    if (aac.demux.cover_offset > 0 && aac.demux.cover_offset <= aac.size &&
        aac.demux.cover_bytes <= aac.size - aac.demux.cover_offset) {
        out->offset = aac.demux.cover_offset;
        out->bytes = aac.demux.cover_bytes;
    }
}

// The existing AAC demux owns the sample tables. A second file cursor reads
// the JPEG payload without invalidating its cached page or audio position.
bool aac_picture(unsigned ms, MovieSample *out)
{
    if (!aac.opened)
        return false;
    for (unsigned i = 0; i < aac.demux.track_count; i++) {
        MP4D_track_t *t = &aac.demux.track[i];
        bool avc = t->object_type_indication == MP4_OBJECT_TYPE_AVC &&
                   t->CodecDescription.avc1.AVCProfileIndication == 66 &&
                   t->CodecDescription.avc1.lengthSizeMinusOne == 3 &&
                   !(t->SampleDescription.video.width & 1);
        if (t->handler_type != MP4D_HANDLER_TYPE_VIDE ||
            (!avc && t->object_type_indication != 0x6c) || !t->timescale || !t->duration_lo ||
            t->duration_hi || t->sample_count < 2 || t->duration_lo % t->sample_count ||
            (uint64_t)(t->duration_lo / t->sample_count) * VIDEO_INPUT_FPS < t->timescale ||
            !t->SampleDescription.video.width || !t->SampleDescription.video.height ||
            t->SampleDescription.video.width > 256 || t->SampleDescription.video.height > 192)
            continue;
        // Our memory-constrained minimp4 omits per-sample timestamp arrays.
        uint64_t frame = (uint64_t)ms * t->timescale / 1000 / (t->duration_lo / t->sample_count);
        unsigned lo = frame < t->sample_count ? (unsigned)frame : t->sample_count - 1;
        unsigned size = 0, dts = 0, pts = 0, duration = 0;
        int sync = 0;
        uint64_t pos = MP4D_frame_offset(&aac.demux, i, lo, &size, &dts, &pts, &duration, &sync);
        if (size < 4 || size > 98304 || pos > (uint64_t)aac.size || size > (uint64_t)aac.size - pos)
            return false;
        *out = (MovieSample){lo,
                             t->SampleDescription.video.width,
                             t->SampleDescription.video.height,
                             pos,
                             size,
                             i,
                             avc ? MP4D_nearest_sync_frame(&aac.demux, i, lo) : lo,
                             avc,
                             (uint64_t)(t->duration_lo / t->sample_count) * VIDEO_DRAW_FPS <
                                 t->timescale};
        return true;
    }
    return false;
}

const void *aac_parameter(unsigned track, bool pps, int *size)
{
    if (!aac.opened || track >= aac.demux.track_count)
        return NULL;
    return pps ? MP4D_read_pps(&aac.demux, track, 0, size)
               : MP4D_read_sps(&aac.demux, track, 0, size);
}
bool aac_packet(unsigned track, unsigned frame, unsigned *pos, unsigned *bytes)
{
    if (!aac.opened || track >= aac.demux.track_count ||
        frame >= aac.demux.track[track].sample_count)
        return false;
    unsigned d = 0, p = 0, t = 0;
    int key = 0;
    *bytes = 0;
    uint64_t offset = MP4D_frame_offset(&aac.demux, track, frame, bytes, &d, &p, &t, &key);
    if (!*bytes || offset > (uint64_t)aac.size || *bytes > (uint64_t)aac.size - offset)
        return false;
    *pos = offset;
    return true;
}

#include "media_info.h"
// Folder-only inspection. Do not interrupt the demuxer of a playing track.
bool mp4_probe(const char *path, MediaInfo *info, TrackInfo *tags)
{
    if (aac.opened)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    aac.file = f;
    bool ok = !fseek(f, 0, SEEK_END) && (aac.size = ftell(f)) >= 16 &&
              MP4D_open(&aac.demux, fetch, NULL, aac.size);
    if (ok) {
        aac.opened = true;
        if (tags)
            aac_metadata(tags);
        if (info) {
            info->container = "MP4 / M4A";
            for (unsigned i = 0; i < aac.demux.track_count; i++) {
                MP4D_track_t *t = aac.demux.track + i;
                if (t->handler_type == MP4D_HANDLER_TYPE_SOUN && !info->audio) {
                    info->channels = t->SampleDescription.audio.channelcount;
                    info->hz = t->SampleDescription.audio.samplerate_hz;
                    if (t->sample_entry == 0x616c6163 && t->dsi_bytes == 24 && t->dsi) {
                        info->audio = "Apple Lossless";
                        info->channels = t->dsi[9];
                        info->hz = 0;
                        for (int j = 20; j < 24; j++)
                            info->hz = info->hz * 256 + t->dsi[j];
                        if (t->dsi[5] != 16)
                            info->advice = "ALAC requires 16-bit PCM";
                    } else if (t->dsi && t->dsi_bytes >= 2 && (t->dsi[0] >> 3) == 2)
                        info->audio = "AAC-LC";
                    else {
                        info->audio = "Other audio";
                        info->advice = "Requires AAC-LC or ALAC";
                    }
                }
                if (t->handler_type == MP4D_HANDLER_TYPE_VIDE && !info->video &&
                    t->sample_count > 1) {
                    info->width = t->SampleDescription.video.width;
                    info->height = t->SampleDescription.video.height;
                    if (!t->duration_hi && t->duration_lo && t->timescale &&
                        t->timescale <= 10000000)
                        info->fps10 =
                            (uint64_t)t->timescale * t->sample_count * 10 / t->duration_lo;
                    if (t->object_type_indication == 0x6c)
                        info->video = "MJPEG";
                    else if (t->object_type_indication == MP4_OBJECT_TYPE_AVC) {
                        unsigned profile = t->CodecDescription.avc1.AVCProfileIndication;
                        info->video = profile == 66    ? "H.264 Baseline"
                                      : profile == 77  ? "H.264 Main"
                                      : profile == 100 ? "H.264 High"
                                                       : "H.264 other";
                        if (profile != 66)
                            info->advice = "H.264 needs Baseline";
                    } else {
                        info->video = "Other video";
                        info->advice = "Needs MJPEG or Baseline";
                    }
                }
            }
            if (info->video && !info->audio)
                info->advice = "MP4 requires audio";
        }
    }
    aac_close();
    fclose(f);
    return ok;
}
