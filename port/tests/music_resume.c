#include "../source/music_resume.h"
#include <assert.h>
#include <string.h>
#include <unistd.h>
int main(void)
{
    char path[MEDIA_PATH], out[MEDIA_PATH];
    assert(getcwd(path, sizeof path - 14));
    strcat(path, "/track.wav");
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("Test", f);
    fclose(f);
    unsigned at = 0;
    assert(!resume_music_store("/../track.wav", 3));
    assert(resume_music_store(path, 12));
    assert(resume_music_store(path, 27));
    assert(resume_music_read(out, &at) && !strcmp(path, out) && at == 27);
    f = fopen("session/music1.pos", "wb");
    assert(f);
    fputs("foreign", f);
    fclose(f);
    assert(resume_music_read(out, &at) && at == 12);
    assert(!resume_music_store(path, 34));
    f = fopen(path, "ab");
    assert(f);
    fputs("changed", f);
    fclose(f);
    assert(!resume_music_read(out, &at));
    resume_music_clear();
    assert(!access("session/music1.pos", F_OK));
    puts("PASS resume checkpoint recovery, file changes and foreign-file protection");
}
