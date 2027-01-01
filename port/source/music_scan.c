#include "music_scan.h"
#include "filters.h"
#include "hidden.h"
#include "launch.h"

// Keep just one path and a bounded stack of directory handles. No chdir or disk playlist.
enum ScanResult music_scan(const char *root, const Preferences *filters, ScanProgress progress,
                           ScanFile visit)
{
    char path[MEDIA_PATH];
    if (!*root || strlen(root) >= sizeof path)
        return SCAN_LIMIT;
    strcpy(path, root);
    void *dirs[32] = {folder_open_at(path)};
    size_t base[32] = {strlen(path)};
    if (!dirs[0])
        return SCAN_FAILED;
    hidden_folder(path);
    unsigned checked = 0;
    int depth = 0;
    enum ScanResult result = SCAN_OK;
    while (depth >= 0) {
        if (!(checked % 16) && !progress(checked)) {
            result = SCAN_CANCELLED;
            break;
        }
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
        checked++;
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
    while (depth >= 0)
        folder_close(dirs[depth--]);
    return result;
}
