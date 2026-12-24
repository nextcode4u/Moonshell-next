#include "launch.h"
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
typedef uint16_t u16;
typedef uint32_t u32;
#include "../../source/arm9/source/extlink_filestruct.h"

_Static_assert(sizeof(TExtLinkBody) == 4624, "EXT0 layout changed");

static bool unicode_path(const u16 *src, char *out)
{
    // At most 255 UTF-16 code units. Even three UTF-8 bytes per unit fit.
    for (unsigned i = 0; i < ExtLinkBody_MaxLength; i++) {
        uint32_t c = src[i];
        if (!c) {
            *out = 0;
            return true;
        }
        if (c >= 0xd800 && c <= 0xdfff) {
            if (c >= 0xdc00 || ++i >= ExtLinkBody_MaxLength || src[i] < 0xdc00 || src[i] > 0xdfff)
                return false;
            c = 0x10000 + (c - 0xd800) * 1024 + src[i] - 0xdc00;
        }
        if (c < 128)
            *out++ = c;
        else {
            if (c < 2048)
                *out++ = 0xc0 | (c >> 6);
            else {
                if (c < 65536)
                    *out++ = 0xe0 | (c >> 12);
                else {
                    *out++ = 0xf0 | (c >> 18);
                    *out++ = 0x80 | ((c >> 12) & 63);
                }
                *out++ = 0x80 | ((c >> 6) & 63);
            }
            *out++ = 0x80 | (c & 63);
        }
    }
    return false;
}

bool ext0_read(FILE *f, char path[MEDIA_PATH])
{
    if (!f || fseek(f, 0, SEEK_END) || ftell(f) != (long)sizeof(TExtLinkBody) ||
        fseek(f, 0, SEEK_SET))
        return false;
    TExtLinkBody *record = malloc(sizeof(*record));
    if (!record)
        return false;
    bool ok = false;
    if (fread(record, 1, sizeof(*record), f) == sizeof(*record) && record->ID == ExtLinkBody_ID) {
        const char *alias = record->DataFullPathFilenameAlias;
        if (record->DataFullPathFilenameUnicode[0])
            ok = unicode_path(record->DataFullPathFilenameUnicode, path);
        else if (*alias && memchr(alias, 0, ExtLinkBody_MaxLength)) {
            strcpy(path, alias);
            ok = true;
        }
    }
    free(record);
    return ok;
}

bool split_media_path(const char *path, char folder[MEDIA_PATH], const char **name)
{
    if (!path || !*path || strlen(path) >= MEDIA_PATH)
        return false;
    const char *colon = strchr(path, ':');
    if (colon && (strncasecmp(path, "sd:/", 4) && strncasecmp(path, "fat:/", 5)))
        return false;
    if (colon && strchr(colon + 1, ':'))
        return false;
    for (const unsigned char *s = (const unsigned char *)path; *s; s++)
        if (*s < 32 || *s == '\\')
            return false;
    const char *slash = strrchr(path, '/');
    *name = slash ? slash + 1 : path;
    if (!**name || !strcmp(*name, ".") || !strcmp(*name, ".."))
        return false;
    size_t n = slash ? (size_t)(slash - path) : 0;
    if (slash == path || (colon && slash == colon + 1))
        n++;
    memcpy(folder, path, n);
    folder[n] = 0;
    return true;
}
