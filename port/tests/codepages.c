#include "../source/reader.h"
#include "../source/edit_text.h"
#include <assert.h>
#include <string.h>

static void check(Encoding enc, const char *input, const char *expected)
{
    assert(reader_select(enc));
    FILE *f = tmpfile();
    assert(f && fwrite(input, 1, strlen(input), f) == strlen(input));
    rewind(f);
    char dst[32];
    int n = edit_legacy(f, dst, sizeof dst);
    assert(n == (int)strlen(expected) && !memcmp(dst, expected, n));
    fclose(f);
}

int main(void)
{
    check(CP1252, "\x80!", "€!");
    check(CP437, "\x82!", "é!");
    check(CP850, "\x9b!", "ø!");
    check(CP932, "\x90\xaf!", "星!");
    check(CP933, "\x90\xaf!", "星!");
    check(CP936, "\xba\xba!", "汉!");
    check(CP949, "\xc7\xd1!", "한!");
    check(CP950, "\xba\x7e!", "漢!");
    reader_close();
    puts("PASS all eight legacy tables through the reader and copy editor");
}
