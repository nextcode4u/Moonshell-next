#include "stable.h"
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
