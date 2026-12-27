#include "../source/edit_text.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void)
{
    char text[] = "A星🌙\r\néx\rZ";
    int n = edit_normalize(text, strlen(text));
    assert(n == 14 && !memcmp(text, "A星🌙\néx\nZ", n));
    assert(edit_previous(text, 8) == 4 && edit_next(text, 4, n) == 8);
    assert(edit_move_line(text, 4, n, 1) == 12);
    assert(edit_move_line(text, 11, n, -1) == 1);
    char bad[][5] = {"\x80",         "\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                     "\xe0\x80\x80", "\xf0\x9f"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++)
        assert(edit_normalize(bad[i], strlen(bad[i])) < 0);
    char nul[] = {1, 0, 2};
    assert(edit_normalize(nul, 3) < 0);
    for (int be = 0; be <= 1; be++) {
        FILE *f = tmpfile();
        unsigned words[] = {65, 0xe9, 0x661f, 0xd83c, 0xdf19};
        assert(f);
        for (int i = 0; i < 5; i++) {
            fputc(be ? words[i] >> 8 : words[i] & 255, f);
            fputc(be ? words[i] & 255 : words[i] >> 8, f);
        }
        rewind(f);
        char converted[10];
        assert(edit_utf16(f,be,converted,9)==-2);
        rewind(f);
        assert(edit_utf16(f,be,converted,10)==10 && !memcmp(converted,"Aé星🌙",10));
        fseek(f,8,SEEK_SET);
        assert(edit_utf16(f,be,converted,10)==-1);
        fseek(f,9,SEEK_SET);
        assert(edit_utf16(f,be,converted,10)==-1);
        fclose(f);
    }
    puts("PASS UTF-8 editing, multibyte cursor and invalid sequences");
}
