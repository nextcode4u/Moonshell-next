#include "../source/plugins.h"
#include <assert.h>
int main(void)
{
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
    rewind(f);
    plugins_read(f);
    fclose(f);
    assert(!plugin_extension(".MP4") && plugin_extension(".3GP") && plugin_extension(".m4a"));
    assert(plugins.spc_seconds == 75);
    assert(plugins.background == 0x2abc09 && plugins.frequency == 16000);
    assert(plugins.channels == 1 && plugins.voices == 18 && !plugins.surround);
    assert(!plugins.interpolate && plugins.hq);
    puts("PASS ten legacy SPC, M4A and MikMod settings, invalid values and section isolation");
}
