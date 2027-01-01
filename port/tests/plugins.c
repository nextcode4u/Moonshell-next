#include "../source/game_filter.h"
#include "../source/plugins.h"
#include <assert.h>
#include <string.h>
static void buttons(const char *text, const char *expected, bool legacy)
{
    FILE *f = tmpfile();
    assert(f);
    fputs(text, f);
    rewind(f);
    plugins_read(f);
    fclose(f);
    assert(plugins.invalid_buttons == (expected == NULL));
    assert(plugins.legacy_buttons == legacy);
    if (expected)
        assert(!strcmp(plugins.startup_buttons, expected));
}
static void check_buttons(void)
{
    buttons("[system]\r\nPassword=6217\r\n", "UB>X", true);
    buttons("[SYSTEM]\nPassword=-1985232604\n", "BXYSTUD>", true);
    buttons("[SYSTEM]\nPassword=2309734692\n", "BXYSTUD>", true);
    buttons("[System]\nPassword=1193046\n", "UD<>LR", true);
    buttons("[System]\nPassword=1\n", "U", true);
    buttons("[System]\nPassword=0\n", "", false);
    buttons("[System]\nPassword=7\n", NULL, false);
    buttons("[System]\nPassword=256\n", NULL, false);
    buttons("[System]\nPassword=4294967297\n", NULL, false);
    buttons("[System]\nPassword=-2147483649\n", NULL, false);
    buttons("[System]\nPassword=1a\n", NULL, false);
    buttons("[System]\nPassword=6217\nStartupButtons=ABXY\n", "ABXY", false);
    buttons("[System]\nStartupButtons=ABXY\nPassword=6217\n", "ABXY", false);
    buttons("[Other]\nPassword=6217\n", "", false);
    puts("PASS SetPassword numeric input, all buttons, zero, malformed input and Next overrides");
}
int main(void)
{
    check_buttons();
    assert(!plugins.expansion && !plugins.internal_ipk && !plugins.player_choice);
    assert(plugin_extension(".mp4") && !plugin_extension(".3gp"));
    FILE *f = tmpfile();
    assert(f);
    fputs("[M4APlugin]\r\nExtMP4isProcessedAsM4A=0\nExt3GPisProcessedAsM4A=1\n"
          "ArtWorkBGColor=2aBC09\nArtWorkBGColor=bad\n"
          "[MikModPlugin]\nFrequency = 16000 ; test\nChannels=1\nMaxVoiceCount=18\n"
          "Flag_Surround=0\nFlag_Interpolate=0\nFlag_HQMixer=1\nFrequency=0\n"
          "Channels=3\nMaxVoiceCount=9999999999999\n[Other]\nFrequency=32000\n",
          f);
    fputs("[SPCPlugin]\nDefaultLengthSec=75\nDefaultLengthSec=999999\n", f);
    fputs("[KeyRepeat]\nDelayCount=40\nRateCount=10\nRateCount=0\n[MIDPlugin]\nMaxVoiceCount="
          "4\nGenVolume=85\nGenVolume=500\n[GMEPlugin]\nDefaultLengthSec=90\nNSF_EnabledMultiTrack="
          "0\nGBS_EnabledMultiTrack=0\nAY_EnabledMultiTrack=0\nKSS_EnabledMultiTrack=0\nHES_"
          "MaxTrackNumber=32\n",
          f);
    fputs("[System]\nUseInternalIPK=1\nUseInternalIPK=5\nUseSlot2RAM=1\nUseSlot2RAM="
          "2\nChildrenMode=1\nChildrenMode=2\n[Other]\nChildrenMode=0\n",
          f);
    fputs("[FileList]\nWhenMusicShowMP3Cnt=0\n[TextPlugin]\nAlwayUseTextEditor=1\n[DiskAdapter]"
          "\nSlowDiskAccess=1\n[Other]\nSlowDiskAccess=0\n",
          f);
    fputs("[System]\nStartupButtons=ABXYLR\nStartupButtons=A\nStartupButtons=ABCD\n"
          "[PlayList]\nIgnorePlayMode_AlwaysOne_FromUserRequest=1\n",
          f);
    fputs("[GMEPlugin]\nReverbLevel=64\nSimpleLPF=2\nReverbLevel=129\nSimpleLPF=3\n", f);
    fputs("[FileList]\nCarSupplyMode=1\nCarSupplyMode=3\nSwapTopBottomDisplay="
          "1\nSwapTopBottomDisplay=7\n"
          "PowerOffTimerWhileNoInput=210\nPowerOffTimerWhileNoInput=99999\n",
          f);
    fputs("[MIDPlugin]\nShowInfomationMessages=1\nShowEventMessage=1\n"
          "ReverbFactor_ToneMap=64\nReverbFactor_DrumMap=48\nReverbFactor_ToneMap=128\n"
          "ShowEventMessage=2\n[Other]\nReverbFactor_DrumMap=2\n",
          f);
    fputs("[System]\nUseGBACartForSwapMemory=0\nVRAMCacheEnabled=1\nVRAMCacheEnabled="
          "9\nDetailsDebugLog=1\n[DiskAdapter]\n"
          "CheckDiskType1=1\nIgnore16bitReadTest=1\nAutoDetect1632bitsReadAccessMode=1\n"
          "AlwaysDisabledCheckDisk=1\nCheckDiskType1=2\n[PlayList]\nIgnoreComplexDecoderFlag=1\n",
          f);
    fputs("[FLACPlugin]\nAcculacySeeking=1\nAcculacySeeking=9\n", f);
    rewind(f);
    plugins_read(f);
    assert(plugins.cache_wall && plugins.car_supply);
    assert(plugins.disk_verbose && plugins.disk_skip_half && plugins.disk_auto && plugins.disk_off);
    assert(plugins.expansion && plugins.full_draw && plugins.debug_log && plugins.accurate_flac);
    assert(plugins.midi_info && plugins.midi_events && plugins.midi_tone == 64 &&
           plugins.midi_drum == 48);
    assert(plugins.swap_browser && plugins.idle_seconds == 210);
    assert(plugins.gme_reverb == 64 && plugins.gme_filter == 2);
    int16_t light[] = {0, 0, 400, -400, 0, 0}, heavy[] = {0, 0, 400, -400, 0, 0};
    game_filter(NULL, 0, 1);
    game_filter(light, 3, 0);
    assert(light[2] == 400 && light[3] == -400);
    game_filter(light, 3, 1);
    game_filter(heavy, 3, 2);
    assert(light[2] == 300 && light[3] == -300 && light[4] == 75 && light[5] == -75);
    assert(heavy[2] == 200 && heavy[3] == -200 && heavy[4] == 100 && heavy[5] == -100);
    fclose(f);
    assert(!plugin_extension(".MP4") && plugin_extension(".3GP") && plugin_extension(".m4a"));
    assert(plugins.internal_ipk && plugins.expansion && plugins.children && plugins.edit_text &&
           plugins.folder_player && plugins.player_choice && plugins.slow_disk);
    assert(plugins.manual_order && !strcmp(plugins.startup_buttons, "ABXYLR"));
    assert(plugins.repeat_delay == 40 && plugins.repeat_rate == 10);
    assert(plugins.midi_volume == 85 && plugins.midi_voices == 4 && plugins.game_seconds == 90);
    assert(plugin_tracks(".NsF", 10) == 1 && plugin_tracks(".gbs", 5) == 1);
    assert(plugin_tracks(".ay", 2) == 1 && plugin_tracks(".KSS", 3) == 1);
    assert(plugin_tracks(".hes", 48) == 32 && plugin_tracks(".hes", 3) == 3);
    assert(plugin_tracks(".vgm", 7) == 7 && !plugin_tracks(".nsf", 0));
    assert(plugins.spc_seconds == 75);
    assert(plugins.background == 0x2abc09 && plugins.frequency == 16000);
    assert(plugins.channels == 1 && plugins.voices == 18 && !plugins.surround);
    assert(!plugins.interpolate && plugins.hq);
    puts("PASS legacy key repeat, MIDI, GME, SPC, M4A and MikMod settings, invalid values and "
         "section isolation");
}
