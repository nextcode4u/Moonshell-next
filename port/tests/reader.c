#include "../source/reader.h"
#include "../source/edit_text.h"
#include <assert.h>
#include <string.h>

static void chars(Encoding e, const unsigned char *data, size_t size, int first, int second)
{
    FILE *f = tmpfile();
    assert(f && fwrite(data, 1, size, f) == size);
    rewind(f);
    assert(read_codepoint(f, e) == first);
    assert(read_codepoint(f, e) == second);
    assert(read_codepoint(f, e) == EOF);
    fclose(f);
}
static void legacy(const char *data, const char *expected)
{
    FILE *f = tmpfile();
    assert(f && fwrite(data, 1, strlen(data), f) == strlen(data));
    rewind(f);
    char buf[32];
    int n = expected ? (int)strlen(expected) : -1;
    assert(edit_legacy(f, buf, sizeof buf) == n);
    if (expected) {
        assert(!memcmp(buf, expected, n));
        rewind(f);
        assert(edit_legacy(f, buf, n - 1) == -2);
        rewind(f);
        assert(edit_legacy(f, buf, n) == n);
    }
    fclose(f);
}

int main(void)
{
    chars(UTF8, (unsigned char *)"\xe6\x97\xa5\xc3\xa9", 5, 0x65e5, 233);
    chars(UTF8, (unsigned char *)"\xf0\x9f\x8c\x99!", 5, 0x1f319, 33);
    chars(UTF8, (unsigned char *)"\xe2!", 2, 0xfffd, 33);
    chars(UTF16LE, (unsigned char *)"\x3c\xd8\x19\xdf!\0", 6, 0x1f319, 33);
    chars(UTF16BE, (unsigned char *)"\x65\xe5\x00!", 4, 0x65e5, 33);
    chars(UTF16BE, (unsigned char *)"\xd8\x00\x00!", 4, 0xfffd, 33);
    chars(LATIN1, (unsigned char *)"\xe9!", 2, 233, 33);
    assert(reader_select(LATIN1));
    legacy("caf\xe9", "café");
    assert(reader_select(CP932));
    legacy("A\x82\xa0!", "Aあ!");
    legacy("\x82", NULL);
    legacy("\x82\x81", NULL);
    chars(CP932, (unsigned char *)"\x82\xa0!", 3, 0x3042, 33);
    chars(CP932, (unsigned char *)"\x82\n", 2, 0xfffd, 10);
    assert(!reader_select(CP950) && encoding == CP932);
    assert(!reader_select(CP936) && encoding == CP932);
    assert(reader_select(CP1252));
    legacy("\x80 12", "€ 12");
    chars(CP1252, (unsigned char *)"\x80!", 2, 0x20ac, 33);
    assert(reader_select(UTF8));
    reader_close();
    reader_language(11);
    assert(reader_advance(0x661f, 10) == 12 && reader_advance('i', 3) == 6 &&
           reader_advance(0xff66, 4) == 6);
    reader_language(10);
    assert(reader_advance('i', 3) == 3);
    const char *name = "星é🌙\xe0!";
    assert(label_char(&name) == 0x661f && label_char(&name) == 233);
    assert(label_char(&name) == '?' && label_char(&name) == '?');
    assert(label_char(&name) == '!' && !*name);
    puts("PASS UTF-8, UTF-16, Latin-1 and malformed character recovery");
}
