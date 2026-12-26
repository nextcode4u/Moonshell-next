#include "verify.h"
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

static unsigned char buffer[32768];
static void problem(Report *r, const char *path)
{
    if (!r->errors++)
        snprintf(r->first_error, sizeof r->first_error, "%s", path);
}

static void check_file(Report *r, char *path, uint64_t size, Heartbeat poll)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        problem(r, path);
        return;
    }
    uint64_t start = r->bytes;
    while (r->bytes - start < size) {
        if (!poll(r, path)) {
            r->cancelled = true;
            break;
        }
        uint64_t left = size - (r->bytes - start);
        size_t need = left > sizeof buffer ? sizeof buffer : (size_t)left;
        size_t n = fread(buffer, 1, need, f);
        r->bytes += n;
        if (n != need)
            break;
    }
    bool exact = !ferror(f) && r->bytes - start == size && fgetc(f) == EOF && !ferror(f);
    if (fclose(f))
        exact = false;
    if (!r->cancelled) {
        if (exact)
            r->files++;
        else
            problem(r, path);
    }
}

// Reuse a single path and a bounded stack of open directory handles.
void verify_files(Report *r, const char *root, Heartbeat poll)
{
    *r = (Report){0};
    char path[1024];
    size_t lengths[32];
    DIR *dirs[32];
    unsigned depth = 0;
    if (!*root || strlen(root) >= sizeof path) {
        problem(r, root);
        return;
    }
    strcpy(path, root);
    lengths[0] = strlen(root);
    dirs[0] = opendir(path);
    if (!dirs[0]) {
        problem(r, path);
        return;
    }
    r->folders++;
    for (;;) {
        path[lengths[depth]] = 0;
        if (!r->cancelled && !poll(r, path))
            r->cancelled = true;
        errno = 0;
        struct dirent *entry = r->cancelled ? NULL : readdir(dirs[depth]);
        if (!entry || !entry->d_name[0]) {
            if (errno)
                problem(r, path);
            closedir(dirs[depth]);
            if (!depth)
                break;
            depth--;
            continue;
        }
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        size_t at = lengths[depth];
        bool slash = path[at - 1] != '/';
        size_t n = strlen(entry->d_name);
        if (at + slash + n >= sizeof path) {
            problem(r, path);
            continue;
        }
        if (slash)
            path[at++] = '/';
        memcpy(path + at, entry->d_name, n + 1);
        struct stat st;
#if defined(__NDS__) || defined(ARM9)
        int status = stat(path, &st);
#else
        int status = lstat(path, &st);
#endif
        if (status || st.st_size < 0)
            problem(r, path);
        else if (S_ISREG(st.st_mode))
            check_file(r, path, st.st_size, poll);
        else if (!S_ISDIR(st.st_mode) || depth == 31)
            problem(r, path);
        else {
            DIR *child = opendir(path);
            if (!child) {
                problem(r, path);
                continue;
            }
            dirs[++depth] = child;
            lengths[depth] = at + n;
            r->folders++;
        }
    }
}
