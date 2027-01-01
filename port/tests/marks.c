#include "../source/marks.h"
#include <assert.h>
#include <unistd.h>
#include <string.h>
int main(void)
{
    char path[MEDIA_PATH];
    assert(getcwd(path, sizeof path - 10));
    strcat(path, "/test.fv");
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("test", f);
    fclose(f);
    Marks m;
    assert(!marks_read(path, &m) && !m.time[2]);
    m.time[2] = 31;
    strcpy(m.label[2], "Chapter 7");
    m.voice[2] = 2;
    m.video = -400;
    m.captions = 100;
    assert(marks_save(path, &m));
    m.time[0] = 2;
    assert(marks_save(path, &m));
    assert(marks_read(path, &m) && m.time[2] == 31 && m.video == -400 && m.captions == 100 &&
           m.time[0] == 2);
    assert(!strcmp(m.label[2], "Chapter 7") && m.voice[2] == 2);
    m.voice[2] = 10000;
    assert(!marks_save(path, &m));
    m.voice[2] = 0;
    m.video = 5001;
    assert(!marks_save(path, &m));
    f = fopen(path, "ab");
    assert(f);
    fputc(7, f);
    fclose(f);
    assert(!marks_read(path, &m) && !m.time[0]);
    puts("PASS media positions, offsets, generation and stale file detection");
}
