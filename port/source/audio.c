#include "audio_meter.h"
#include "voice.h"
#include "spectrum.h"
Spectrum spectrum;
#include <nds.h>
#include <maxmod9.h>
#include <string.h>
#include <strings.h>
#include "audio.h"
#include "fv.h"
#include "avi.h"
#include "mkv.h"
static bool fast_video, avi, mkv;
#include "car.h"
#include "settings.h"
#include "music_fx.h"
static MusicFX effects;
LiveMix live_mix;
static Ahead *ahead;

#include "mp3_index.h"
#include "segment.h"
#include "dpg_clock.h"
#include "performance.h"
#include <nds/system_counter.h>
#include "tracker.h"
#include "tta.h"
#include "../codecs/wma/stream.h"
#include "opus_stream.h"
static bool tta, wma, opus;
#include "aac.h"
#include "wv.h"
static bool wv;
static bool container_audio;
static bool tracker;
#include "midi.h"
static bool midi;
#include "gme.h"
#include "game_filter.h"
#include "game_stream.h"
static Music_Emu *game;
unsigned track, tracks;
static unsigned game_seconds;
bool game_extension(const char *ext) { return ext && gme_identify_extension(ext) != NULL; }
static bool open_game(FILE *f, const char *ext)
{
    if (fseek(f, 0, SEEK_END))
        return false;
    long size = ftell(f);
    if (size < 16)
        return false;
    if (size > (isDSiMode() ? 2 * 1024 * 1024 : 512 * 1024)) {
        audio_error = isDSiMode() ? "Game music limit is 2 MiB" : "Game music limit is 512 KiB";
        return false;
    }
    rewind(f);
    void *data = malloc(size);
    if (!data) {
        audio_error = "Not enough memory";
        return false;
    }
    bool ok = fread(data, 1, size, f) == (size_t)size;
    if (ok)
        ok = game_stream(&data, &size, isDSiMode() ? 2097152 : 524288);
    bool spc = ok && !memcmp(data, "SNES-SPC700", 11);
    rate = spc ? 32000 : 22050;
    game_seconds = spc ? plugins.spc_seconds : plugins.game_seconds;
    ok = ok && !gme_open_data(data, size, &game, rate);
    free(data);
    if (!ok || !game || gme_track_count(game) < 1)
        return false;
    tracks = plugin_tracks(ext, gme_track_count(game));
    track = 0;
    gme_ignore_silence(game, 1);
    gme_set_stereo_depth(game, plugins.gme_reverb / 128.0);
    return !gme_start_track(game, 0);
}
#include "wave.h"
#include "../../source/arm9/source/plugin/Sound/libogg/ivorbisfile.h"
#include <limits.h>
#include "flac_pair.h"
#undef assert
#include "global.h"
#include "synth.h"

static FILE *file;
static bool flac;
static OggVorbis_File ogg;
static bool vorbis;
static unsigned decoded_frames, channels;
static Segment segment;
static int ogg_seek(void *ctx, ogg_int64_t delta, int origin)
{
    return segment_seek(ctx, delta, origin);
}
static int ogg_close(void *src)
{
    (void)src;
    return 0;
}
static bool open_ogg(long offset, long bytes)
{
    if (offset < 0 || bytes <= 0 || bytes > LONG_MAX - offset || fseek(file, offset, SEEK_SET))
        return false;
    segment = (Segment){file, offset, bytes};
    ov_callbacks cb = {segment_read, ogg_seek, ogg_close, segment_tell};
    if (ov_open_callbacks(&segment, &ogg, NULL, 0, cb) < 0)
        return false;
    vorbis = true;
    vorbis_info *info = ov_info(&ogg, 0);
    ogg_int64_t total = ov_pcm_total(&ogg, -1);
    if (!info || total <= 0 || total > UINT_MAX || ogg.links != 1 || info->channels < 1 ||
        info->channels > 2 || info->rate < 8000 || info->rate > 48000)
        return false;
    rate = info->rate;
    channels = info->channels;
    decoded_frames = total;
    return true;
}
static Wave wave;
static WaveChain chain;
static bool standalone_wave;
static struct mad_stream input;
static struct mad_frame frame;
static struct mad_synth synth;
static unsigned char compressed[MP3_WINDOW + MAD_BUFFER_GUARD];
static bool movie;
static unsigned remaining;
static unsigned pcm_index, first, end, bitrate;
static Mp3Index mp3;
static Mp3Trim trim;
static unsigned trim_left;
typedef struct {
    FILE *file;
    unsigned first, end, filled;
    int id;
    Mp3Index index;
    Mp3Trim trim;
    uint8_t data[MP3_WINDOW];
} PendingMP3;
static PendingMP3 *pending_mp3;
static bool mpeg, final_block, running, eof;
static mm_stream stream;
static unsigned position, drained, seek_floor;
unsigned rate, volume = 96, output_side;
bool paused;
const char *audio_error;

static void feed_mpeg(unsigned bytes, unsigned window)
{
    if (bytes < window) {
        final_block = true;
        memset(compressed + bytes, 0, MAD_BUFFER_GUARD);
        bytes += MAD_BUFFER_GUARD;
    }
    mad_stream_buffer(&input, compressed, bytes);
    input.error = MAD_ERROR_NONE;
}

static bool decode(void)
{
    for (unsigned tries = 0; tries < 512; tries++) {
        if (!input.buffer || input.error == MAD_ERROR_BUFLEN) {
            if (final_block)
                return false;
            unsigned keep = input.next_frame ? input.bufend - input.next_frame : 0;
            if (keep >= MP3_WINDOW)
                return false;
            if (keep)
                memmove(compressed, input.next_frame, keep);
            // AVI interleaves sound and pictures. Fetch only a few MP3 frames
            // so a refill can reuse the same SD pages as the video cursor.
            // Fall back to the full buffer for an unusually large partial frame.
            unsigned window = avi && keep < 2048 ? 2048 : MP3_WINDOW;
            unsigned n = window - keep;
            if (movie && !avi && n > remaining)
                n = remaining;
            unsigned bytes = keep + (avi ? avi_bytes(file, compressed + keep, n)
                                         : fread(compressed + keep, 1, n, file));
            if (movie && !avi)
                remaining -= bytes - keep;
            if (ferror(file)) {
                audio_error = "Audio read failed";
                return false;
            }
            feed_mpeg(bytes, window);
        }
        if (!mad_frame_decode(&frame, &input)) {
            if (rate && frame.header.samplerate != rate) {
                audio_error = "Sample rate changed";
                return false;
            }
            mad_synth_frame(&synth, &frame);
            pcm_index = 0;
            return true;
        }
        if (input.error != MAD_ERROR_BUFLEN && !MAD_RECOVERABLE(input.error))
            break;
    }
    audio_error = "Invalid MPEG audio";
    return false;
}

static int16_t sample(mad_fixed_t value)
{
    int v = value >> (MAD_F_FRACBITS - 15);
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

static unsigned read_source(int16_t *dst, unsigned count)
{
    if (wv) {
        bool error = false;
        unsigned got = wv_read(dst, count, &error);
        if (error)
            audio_error = "WavPack read failed";
        return got;
    }
    if (container_audio) {
        bool error = false;
        unsigned got = aac_read(dst, count, &error);
        if (error)
            audio_error = "MP4 audio read failed";
        return got;
    }
    if (tracker) {
        bool error = false;
        unsigned got = tracker_read(dst, count, &error);
        if (error)
            audio_error = "Module read failed";
        return got;
    }
    if (midi)
        return midi_read(dst, count);
    if (game) {
        unsigned limit = game_seconds ? rate * game_seconds : UINT_MAX;
        if (position >= limit || gme_track_ended(game))
            return 0;
        if (count > limit - position)
            count = limit - position;
        if (gme_play(game, count * 2, dst)) {
            audio_error = "Game audio failed";
            return 0;
        }
        game_filter(dst, count, plugins.gme_filter);
        return count;
    }
    if (wma) {
        unsigned got = wma_read(dst, count);
        if (wma_error())
            audio_error = "WMA decode failed";
        return got;
    }
    if (tta)
        return tta_read(dst, count);
    if (vorbis) {
        unsigned got = 0;
        while (got < count) {
            int section = 0;
            int bytes = ov_read(&ogg, dst + got * channels, (count - got) * channels * 2, &section);
            if (bytes <= 0) {
                if (bytes < 0)
                    audio_error = "Vorbis read failed";
                break;
            }
            got += bytes / (channels * 2);
        }
        if (channels == 1)
            for (unsigned j = got; j > 0; j--)
                dst[2 * j - 1] = dst[2 * j - 2] = dst[j - 1];
        return got;
    }
    if (!mpeg)
        return wave_read(file, &wave, position, dst, count);
    unsigned i = 0;
    while (i < count) {
        if (pcm_index == synth.pcm.length && !decode())
            break;
        // Consume a run from this MPEG frame before checking the decoder again.
        unsigned n = synth.pcm.length - pcm_index;
        if (!n)
            break;
        if (n > count - i)
            n = count - i;
        const mad_fixed_t *left = synth.pcm.samples[0] + pcm_index;
        if (synth.pcm.channels == 1) {
            for (unsigned j = 0; j < n; j++)
                dst[2 * j] = dst[2 * j + 1] = sample(left[j]);
        } else {
            const mad_fixed_t *right = synth.pcm.samples[1] + pcm_index;
            for (unsigned j = 0; j < n; j++) {
                dst[2 * j] = sample(left[j]);
                dst[2 * j + 1] = sample(right[j]);
            }
        }
        pcm_index += n;
        dst += 2 * n;
        i += n;
    }
    return i;
}

static unsigned read_pcm(int16_t *dst, unsigned count)
{
    if (!trim.length)
        return read_source(dst, count);
    while (trim.skip) {
        if (pcm_index == synth.pcm.length && !decode())
            return 0;
        unsigned n = synth.pcm.length - pcm_index;
        if (!n)
            return 0;
        if (n > trim.skip)
            n = trim.skip;
        pcm_index += n;
        trim.skip -= n;
    }
    if (count > trim_left)
        count = trim_left;
    unsigned got = read_source(dst, count);
    trim_left -= got;
    return got;
}

static void release_pending(void)
{
    if (pending_mp3 && pending_mp3->file)
        fclose(pending_mp3->file);
    free(pending_mp3);
    pending_mp3 = NULL;
}

static void reset_decoder(void);

static bool join_mp3(void)
{
    if (!pending_mp3 || audio_error || trim_left)
        return false;
    PendingMP3 *p = pending_mp3;
    fclose(file);
    file = p->file;
    p->file = NULL;
    first = p->first;
    end = p->end;
    mp3 = p->index;
    trim = p->trim;
    trim_left = trim.length;
    reset_decoder();
    memcpy(compressed, p->data, p->filled);
    feed_mpeg(p->filled, MP3_WINDOW);
    chain.changed = p->id + 1;
    release_pending();
    position = 0;
    if (!decode()) {
        audio_error = "Invalid MPEG audio";
        return false;
    }
    bitrate = frame.header.bitrate;
    return true;
}

int audio_trace(unsigned channel, unsigned x)
{
    return channel < 2 && x < 116 ? effects.trace[channel][x] : 0;
}

unsigned audio_peak(unsigned channel)
{
    unsigned value = effects.peak[channel & 1];
    effects.peak[channel & 1] = 0;
    return value;
}

void audio_plan(const char *path, int id)
{
    const char *ext = path ? strrchr(path, '.') : NULL;
    if (standalone_wave) {
        wave_prepare(&chain, pcm_extension(ext) ? path : NULL, rate, id);
        return;
    }
    if (opus) {
        opus_stage(path, id);
        return;
    }
    if (flac) {
        flac_stage(ext && !strcasecmp(ext, ".flac") ? path : NULL, id);
        return;
    }
    release_pending();
    if (!trim.length || !ext || strcasecmp(ext, ".mp3") || id < 0)
        return;
    PendingMP3 *p = pending_mp3 = calloc(1, sizeof *p);
    if (!p)
        return;
    p->file = fopen(path, "rb");
    if (!p->file || fseek(p->file, 0, SEEK_END))
        goto fail;
    long size = ftell(p->file);
    if (size <= 0 || !mpeg_start(p->file, size, &p->first) || fseek(p->file, p->first, SEEK_SET))
        goto fail;
    p->end = size;
    p->id = id;
    p->filled = fread(p->data, 1, MP3_WINDOW, p->file);
    unsigned n = mp3_first_frame(p->data, p->filled, rate);
    if (!n || ferror(p->file))
        goto fail;
    p->index = mp3_index(p->data, n, p->end - p->first);
    p->trim = mp3_trim(p->data, n, &p->index);
    if (p->trim.length)
        return;
fail:
    release_pending();
}

int audio_changed(void)
{
    int id = chain.changed - 1;
    // A seek in the previous track must never pin timed text in the next one.
    if (id >= 0)
        seek_floor = 0;
    chain.changed = 0;
    return id;
}

static unsigned buffered(int16_t *dst, unsigned count)
{
    if (fast_video) {
        unsigned n = avi && avi_mp3() ? read_source(dst, count)
                     : mkv            ? mkv_read(file, dst, count)
                     : avi            ? avi_read(file, dst, count)
                                      : fv_audio(file, dst, count);
        position += n;
        return n;
    }
    if (standalone_wave)
        return wave_continue(&chain, &file, &wave, &position, dst, count);
    if (opus) {
        unsigned n = opus_continue(&file, &position, &decoded_frames, &chain.changed, dst, count);
        if (opus_track_error())
            audio_error = "Opus read failed";
        return n;
    }
    if (flac)
        return flac_continue(&file, &position, &decoded_frames, &chain.changed, dst, count);
    unsigned n = ahead ? ahead_read(ahead, dst, count) : 0;
    if (ahead)
        sample_reserve(&timing, count, n, final_block || (trim.length && !trim_left));
    if (n < count)
        n += read_pcm(dst + 2 * n, count - n);
    position += n;
    if (n < count && join_mp3()) {
        unsigned extra = read_pcm(dst + 2 * n, count - n);
        position += extra;
        n += extra;
    }
    return n;
}

// Manual mode keeps file access and decoding out of interrupt handlers.
static mm_word fill(mm_word count, mm_addr buffer, mm_stream_formats format)
{
    (void)format;
    stack_sample();
    unsigned got = 0;
    if (!paused && !eof) {
        if (rate <= 32768) {
            got = buffered(buffer, count);

        } else {
            // Maxmod accepts up to 32768 Hz. Average adjacent stereo pairs.
            static int16_t pairs[1024];
            int16_t *dst = buffer;
            while (got < count) {
                unsigned n = count - got > 256 ? 256 : count - got;
                unsigned samples = buffered(pairs, n * 2);

                for (unsigned i = 0; i + 1 < samples; i += 2) {
                    *dst++ = (pairs[2 * i] + pairs[2 * i + 2]) / 2;
                    *dst++ = (pairs[2 * i + 1] + pairs[2 * i + 3]) / 2;
                    got++;
                }
                if (samples < n * 2)
                    break;
            }
        }
        if (got < count) {
            eof = true;
            if (ferror(file) ||
                (!wv && !fast_video && !wma && !container_audio && !tracker && !midi && !game &&
                 !mpeg &&
                 position <
                     ((vorbis || flac || opus || tta) ? decoded_frames : wave.bytes / wave.stride)))
                audio_error = "Audio read failed";
        }
    }
    if (paused && note_ready())
        got = note_pcm(buffer, count, stream.sampling_rate);
    if (!movie && got)
        music_process(&effects, buffer, got, prefs.eq, prefs.meters, stream.sampling_rate);
    if (!movie && got)
        mix_pcm(&live_mix, buffer, got, stream.sampling_rate);
    if (spectrum.active && got)
        spectrum_push(&spectrum, buffer, got);
    if (output_side && !movie)
        car_channels(buffer, got, output_side);
    if (got < count)
        memset((char *)buffer + got * 4, 0, (count - got) * 4);
    if (eof)
        drained += count - got;
    return count;
}

void audio_close(void)
{
    if (running)
        mmStreamClose();
    release_pending();
    trim = (Mp3Trim){0};
    trim_left = 0;
    wave_cancel(&chain);
    standalone_wave = false;
    free(ahead);
    ahead = NULL;
    effects = (MusicFX){0};
    wv_close();
    wv = false;
    if (container_audio)
        aac_close();
    container_audio = false;
    if (tracker)
        tracker_close();
    tracker = false;
    if (midi)
        midi_close();
    midi = false;
    if (mpeg) {
        mad_frame_finish(&frame);
        mad_stream_finish(&input);
    }
    if (game) {
        gme_delete(game);
        game = NULL;
    }
    track = tracks = 0;
    if (wma)
        wma_close();
    wma = false;
    if (opus) opus_track_close();
    opus = false;
    if (tta)
        tta_close();
    tta = false;
    if (flac) {
        flac_end();
        flac = false;
    }
    if (vorbis)
        ov_clear(&ogg);
    vorbis = false;
    if (file)
        fclose(file);
    file = NULL;
    mkv = avi = fast_video = false;
    running = mpeg = movie = paused = eof = final_block = false;
    rate = position = drained = pcm_index = seek_floor = 0;
    mp3 = (Mp3Index){0};
}

static void start(void)
{
    if (prefs.extra_buffer && mpeg && !movie)
        ahead = calloc(1, sizeof *ahead);
    stream = (mm_stream){.sampling_rate = rate > 32768 ? rate / 2 : rate,
                         .buffer_length =
                             (plugins.slow_disk || (!movie && prefs.extra_buffer)) ? 8192 : 4096,
                         .callback = fill,
                         .format = MM_STREAM_16BIT_STEREO,
                         .timer = MM_TIMER0,
                         .manual = true};
    timing = (StreamStats){.budget = (uint64_t)stream.buffer_length * (BUS_CLOCK / 64) /
                                     stream.sampling_rate};
    mmStreamOpen(&stream);
    mmStreamVolume(volume);
    running = true;
}

static void reset_decoder(void)
{
    if (mpeg) {
        mad_frame_finish(&frame);
        mad_stream_finish(&input);
    }
    mpeg = true;
    mad_stream_init(&input);
    mad_frame_init(&frame);
    mad_synth_init(&synth);
    final_block = false;
}

static bool reset_mpeg(unsigned offset, bool align)
{
    reset_decoder();
    if (align) {
        unsigned bytes = mp3_seek_window(file, offset, end, rate, compressed);
        if (!bytes)
            return false;
        feed_mpeg(bytes, MP3_WINDOW);
    } else if (fseek(file, offset, SEEK_SET))
        return false;
    return decode();
}

bool audio_open(const char *path) { return audio_music_open(path, false); }

bool audio_music_open(const char *path, bool start_paused)
{
    audio_close();
    paused = start_paused;
    audio_error = NULL;
    file = fopen(path, "rb");
    if (!file) {
        audio_error = "Cannot open audio";
        return false;
    }
    const char *ext = strrchr(path, '.');
    if (ext && (!strcasecmp(ext,".mkv")||!strcasecmp(ext,".webm"))) {
        if (!mkv_length())
            goto fail;
        movie = mkv = fast_video = true;
        rate = mkv_rate();
        decoded_frames = mkv_length();
    } else if (ext && !strcasecmp(ext, ".avi")) {
        if (!avi_length())
            goto fail;
        movie = avi = fast_video = true;
        rate = avi_rate();
        decoded_frames = avi_length();
        if (avi_mp3()) {
            reset_decoder();
            if (!decode() || frame.header.layer != MAD_LAYER_III) {
                audio_error = "Check AVI MP3 audio";
                goto fail;
            }
        }
    } else if (ext && !strcasecmp(ext, ".fv")) {
        if (!fv_length())
            goto fail;
        movie = fast_video = true;
        rate = FV_RATE;
        decoded_frames = fv_length();
    } else if (ext && !strcasecmp(ext, ".wv")) {
        if (!wv_open(path, &rate, &decoded_frames)) {
            audio_error = "Requires lossless PCM WavPack";
            goto fail;
        }
        wv = true;
    } else if (aac_file(ext)) {
        if (!aac_open(file, &rate)) {
            audio_error = "Requires AAC-LC or 16-bit ALAC";
            goto fail;
        }
        container_audio = true;
    } else if (tracker_file(ext)) {
        if (!tracker_open(file, isDSiMode())) {
            audio_error = "Invalid or oversized module";
            goto fail;
        }
        tracker = true;
        rate = plugins.frequency;
    } else if (ext && (!strcasecmp(ext, ".mid") || !strcasecmp(ext, ".midi"))) {
        audio_error = midi_open(path, isDSiMode());
        if (audio_error)
            goto fail;
        midi = true;
        rate = MIDI_RATE;
    } else if (game_extension(ext)) {
        if (!open_game(file, ext)) {
            if (!audio_error)
                audio_error = "Cannot decode game music";
            goto fail;
        }
    } else if (ext && (!strcasecmp(ext, ".wma") || !strcasecmp(ext, ".asf"))) {
        if (!wma_open(file, &rate, &decoded_frames)) {
            audio_error = "Unsupported WMA stream";
            goto fail;
        }
        wma = true;
    } else if (ext &&
               (!strcasecmp(ext, ".opus") || (!strcasecmp(ext, ".ogg") && opus_identify(file)))) {
        if (!opus_track_open(file, &rate, &decoded_frames)) {
            audio_error = "Unsupported Opus stream";
            goto fail;
        }
        opus = true;
    } else if (ext && !strcasecmp(ext, ".tta")) {
        if (!tta_open(file, &rate, &decoded_frames)) {
            audio_error = "Requires 8/16/24-bit TTA1";
            goto fail;
        }
        tta = true;
    } else if (ext && !strcasecmp(ext, ".flac")) {
        if (!flac_begin(file, plugins.accurate_flac, &rate, &decoded_frames)) {
            audio_error = "Cannot decode FLAC stream";
            goto fail;
        }
        flac = true;
    } else if (ext && !strcasecmp(ext, ".ogg")) {
        if (fseek(file, 0, SEEK_END) || !open_ogg(0, ftell(file))) {
            audio_error = "Check Ogg Vorbis stream";
            goto fail;
        }
    } else if (pcm_extension(ext)) {
        if (!wave_open(file, &wave)) {
            audio_error = "Check PCM format or header";
            goto fail;
        }
        standalone_wave = true;
        rate = wave.rate;
    } else {
        if (fseek(file, 0, SEEK_END))
            goto fail;
        long size = ftell(file);
        if (size < 10) {
            audio_error = "Audio file too short";
            goto fail;
        }
        end = size;
        first = 0;
        if (ext && !strcasecmp(ext, ".dpg")) {
            uint32_t h[7];
            rewind(file);
            if (fread(h, 1, sizeof(h), file) != sizeof(h) || h[5] >= end || h[6] > end - h[5])
                goto fail;
            first = h[5];
            remaining = h[6];
            end = first + remaining;
            movie = true;
            unsigned char magic[4];
            if (remaining < 4 || fseek(file, first, SEEK_SET) || fread(magic, 1, 4, file) != 4)
                goto fail;
            if (!memcmp(magic, "RIFF", 4)) {
                if (!wave_open_range(file, &wave, first, remaining)) {
                    audio_error = "Check DPG PCM audio";
                    goto fail;
                }
                rate = wave.rate;
                start();
                return true;
            }
            if (!memcmp(magic, "OggS", 4)) {
                if (!open_ogg(first, remaining)) {
                    audio_error = "Check DPG Vorbis audio";
                    goto fail;
                }
                start();
                return true;
            }
        } else if (!mpeg_start(file, end, &first)) {
            audio_error = "Invalid MPEG audio";
            goto fail;
        }
        if (first >= end || !reset_mpeg(first, false)) {
            if (movie)
                audio_error = "Check DPG MPEG audio";
            else if (!audio_error)
                audio_error = "Invalid MPEG audio";
            goto fail;
        }
        rate = synth.pcm.samplerate;
        bitrate = frame.header.bitrate;
        if (!movie && frame.header.layer == MAD_LAYER_III && input.this_frame == compressed &&
            input.next_frame && input.next_frame > compressed)
            mp3 = mp3_index(compressed, input.next_frame - compressed, end - first);
        if (prefs.gapless && mp3.samples) {
            trim = mp3_trim(compressed, input.next_frame - compressed, &mp3);
            trim_left = trim.length;
        }
        if (!bitrate || rate < 8000 || rate > 48000) {
            audio_error = !bitrate ? "Missing MPEG bitrate" : "MPEG audio needs 8-48 kHz";
            goto fail;
        }
    }
    start();
    return true;
fail:
    if (file && ferror(file))
        audio_error = "Audio read failed";
    audio_close();
    if (!audio_error)
        audio_error = "Unsupported or damaged audio";
    return false;
}

unsigned audio_seconds(void) { return rate ? position / rate : 0; }
unsigned audio_length(void)
{
    if (wv)
        return ((uint64_t)decoded_frames + rate - 1) / rate;
    if (container_audio)
        return aac_length();
    if (tracker)
        return tracker_length();
    if (midi)
        return midi_length();
    if (game)
        return game_seconds;
    if (fast_video)
        return ((uint64_t)decoded_frames + rate - 1) / rate;
    if (vorbis || flac || opus || tta || wma)
        return decoded_frames / rate;
    if (trim.length)
        return trim.length / rate;
    if (mp3.samples)
        return mp3.samples / rate;
    return mpeg ? (uint64_t)(end - first) * 8 / bitrate : wave.bytes / wave.stride / rate;
}

// Stable records a sample frame for WAV and a decoder byte offset for MP3.
// Use the same time-to-byte table as manual seeks, including VBR tracks.
unsigned audio_stock_seconds(unsigned offset)
{
    if (standalone_wave && rate)
        return offset / rate;
    if (!mpeg || movie || frame.header.layer != MAD_LAYER_III || offset <= first || offset > end)
        return 0;
    // The original decoder reports the end of its 8 KiB input window.
    // Resume at the earlier edge to avoid skipping music still in that window.
    offset -= first;
    offset = offset > 8192 ? offset - 8192 : 0;
    if (!mp3.samples)
        return bitrate ? (uint64_t)offset * 8 / bitrate : 0;
    unsigned lo = 0, hi = audio_length();
    while (lo < hi) {
        unsigned mid = lo + (hi - lo + 1) / 2;
        if (mp3_offset(&mp3, mid * rate) <= offset)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

static bool seek_compressed(unsigned target)
{
    unsigned skip = 0;
    uint64_t offset = (uint64_t)target * bitrate / 8;
    if (mp3.samples)
        offset = mp3_offset(&mp3, position);
    else if (movie && frame.header.layer == MAD_LAYER_II)
        offset = dpg_mp2_offset(position, rate, bitrate, &skip);
    if (offset >= end - first)
        return false;
    bool align = !movie && frame.header.layer == MAD_LAYER_III && offset;
    if (movie)
        remaining = end - first - offset;
    if (!reset_mpeg(first + offset, align))
        return false;
    if (trim.length) {
        trim.skip = offset ? 0 : mp3_trim(compressed, input.next_frame - compressed, &mp3).skip;
        trim_left = position < trim.length ? trim.length - position : 0;
    }
    while (skip && skip >= synth.pcm.length) {
        if (!synth.pcm.length)
            return false;
        skip -= synth.pcm.length;
        if (!decode())
            return false;
    }
    pcm_index = skip;
    return true;
}

static bool seek_avi(unsigned sample)
{
    if (!avi_mp3())
        return avi_seek(file, sample);
    unsigned pre = sample > rate / 2 ? rate / 2 : sample;
    if (!avi_seek(file, sample - pre))
        return false;
    reset_decoder();
    if (!decode())
        return false;
    while (pre >= synth.pcm.length) {
        if (!synth.pcm.length)
            return false;
        pre -= synth.pcm.length;
        if (!decode())
            return false;
    }
    pcm_index = pre;
    return true;
}
void audio_seek(int seconds)
{
    int target = (int)audio_seconds() + seconds;
    int length = audio_length();
    if (!length)
        return;
    if (target >= length)
        target = length - 1;
    if (target < 0)
        target = 0;
    eof = false;
    drained = 0;
    timing.armed = timing.primed = false;
    if (ahead)
        ahead->head = ahead->used = 0;
    effects = (MusicFX){0};
    position = (unsigned)target * rate;
    seek_floor = position;
    bool ok = wv                ? wv_seek(position)
              : mkv             ? mkv_seek(position)
              : avi             ? seek_avi(position)
              : fast_video      ? fv_seek(file, target, &position)
              : container_audio ? aac_seek(target)
              : tracker         ? tracker_seek(target)
              : midi            ? midi_seek(target)
              : game            ? !gme_seek(game, target * 1000L)
              : wma             ? wma_seek(position)
              : opus            ? opus_track_seek(position)
              : tta             ? tta_seek(position)
              : flac            ? flac_jump(position)
              : vorbis          ? !ov_pcm_seek(&ogg, position)
              : mpeg            ? seek_compressed(target)
                                : !fseek(file, wave.start + position * wave.stride, SEEK_SET);
    if (fast_video)
        seek_floor = position;
    if (!ok) {
        audio_error = "Seek failed";
        eof = true;
        drained = stream.buffer_length;
    }
}

int audio_reserve(void) { return ahead ? (int)ahead->used : -1; }
void audio_pause(void) { paused = !paused; }
void audio_volume(int delta)
{
    int v = (int)volume + delta;
    volume = v < 0 ? 0 : v > 127 ? 127 : v;
    mmStreamVolume(volume);
}

bool audio_update(void)
{
    if (!running)
        return false;
    sample_stream(&timing, systemCounterGetTicks(), paused || eof);
    uint64_t before = meter_now();
    mmStreamUpdate();
    METER(update_us, before);
    if (ahead && !paused && !eof && !audio_error && !final_block)
        ahead_fill(ahead, read_pcm);
    return !audio_finished();
}

bool audio_finished(void)
{
    return drained >= stream.buffer_length;
}

unsigned audio_milliseconds(void)
{
    return dpg_elapsed(position, rate, stream.buffer_length, drained, seek_floor);
}

bool game_step(int delta)
{
    int next = (int)track + delta;
    if (!game || next < 0 || next >= (int)tracks)
        return false;
    if (gme_start_track(game, next)) {
        audio_error = "Track unavailable";
        eof = true;
        drained = stream.buffer_length;
    } else {
        track = next;
        position = drained = seek_floor = 0;
        eof = false;
    }
    return true;
}
