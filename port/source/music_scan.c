#include "music_scan.h"
#include "filters.h"
#include "hidden.h"
#include "launch.h"

// Keep just one path and a bounded stack of directory handles. No chdir or disk playlist.
static char path[MEDIA_PATH];
static void *dirs[32];
static size_t base[32];
static int depth = -1;

void music_cancel(void)
{
    while (depth >= 0)
        folder_close(dirs[depth--]);
}

enum ScanResult music_begin(const char *root)
{
    music_cancel();
    if (!*root || strlen(root) >= sizeof path)
        return SCAN_LIMIT;
    strcpy(path, root);
    dirs[0] = folder_open_at(root);
    if (!dirs[0])
        return SCAN_FAILED;
    depth = 0;
    base[0] = strlen(path);
    hidden_folder(path);
    return SCAN_BUSY;
}

enum ScanResult music_step(const Preferences *filters, unsigned budget, ScanFile visit)
{
    enum ScanResult result = SCAN_OK;
    while (depth >= 0) {
        if (!budget--)
            return SCAN_BUSY;
        FileInfo entry;
        int state = folder_next(dirs[depth], &entry);
        if (state < 0) {
            result = SCAN_FAILED;
            break;
        }
        if (!state) {
            folder_close(dirs[depth--]);
            if (depth >= 0) {
                path[base[depth]] = 0;
                hidden_folder(path);
            }
            continue;
        }

        const char *name = entry.name;
        if (!*name || !strcmp(name, ".") || !strcmp(name, "..") || strpbrk(name, "/\\:"))
            continue;
        bool private = name[0] == '.' || (entry.folder && hidden_child(name)) ||
                       (!depth && !strcasecmp(name, "moonshell-next"));
        if (file_filters(&entry, filters, private) || (!entry.folder && !entry.bytes))
            continue;
        size_t at = base[depth];
        bool slash = path[at - 1] != '/';
        if (at + slash + strlen(name) >= sizeof path) {
            result = SCAN_LIMIT;
            break;
        }
        if (slash)
            path[at++] = '/';
        strcpy(path + at, name);
        if (entry.folder) {
            if (depth == 31) {
                result = SCAN_LIMIT;
                break;
            }
            void *dir = folder_open_at(path);
            if (!dir) {
                result = SCAN_FAILED;
                break;
            }
            dirs[++depth] = dir;
            base[depth] = strlen(path);
            hidden_folder(path);
        } else if (!visit(path, entry.bytes)) {
            result = SCAN_LIMIT;
            break;
        }
    }
    music_cancel();
    return result;
}

enum ScanResult music_scan(const char *root, const Preferences *filters, ScanProgress progress,
                           ScanFile visit)
{
    enum ScanResult state = music_begin(root);
    for (unsigned n = 0; state == SCAN_BUSY; n += 16) {
        if (!progress(n)) {
            music_cancel();
            return SCAN_CANCELLED;
        }
        state = music_step(filters, 16, visit);
    }
    return state;
}
