#include "plugins.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

PluginOptions plugins = {.mp4 = true,
                         .background = 0x808080,
                         .interpolate = true,
                         .surround = true,
                         .channels = 2,
                         .voices = 32,
                         .spc_seconds = 180,
                         .frequency = 22050};

bool plugin_extension(const char *ext)
{
    return ext && (!strcasecmp(ext, ".m4a") || (plugins.mp4 && !strcasecmp(ext, ".mp4")) ||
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

void plugins_read(FILE *f)
{
    PluginOptions options = plugins;
    enum { OTHER, M4A, MODULE, SPC } section = OTHER;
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
            section = !strcasecmp(key, "[SPCPlugin]")      ? SPC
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
        if (section == M4A && !strcasecmp(key, "ArtWorkBGColor")) {
            if (strlen(v) == 6 && strspn(v, "0123456789abcdefABCDEF") == 6)
                options.background = strtoul(v, NULL, 16);
            continue;
        }
        if (strspn(v, "0123456789") != strlen(v))
            continue;
        unsigned long value = strtoul(v, NULL, 10);
        if (section == SPC) {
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
    if (!f)
        f = fopen("/moonshl2/moonshl2.ini", "rb");
    if (!f)
        return;
    plugins_read(f);
    fclose(f);
}

int moonshell_surround(void) { return plugins.surround && plugins.channels == 2; }
