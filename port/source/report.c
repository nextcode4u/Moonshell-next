#include "report.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef ROOT
#define ROOT "/moonshell-next"
#endif

// Export only counter values. Never include filenames, passwords or media paths.
bool report_save(const Report *r, char name[16])
{
    if (mkdir(ROOT, 0777) && errno != EEXIST)
        return false;
    const StreamStats *s = &r->playback;
    char text[512];
    int n = snprintf(
        text, sizeof text,
        "mode=%s\nmin_heap_bytes=%u\nstack_sample_bytes=%u\n"
        "scan_ms=%u\nentries=%u\nname_blocks=%u\n"
        "audio_budget_ms=%u\nmax_gap_ms=%u\nlate=%u\nintervals=%u\n"
        "ahead_refills=%u\nahead_short_frames=%u\nframes=%u\nskipped=%u\nmax_lag_frames=%u\npresented=%u\n"
        "max_opus_decode_us=%u\nmax_opus_packet_us=%u\nmax_stream_update_us=%u\n",
        r->dsi ? "DSi" : "DS", r->heap_bytes, r->stack_bytes, r->folder_ms, r->files, r->chunks,
        r->budget_ms, r->gap_ms, s->late, s->count, s->refills, s->missing, s->pictures, s->skipped,
        s->max_lag, s->presented, s->opus_us, s->packet_us, s->update_us);
    if (n < 0 || (size_t)n >= sizeof text)
        return false;
    for (unsigned i = 1; i <= 999; i++) {
        char path[sizeof ROOT + 16];
        snprintf(name, 16, "report%03u.txt", i);
        snprintf(path, sizeof path, ROOT "/%s", name);
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            return false;
        }
        bool ok = write(fd, text, n) == n;
        if (fsync(fd) && errno != ENOSYS)
            ok = false;
        struct stat st;
        if (close(fd) || !ok || stat(path, &st) || st.st_size != n) {
            remove(path);
            return false;
        }
        return true;
    }
    return false;
}
