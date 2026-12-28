// Verify each original key independently. A correct default alone cannot pass.
#include "../source/plugins.h"
#include <assert.h>
#include <string.h>

static unsigned checks;
static void parse(const char *section, const char *key, const char *value)
{
    FILE *f = tmpfile();
    assert(f && fprintf(f, "[%s]\r\n%s=%s\r\n", section, key, value) > 0);
    rewind(f);
    plugins_read(f);
    fclose(f);
}

#define CHECK(group, key, field, value, expected)                                                  \
    do {                                                                                           \
        plugins.field = !(expected);                                                               \
        parse("Unrelated", #key, #value);                                                          \
        assert(plugins.field == !(expected));                                                      \
        parse(#group, #key, #value);                                                               \
        assert(plugins.field == (expected));                                                       \
        checks++;                                                                                  \
    } while (0)

int main(int argc, char **argv)
{
    CHECK(System, DetailsDebugLog, debug_log, 1, 1);
    CHECK(System, UseGBACartForSwapMemory, expansion, 1, 1);
    CHECK(System, VRAMCacheEnabled, cache_wall, 1, 1);
    CHECK(DiskAdapter, SlowDiskAccess, slow_disk, 1, 1);
    CHECK(DiskAdapter, CheckDiskType1, disk_verbose, 1, 1);
    CHECK(DiskAdapter, Ignore16bitReadTest, disk_skip_half, 1, 1);
    CHECK(DiskAdapter, AutoDetect1632bitsReadAccessMode, disk_auto, 1, 1);
    CHECK(DiskAdapter, AlwaysDisabledCheckDisk, disk_off, 1, 1);
    CHECK(KeyRepeat, DelayCount, repeat_delay, 37, 37);
    CHECK(KeyRepeat, RateCount, repeat_rate, 13, 13);
    CHECK(PlayList, IgnoreComplexDecoderFlag, full_draw, 1, 1);
    CHECK(PlayList, IgnorePlayMode_AlwaysOne_FromUserRequest, manual_order, 1, 1);
    CHECK(FileList, CarSupplyMode, car_supply, 1, 1);
    CHECK(FileList, SwapTopBottomDisplay, swap_browser, 1, 1);
    CHECK(FileList, PowerOffTimerWhileNoInput, idle_seconds, 99, 99);
    CHECK(FileList, WhenMusicShowMP3Cnt, folder_player, 0, 1);
    CHECK(GMEPlugin, ReverbLevel, gme_reverb, 85, 85);
    CHECK(GMEPlugin, SimpleLPF, gme_filter, 2, 2);
    CHECK(GMEPlugin, DefaultLengthSec, game_seconds, 89, 89);
    CHECK(GMEPlugin, NSF_EnabledMultiTrack, nsf_multi, 0, 0);
    CHECK(GMEPlugin, GBS_EnabledMultiTrack, gbs_multi, 0, 0);
    CHECK(GMEPlugin, AY_EnabledMultiTrack, ay_multi, 0, 0);
    CHECK(GMEPlugin, KSS_EnabledMultiTrack, kss_multi, 0, 0);
    CHECK(GMEPlugin, HES_MaxTrackNumber, hes_tracks, 37, 37);
    CHECK(SPCPlugin, DefaultLengthSec, spc_seconds, 196, 196);
    CHECK(M4APlugin, ExtMP4isProcessedAsM4A, mp4, 0, 0);
    CHECK(M4APlugin, Ext3GPisProcessedAsM4A, three_gp, 1, 1);
    CHECK(M4APlugin, ArtWorkBGColor, background, 0123ab, 0x0123ab);
    CHECK(MikModPlugin, MaxVoiceCount, voices, 23, 23);
    CHECK(MikModPlugin, Flag_Interpolate, interpolate, 0, 0);
    CHECK(MikModPlugin, Flag_Surround, surround, 0, 0);
    CHECK(MikModPlugin, Flag_HQMixer, hq, 1, 1);
    CHECK(MikModPlugin, Channels, channels, 2, 2);
    CHECK(MikModPlugin, Frequency, frequency, 11025, 11025);
    CHECK(MIDPlugin, ShowEventMessage, midi_events, 1, 1);
    CHECK(MIDPlugin, MaxVoiceCount, midi_voices, 16, 16);
    CHECK(MIDPlugin, GenVolume, midi_volume, 111, 111);
    CHECK(MIDPlugin, ReverbFactor_ToneMap, midi_tone, 50, 50);
    CHECK(MIDPlugin, ReverbFactor_DrumMap, midi_drum, 34, 34);
    CHECK(MIDPlugin, ShowInfomationMessages, midi_info, 1, 1);
    CHECK(FLACPlugin, AcculacySeeking, accurate_flac, 1, 1);
    CHECK(TextPlugin, AlwayUseTextEditor, edit_text, 1, 1);
    assert(checks == 42);
    if (argc == 2) {
        FILE *f = fopen(argv[1], "rb");
        assert(f);
        plugins_read(f);
        fclose(f);
        assert(plugins.expansion && plugins.cache_wall && !plugins.debug_log);
        assert(!plugins.disk_off && !plugins.disk_skip_half && !plugins.slow_disk &&
               !plugins.disk_verbose && !plugins.disk_auto);
        assert(!plugins.car_supply && plugins.idle_seconds == 3600 && !plugins.swap_browser);
        assert(plugins.repeat_delay == 40 && plugins.repeat_rate == 10 && plugins.folder_player);
        assert(!plugins.full_draw && !plugins.manual_order && plugins.gme_reverb == 64 &&
               plugins.gme_filter == 1 && plugins.game_seconds == 90 && plugins.spc_seconds == 180);
        assert(plugins.nsf_multi && plugins.gbs_multi && plugins.ay_multi && plugins.kss_multi &&
               plugins.hes_tracks == 32 && plugins.mp4 && !plugins.three_gp &&
               plugins.background == 0x808080);
        assert(plugins.voices == 32 && plugins.interpolate && plugins.surround && !plugins.hq &&
               plugins.channels == 2 && plugins.frequency == 32768 && !plugins.midi_events);
        assert(plugins.midi_voices == 32 && plugins.midi_volume == 100 && plugins.midi_tone == 64 &&
               plugins.midi_drum == 48 && plugins.midi_info && !plugins.accurate_flac &&
               !plugins.edit_text);
    }
    printf("PASS %u Stable INI keys and section isolation%s\n", checks,
           argc == 2 ? " plus original defaults" : "");
}
