#include "../source/captions.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    assert(!captions_open("missing.wav"));
    FILE *f = fopen("sample.lrc", "wb");
    assert(f);
    fputs("\xef\xbb\xbf[offset:+100]\r\n[00:01.25][00:10.500]Test A\r"
          "[00:00.9]Test B\n[00:60.0]bad\n[00:01.0001]bad\n[00:02]\n[00:03:01]日本語\n", f);
    fclose(f);
    assert(captions_open("sample.wav"));
    assert(captions_at(799) == -1 && !caption_line(-1));
    assert(!strcmp(caption_line(captions_at(800)), "Test B"));
    assert(!strcmp(caption_line(captions_at(1150)), "Test A"));
    assert(!strcmp(caption_line(captions_at(1900)), ""));
    assert(!strcmp(caption_line(captions_at(2910)), "日本語"));
    assert(captions_at(10400) == 4 && !caption_line(5));
    assert(captions_adjust(-100) == 0 && captions_at(10400) == 3);
    assert(captions_at(1250) == 1);
    assert(captions_adjust(INT_MIN) == -60000 && captions_at(1000) == -1);
    assert(captions_adjust(INT_MAX) == 60000);
    f = fopen("sample.lrc", "wb");
    assert(f);
    for (int i=0; i<1100; ++i)
        fputs("[0:0]", f);
    fclose(f);
    assert(captions_open("sample.mp3") && captions_at(0) == 1023);
    f = fopen("sample.lrc", "wb");
    assert(f);
    fputs("[00:99]invalid\n[00:00.", f);
    fclose(f);
    assert(!captions_open("sample.mp3") && !caption_line(0));
    f = fopen("sample.lrc", "wb");
    assert(f);
    fputs("[00:00]bad", f);
    fputc(0, f);
    fclose(f);
    assert(!captions_open("sample.wav"));
    f = fopen("sample.lrc", "wb");
    assert(f);
    for (int i=0; i<14000; ++i)
        fputs("[0:0]", f);
    fclose(f);
    assert(!captions_open("sample.wav"));
    assert(!captions_open("name.with.dot/name"));
    captions_close();
    puts("PASS timed sidecar offsets, repeats, backward seek, invalid and oversized files");
}
