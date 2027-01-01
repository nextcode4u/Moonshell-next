#include "stable.h"
#include "order.h"
#include <string.h>
#include <strings.h>

// Confirmed with 2.10 Stable saves. Older FishShell layouts have different offsets.
enum { STATE_BYTES = 2048, SKIN = 24, FOLDER_PATH = 552, SELECTED = 1064, LIST_MODE = 1584 };

static bool local_name(const unsigned char *bytes, char *out, bool path)
{
    uint16_t units[256];
    for (int i = 0; i < 256; ++i)
        units[i] = bytes[2 * i] | (bytes[2 * i + 1] << 8);
    if (!path_from_utf16(units, out))
        return false;
    if (path && out[0] != '/')
        return false;
    for (const unsigned char *p = (unsigned char *)out; *p; ++p)
        if (*p < 32 || *p == ':' || *p == '\\' || (*p == '/' && !path))
            return false;
    const char *s = out + path;
    while (*s) {
        size_t n = strcspn(s, "/");
        if (!n || (n == 1 && s[0] == '.') || (n == 2 && !strncmp(s, "..", 2)))
            return false;
        s += n;
        if (*s)
            ++s;
    }
    return true;
}

// These offsets were compared on independent saves made with Stable.
// Skip out-of-range fields instead of applying arbitrary bytes as options.
static unsigned word(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void import_controls(Preferences *p, const unsigned char *data)
{
    if (data[5] <= 1)
        p->boot_check = data[5];
    if (data[6] <= 1)
        p->menu_click = data[6];
    unsigned music = word(data + 12), video = word(data + 16);
    // Do not carry the old player's above-unity amplification into Next.
    if (music <= 96)
        p->music = music < 64 ? (music * 127 + 32) / 64 : 127;
    if (video <= 96)
        p->movie = video < 64 ? (video * 127 + 32) / 64 : 127;
    if (data[538] <= 1)
        p->clock_twelve = !data[538];
    static const unsigned play_modes[] = {REPEAT_ONE, REPEAT_ALL, SHUFFLE};
    if (data[1585] < 3)
        p->order = play_modes[data[1585]];
    if (data[1586] <= 1)
        p->lock_folder = data[1586];
    if (data[1587] <= 1)
        p->hide_extensions = data[1587];
    if (data[1589] <= 1)
        p->hide_nds = data[1589];
    if (data[1591] <= 1)
        p->hide_sizes = !data[1591];
    if (data[1593] < 3)
        p->clock_style = data[1593];
    if (data[1594] < 3)
        p->clock_background = data[1594];
    unsigned delay = word(data + 1596);
    if (!data[1592])
        p->clock_delay = 0;
    else if (data[1592] == 1 && (delay == 5 || delay == 10 || delay == 30 || delay == 60))
        p->clock_delay = delay;
    if (data[1611] <= 1)
        p->hide_thumbnails = !data[1611];
    if (data[1612] <= 1)
        p->hide_covers = !data[1612];
    if (data[1613] <= 1)
        p->hide_archive = data[1613];
    if (data[1614] <= 1)
        p->show_hidden = !data[1614];
    if (data[1615] <= 1)
        p->hide_system = data[1615];
    if (data[1616] <= 1)
        p->hide_readonly = data[1616];
}

bool stable_read(FILE *state, FILE *language, Preferences *p, StableLocation *location)
{
    unsigned char data[STATE_BYTES];
    location->folder[0] = location->selection[0] = 0;
    if (!state || fread(data, 1, sizeof data, state) != sizeof data || fgetc(state) != EOF ||
        ferror(state) || memcmp(data, "\x09\x00\x09\x02", 4) || data[LIST_MODE] > 1)
        return false;
    char path[MEDIA_PATH];
    if (local_name(data + SKIN, path, true)) {
        const char *ext = strrchr(path, '.');
        if (ext && !strcasecmp(ext, ".skn"))
            strcpy(p->skin, path);
    }
    p->double_rows = data[LIST_MODE];
    import_controls(p, data);
    if (!local_name(data + FOLDER_PATH, location->folder, true))
        location->folder[0] = 0;
    if (!local_name(data + SELECTED, location->selection, false))
        location->selection[0] = 0;
    static const char codes[][4] = {"000", "004", "101", "002", "003", "005", "006", "009",
                                    "008", "866", "932", "933", "936", "949", "950"};
    char id[3];
    if (language && fread(id, 1, 3, language) == 3 && fgetc(language) == EOF && !ferror(language)) {
        for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; ++i)
            if (!memcmp(id, codes[i], 3))
                p->language = i;
    }
    return true;
}

bool stable_load(Preferences *p, StableLocation *location)
{
    FILE *state = fopen("/moonshl2/internal/moonshl2.dat", "rb");
    if (!state)
        return false;
    FILE *lang = fopen("/moonshl2/language.set", "rb");
    bool ok = stable_read(state, lang, p, location);
    if (lang)
        fclose(lang);
    fclose(state);
    return ok;
}
