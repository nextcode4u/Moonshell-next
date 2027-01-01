#include "launch.h"
#include <errno.h>
#include <sys/stat.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
typedef uint16_t u16;
typedef uint32_t u32;
#include "../../source/arm9/source/extlink_filestruct.h"

_Static_assert(sizeof(TExtLinkBody) == 4624, "EXT0 layout changed");

bool path_from_utf16(const uint16_t *src, char *out)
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
            ok = path_from_utf16(record->DataFullPathFilenameUnicode, path);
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

static bool wide(u16 *out, const char *src)
{
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)src;
    while (*p) {
        unsigned c = *p++, extra = 0, min = 0;
        if (c >= 0xf0 && c <= 0xf4) {
            extra = 3;
            c &= 7;
            min = 65536;
        } else if (c >= 0xe0 && c <= 0xef) {
            extra = 2;
            c &= 15;
            min = 2048;
        } else if (c >= 0xc2 && c <= 0xdf) {
            extra = 1;
            c &= 31;
            min = 128;
        } else if (c >= 128 || c < 32)
            return false;
        while (extra--) {
            if ((*p & 192) != 128)
                return false;
            c = (c << 6) | (*p++ & 63);
        }
        if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
            return false;
        if (c >= 65536) {
            if (n >= 254)
                return false;
            c -= 65536;
            out[n++] = 0xd800 + (c >> 10);
            c = 0xdc00 + (c & 1023);
        }
        if (n >= 255)
            return false;
        out[n++] = c;
    }
    out[n] = 0;
    return n != 0;
}
static bool path_fields(const char *path, const char *alias, char *af, char *ad, char *an, u16 *wf,
                        u16 *wd, u16 *wn)
{
    char folder[MEDIA_PATH];
    const char *name;
    const char *full = strchr(path, '/');
    if (!full || !split_media_path(full, folder, &name) || !wide(wf, full) || !wide(wd, folder) ||
        !wide(wn, name))
        return false;
    if (strlen(alias) >= 256 || *alias != '/' || !split_media_path(alias, folder, &name))
        return false;
    strcpy(af, alias);
    strcpy(ad, folder);
    strcpy(an, name);
    return true;
}
bool ext0_write(FILE *f, const char *app, const char *file, const char *a, const char *b)
{
    TExtLinkBody *r = calloc(1, sizeof *r);
    if (!r)
        return false;
    r->ID = ExtLinkBody_ID;
    bool ok =
        path_fields(app, a, r->NDSFullPathFilenameAlias, r->NDSPathAlias, r->NDSFilenameAlias,
                    r->NDSFullPathFilenameUnicode, r->NDSPathUnicode, r->NDSFilenameUnicode) &&
        path_fields(file, b, r->DataFullPathFilenameAlias, r->DataPathAlias, r->DataFilenameAlias,
                    r->DataFullPathFilenameUnicode, r->DataPathUnicode, r->DataFilenameUnicode) &&
        fwrite(r, 1, sizeof *r, f) == sizeof *r && !ferror(f);
    free(r);
    return ok;
}

bool storage_request(int argc, char **argv, StorageRequest *request)
{
    *request = (StorageRequest){0};
    if (argc < 2 || !argv || !argv[1] || !*argv[1])
        return true;
    const char *arg = argv[1];
    if (!strcmp(arg, "--sd") || !strcmp(arg, "--flashcart")) {
        request->root = !strcmp(arg, "--sd") ? "sd:/" : "fat:/";
        if (argc < 3 || !argv[2] || !*argv[2])
            return true;
        arg = argv[2];
    }
    if (!strcmp(arg, "--queue") || !strcmp(arg, "--listen") || !strcmp(arg, "--albums")) {
        request->action = !strcmp(arg, "--queue")    ? OPEN_QUEUE
                          : !strcmp(arg, "--listen") ? OPEN_LISTEN
                                                     : OPEN_ALBUMS;
        return true;
    }
    if (!strcmp(arg, "--play")) {
        int pos = request->root ? 3 : 2;
        if (pos >= argc || !argv[pos] || !*argv[pos])
            return false;
        arg = argv[pos];
        request->action = PLAY_LIST;
    }
    if (strchr(arg, ':')) {
        const char *root = !strncasecmp(arg, "sd:/", 4) ? "sd:/"
                         : !strncasecmp(arg, "fat:/", 5) ? "fat:/" : NULL;
        if (!root || (request->root && strcmp(root, request->root)) ||
            strchr(arg + strlen(root), ':'))
            return false;
        request->root = root;
        if (!arg[strlen(root)])
            return true;
    }
    request->media = arg;
    return true;
}

bool playlist_shortcut(const char *player, const char *playlist, char result[48])
{
    if (!player || !playlist || strncasecmp(player, "sd:/", 4) ||
        strncasecmp(playlist, "sd:/", 4) || strpbrk(player, "\"\r\n") ||
        strpbrk(playlist, "\"\r\n") || strlen(player) >= MEDIA_PATH ||
        strlen(playlist) >= MEDIA_PATH)
        return false;
    const char *leaf = strrchr(playlist, '/') + 1, *dot = strrchr(leaf, '.');
    if (!dot || dot == leaf)
        return false;
    unsigned n = dot - leaf;
    if (n > 32) {
        n = 32;
        while (n && ((unsigned char)leaf[n] & 192) == 128)
            n--;
    }
    for (unsigned i = 0; i < 100; i++) {
        if (!i)
            snprintf(result, 48, "%.*s.argv", (int)n, leaf);
        else
            snprintf(result, 48, "%.*s-%u.argv", (int)n, leaf, i);
        struct stat st;
        if (!stat(result, &st))
            continue;
        if (errno != ENOENT)
            return false;
        FILE *f = fopen(result, "wbx");
        if (!f)
            return false;
        int len = fprintf(f, "\"%s\" --play \"%s\"\n", player, playlist);
        if (fclose(f) || len < 0 || stat(result, &st) || st.st_size != len) {
            remove(result);
            return false;
        }
        return true;
    }
    return false;
}
