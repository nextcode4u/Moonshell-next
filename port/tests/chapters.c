#include "../source/chapters.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    Chapters c;
    assert(!chapters_load(&c, "episode.mp3", 300));
    FILE *f = fopen("episode.chapters.txt", "wb");
    assert(f);
    fputs("\xef\xbb\xbf"
          "00:00:12 Intro\r\n00:00:12 Duplicate\n0:00:05 Back\n00:99:00 Invalid\n00:02:00 Part "
          "2\n00:05:00 End",
          f);
    fclose(f);
    assert(chapters_load(&c, "episode.mp3", 300) && c.count == 3 && chapter_at(&c, 11) == 0 &&
           chapter_at(&c, 12) == 1 && chapter_at(&c, 120) == 2 &&
           !strcmp(c.list[1].title, "Intro"));
    puts("PASS chapter titles, BOM, CRLF, reverse and out-of-range cues");
}
