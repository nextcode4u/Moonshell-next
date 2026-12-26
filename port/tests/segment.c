#include "../source/segment.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    FILE *f = tmpfile();
    assert(f && fwrite("xxOggS1234VIDEO", 1, 15, f) == 15);
    Segment s = {f, 2, 8};
    char out[20];
    assert(!segment_seek(&s, 0, SEEK_SET) && segment_tell(&s) == 0);
    assert(segment_read(out, 1, 20, &s) == 8 && !memcmp(out, "OggS1234", 8));
    assert(!segment_read(out, 1, 1, &s));
    assert(!segment_seek(&s, -4, SEEK_END) && segment_read(out, 2, 8, &s) == 2 &&
           !memcmp(out, "1234", 4));
    assert(segment_seek(&s, INT64_MIN, SEEK_CUR) && segment_seek(&s, INT64_MAX, SEEK_END));
    assert(segment_seek(&s, -1, SEEK_SET) && segment_seek(&s, 9, SEEK_SET));
    assert(segment_tell(&s) == 8);
    fclose(f);
    puts("PASS bounded Vorbis reads and seeks inside DPG");
}
