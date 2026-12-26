#include "../probe/verify.h"
#include <stdio.h>
#include <assert.h>
#include <unistd.h>
static bool all(const Report *r, const char *path) { return r && path; }
static bool stop(const Report *r, const char *path) { return path && r->bytes < 65536; }
int main(int argc, char **argv)
{
    Report r;
    assert(argc == 2);
    verify_files(&r, argv[1], all);
    assert(!r.cancelled && !r.errors && r.files == 2 && r.bytes == 131073 && r.folders == 2);
    verify_files(&r, argv[1], stop);
    assert(r.cancelled && !r.errors && r.bytes == 65536);
    assert(!chdir(argv[1]) && !symlink(".", "cycle"));
    verify_files(&r, ".", all);
    assert(r.errors == 1 && r.files == 2 && r.first_error[0]);
    verify_files(&r, "missing", all);
    assert(r.errors == 1 && !r.files);
    puts("PASS read-only scan, nested paths, empty files, cancellation and missing folders");
}
