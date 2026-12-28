#include "../source/hidden.h"
#include <assert.h>
int main(void)
{
    FILE *f = tmpfile();
    assert(f);
    fputs("\xef\xbb\xbf/SYSTEM/\r\n; comment\n\\media\\private\\\n/media/星\n", f);
    for (int i = 0; i < 1500; i++)
        fputc('x', f);
    fputs("/bad\n", f);
    for (int i = 0; i < 80; i++)
        fprintf(f, "/dir%d\n", i);
    rewind(f);
    hidden_read(f);
    fclose(f);
    hidden_folder("fat:/");
    assert(hidden_child("system") && !hidden_child("bad") && !hidden_child("private"));
    assert(hidden_child("dir60") && !hidden_child("dir61"));
    hidden_folder("sd:/Media/");
    assert(hidden_child("private") && hidden_child("星") && !hidden_child("private2"));
    hidden_folder("/other");
    assert(!hidden_child("private"));
    hidden_read(NULL);
    hidden_folder("/");
    assert(!hidden_child("system"));
    puts("PASS exact hidden folders, UTF-8, separators, length and 64-rule limit");
}
