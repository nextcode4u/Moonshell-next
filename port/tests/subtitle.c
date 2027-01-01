#include "../source/subtitle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    FILE *f = fopen("Movie test.srt", "wb");
    assert(f);
    fputs("\xef\xbb\xbf"
          "1\r\n00:00:01,000 --> 00:00:08,250\r\n<i>First</i>\r\nline 2\r\n\r\n2\n00:00:02.500 --> "
          "00:00:03.123\n東京\n\n3\n00:61:00,000 --> 00:62:00,000\ninvalid",
          f);
    fclose(f);
    assert(subtitle_open("Movie test.fv") && !subtitle_update(-1));
    assert(subtitle_update(1000) && !strcmp(subtitle_text(), "First\nline 2"));
    assert(!subtitle_update(2499) && subtitle_update(2500) && !strcmp(subtitle_text(), "東京"));
    assert(subtitle_update(3123) && !strcmp(subtitle_text(), "First\nline 2"));
    assert(subtitle_update(8250) && !subtitle_text());
    assert(subtitle_update(2000) && !strcmp(subtitle_text(), "First\nline 2"));
    assert(!subtitle_open("missing.dpg") && !subtitle_text());
    f = fopen("Movie test.srt", "wb");
    assert(f);
    for (unsigned i = 0; i < 2049; i++)
        fputs("00:00:00,000 --> 00:00:01,500\nx\n\n", f);
    fclose(f);
    assert(!subtitle_open("Movie test.avi"));
    puts("PASS native SRT timing, overlap, seeking, multiline, UTF-8 and cue limits");
}
