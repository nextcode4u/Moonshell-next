#include "../probe/alignment.h"
#include <assert.h>
#include <stdio.h>

static unsigned reads;
static int load(const char *mode, uint8_t *out)
{
    reads++;
    if (*mode == 'm')
        return 0;
    if (*mode == 'e')
        return -1;
    for (unsigned i = 0; i < 256; i++) {
        out[i * 2] = i;
        out[i * 2 + 1] = 255 - i;
    }
    if (*mode == 'c')
        out[4]++;
    if ((uintptr_t)out & 2) {
        if (*mode == 'l')
            out[-1] = 0;
        if (*mode == 'r')
            out[512] = 0;
        if (*mode == 'b')
            out[50] = 0;
    }
    return 1;
}
int main(void)
{
    assert(alignment_test("missing", false, load) == ALIGN_MISSING);
    assert(alignment_test("error", false, load) == ALIGN_ERROR);
    assert(alignment_test("corrupt", false, load) == ALIGN_ERROR);
    assert(alignment_test("left", false, load) == ALIGN_WORD);
    assert(alignment_test("right", false, load) == ALIGN_WORD);
    assert(alignment_test("body", false, load) == ALIGN_WORD);
    assert(alignment_test("ok", false, load) == ALIGN_BOTH);
    reads = 0;
    assert(alignment_test("ok", true, load) == ALIGN_WORD && reads == 1);
    puts("PASS alignment baseline, both guard regions, data integrity and skipped read");
}
