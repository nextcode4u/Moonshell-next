#include "plugins.h"
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <strings.h>

PluginOptions plugins = {.mp4 = true,
                         .background = 0x808080,
                         .interpolate = true,
                         .surround = true,
                         .channels = 2,
                         .voices = 32,
                         .spc_seconds = 180,
                         .frequency = 22050,
                         .repeat_delay = 18,
                         .repeat_rate = 4,
                         .game_seconds = 180,
                         .nsf_multi = true,
                         .gbs_multi = true,
                         .ay_multi = true,
                         .kss_multi = true,
                         .midi_voices = 32,
                         .midi_volume = 100};

unsigned plugin_tracks(const char *ext, unsigned count)
{
    if (!ext || !count)
        return count;
    if (((!strcasecmp(ext, ".nsf") || !strcasecmp(ext, ".nsfe")) && !plugins.nsf_multi) ||
        (!strcasecmp(ext, ".gbs") && !plugins.gbs_multi) ||
        (!strcasecmp(ext, ".ay") && !plugins.ay_multi) ||
        (!strcasecmp(ext, ".kss") && !plugins.kss_multi))
        return 1;
    if (!strcasecmp(ext, ".hes") && plugins.hes_tracks && plugins.hes_tracks < count)
        return plugins.hes_tracks;
    return count;
}

bool plugin_extension(const char *ext)
{
    return ext && (!strcasecmp(ext, ".m4a") ||
                   (plugins.mp4 && (!strcasecmp(ext, ".mp4") || !strcasecmp(ext, ".m4v"))) ||
                   (plugins.three_gp && !strcasecmp(ext, ".3gp")));
}

static char *trim(char *s)
{
    s += strspn(s, " \t");
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = 0;
    return s;
}

// SetPassword writes a Delphi signed decimal integer. Each nonzero digit
// in base sixteen denotes one button. The utility reserves A for confirmation.
static bool legacy_buttons(const char *value, char out[13])
{
    errno = 0;
    char *end;
    long long number = strtoll(value, &end, 10);
    if (errno || end == value || *end || number < INT32_MIN || number > (long long)UINT32_MAX)
        return false;
    uint32_t code = (uint32_t)number;
    unsigned n = 0;
    for (int shift = 28; shift >= 0; shift -= 4) {
        unsigned key = (code >> shift) & 15;
        if (!key && !n)
            continue;
        if (!key || key == 7 || key > 12)
            return false;
        out[n++] = "-UD<>LR-BXYST"[key];
    }
    out[n] = 0;
    return true;
}

void plugins_read(FILE *f)
{
    PluginOptions options = plugins;
    enum {
        OTHER,
        M4A,
        MODULE,
        SPC,
        GME,
        MIDI,
        REPEAT,
        SYSTEM,
        FILES,
        TEXT_PLUGIN,
        PLAYLIST,
        DISK, FLAC
    } section = OTHER;
    bool explicit_pool = false, next_buttons = false;
    options.legacy_buttons = options.invalid_buttons = false;
    options.startup_buttons[0] = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            do
                c = fgetc(f);
            while (c != '\n' && c != EOF);
            section = OTHER;
            continue;
        }
        line[strcspn(line, ";\r\n")] = 0;
        char *key = trim(line);
        if (*key == '[') {
            section = !strcasecmp(key, "[FLACPlugin]")     ? FLAC
                      : !strcasecmp(key, "[PlayList]")       ? PLAYLIST
                      : !strcasecmp(key, "[FileList]")     ? FILES
                      : !strcasecmp(key, "[TextPlugin]")   ? TEXT_PLUGIN
                      : !strcasecmp(key, "[DiskAdapter]")  ? DISK
                      : !strcasecmp(key, "[System]")       ? SYSTEM
                      : !strcasecmp(key, "[KeyRepeat]")    ? REPEAT
                      : !strcasecmp(key, "[GMEPlugin]")    ? GME
                      : !strcasecmp(key, "[MIDPlugin]")    ? MIDI
                      : !strcasecmp(key, "[SPCPlugin]")    ? SPC
                      : !strcasecmp(key, "[M4APlugin]")    ? M4A
                      : !strcasecmp(key, "[MikModPlugin]") ? MODULE
                                                           : OTHER;
            continue;
        }
        char *v = strchr(key, '=');
        if (!v || section == OTHER)
            continue;
        *v++ = 0;
        v = trim(v);
        key = trim(key);
        if (!*v)
            continue;
        if (section == SYSTEM && !strcasecmp(key, "StartupButtons")) {
            size_t n = strlen(v);
            if (!strcmp(v, "0"))
                options.startup_buttons[0] = 0;
            else if (n >= 4 && n < sizeof options.startup_buttons && strspn(v, "ABXYLR") == n)
                memcpy(options.startup_buttons, v, n + 1);
            else
                continue;
            next_buttons = true;
            options.legacy_buttons = options.invalid_buttons = false;
            continue;
        }
        if (section == SYSTEM && !next_buttons && !strcasecmp(key, "Password")) {
            options.invalid_buttons = !legacy_buttons(v, options.startup_buttons);
            options.legacy_buttons = !options.invalid_buttons && options.startup_buttons[0];
            continue;
        }
        if (section == M4A && !strcasecmp(key, "ArtWorkBGColor")) {
            if (strlen(v) == 6 && strspn(v, "0123456789abcdefABCDEF") == 6)
                options.background = strtoul(v, NULL, 16);
            continue;
        }
        if (strspn(v, "0123456789") != strlen(v))
            continue;
        unsigned long value = strtoul(v, NULL, 10);
        if (section == FLAC) {
            if ((!strcasecmp(key, "AcculacySeeking") || !strcasecmp(key, "AccuracySeeking")) &&
                value <= 1)
                options.accurate_flac = value;
        } else if (section == PLAYLIST) {
            if (!strcasecmp(key, "IgnoreComplexDecoderFlag") && value <= 1)
                options.full_draw = value;
            if (!strcasecmp(key, "IgnorePlayMode_AlwaysOne_FromUserRequest") && value <= 1)
                options.manual_order = value;
        } else if (section == FILES) {
            if (!strcasecmp(key, "CarSupplyMode") && value <= 1)
                options.car_supply = value;
            if (!strcasecmp(key, "SwapTopBottomDisplay") && value <= 1)
                options.swap_browser = value;
            if (!strcasecmp(key, "PowerOffTimerWhileNoInput") && value <= 86400)
                options.idle_seconds = value;
            if (!strcasecmp(key, "WhenMusicShowMP3Cnt") && value <= 1) {
                options.folder_player = !value;
                options.player_choice = true;
            }
        } else if (section == TEXT_PLUGIN) {
            if (!strcasecmp(key, "AlwayUseTextEditor") && value <= 1)
                options.edit_text = value;
        } else if (section == DISK) {
            if (value > 1)
                continue;
            if (!strcasecmp(key, "CheckDiskType1"))
                options.disk_verbose = value;
            if (!strcasecmp(key, "Ignore16bitReadTest"))
                options.disk_skip_half = value;
            if (!strcasecmp(key, "AutoDetect1632bitsReadAccessMode"))
                options.disk_auto = value;
            if (!strcasecmp(key, "AlwaysDisabledCheckDisk"))
                options.disk_off = value;
            if (!strcasecmp(key, "SlowDiskAccess") && value <= 1)
                options.slow_disk = value;
        } else if (section == SYSTEM) {
            if (!strcasecmp(key, "VRAMCacheEnabled") && value <= 1)
                options.cache_wall = value;
            if (!strcasecmp(key, "DetailsDebugLog") && value <= 1)
                options.debug_log = value;
            if (!strcasecmp(key, "UseInternalIPK") && value <= 1)
                options.internal_ipk = value;
            if (!explicit_pool && !strcasecmp(key, "UseGBACartForSwapMemory") && value <= 1)
                options.expansion = value;
            if (!strcasecmp(key, "UseSlot2RAM") && value <= 1) {
                explicit_pool = true;
                options.expansion = value;
            }
            if (!strcasecmp(key, "ChildrenMode") && value <= 1)
                options.children = value;
        } else if (section == REPEAT) {
            if (value >= 1 && value <= 120) {
                if (!strcasecmp(key, "DelayCount"))
                    options.repeat_delay = value;
                if (!strcasecmp(key, "RateCount"))
                    options.repeat_rate = value;
            }
        } else if (section == MIDI) {
            if (!strcasecmp(key, "ReverbFactor_ToneMap") && value <= 127)
                options.midi_tone = value;
            if (!strcasecmp(key, "ReverbFactor_DrumMap") && value <= 127)
                options.midi_drum = value;
            if (!strcasecmp(key, "ShowEventMessage") && value <= 1)
                options.midi_events = value;
            if ((!strcasecmp(key, "ShowInfomationMessages") ||
                 !strcasecmp(key, "ShowInformationMessages")) && value <= 1)
                options.midi_info = value;
            if (!strcasecmp(key, "MaxVoiceCount") && value >= 1 && value <= 64)
                options.midi_voices = value;
            if (!strcasecmp(key, "GenVolume") && value <= 200)
                options.midi_volume = value;
        } else if (section == GME) {
            if (!strcasecmp(key, "ReverbLevel") && value <= 128)
                options.gme_reverb = value;
            if (!strcasecmp(key, "SimpleLPF") && value <= 2)
                options.gme_filter = value;
            if (!strcasecmp(key, "DefaultLengthSec") && value <= 86400)
                options.game_seconds = value;
            if (!strcasecmp(key, "HES_MaxTrackNumber") && value >= 1 && value <= 256)
                options.hes_tracks = value;
            if (value > 1)
                continue;
            if (!strcasecmp(key, "NSF_EnabledMultiTrack"))
                options.nsf_multi = value;
            if (!strcasecmp(key, "GBS_EnabledMultiTrack"))
                options.gbs_multi = value;
            if (!strcasecmp(key, "AY_EnabledMultiTrack"))
                options.ay_multi = value;
            if (!strcasecmp(key, "KSS_EnabledMultiTrack"))
                options.kss_multi = value;
        } else if (section == SPC) {
            if (!strcasecmp(key, "DefaultLengthSec") && value <= 86400)
                options.spc_seconds = value;
        } else if (section == M4A) {
            if (value > 1)
                continue;
            if (!strcasecmp(key, "ExtMP4isProcessedAsM4A"))
                options.mp4 = value;
            if (!strcasecmp(key, "Ext3GPisProcessedAsM4A"))
                options.three_gp = value;
        } else {
            if (!strcasecmp(key, "MaxVoiceCount") && value >= 1 && value <= 32)
                options.voices = value;
            if (!strcasecmp(key, "Frequency") && value >= 8000 && value <= 32768)
                options.frequency = value;
            if (!strcasecmp(key, "Channels") && (value == 1 || value == 2))
                options.channels = value;
            if (value > 1)
                continue;
            if (!strcasecmp(key, "Flag_Interpolate"))
                options.interpolate = value;
            if (!strcasecmp(key, "Flag_Surround"))
                options.surround = value;
            if (!strcasecmp(key, "Flag_HQMixer"))
                options.hq = value;
        }
    }
    if (!ferror(f))
        plugins = options;
}

void plugins_load(void)
{
    FILE *f = fopen("/moonshell-next/moonshl2.ini", "rb");
    bool legacy = !f;
    if (legacy)
        f = fopen("/moonshl2/moonshl2.ini", "rb");
    if (!f)
        return;
    plugins_read(f);
    fclose(f);
    // The stock INI requests automatic power-off by default. A separate
    // installation must not opt this player into shutting down the console.
    if (legacy) {
        plugins.idle_seconds = 0;
        plugins.expansion = false;
        plugins.disk_auto = false;
        plugins.car_supply = false;
        plugins.debug_log = false;
    }
}

int moonshell_surround(void) { return plugins.surround && plugins.channels == 2; }
