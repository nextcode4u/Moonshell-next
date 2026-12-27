#include "../source/handoff.h"
#include <stdint.h>
#include <assert.h>
static bool check(uint32_t *b)
{
    FILE *f = tmpfile();
    assert(f && fwrite(b, 1, 4096, f) == 4096);
    bool ok = homebrew_header(f, true);
    fclose(f);
    return ok;
}
int main(void)
{
    uint32_t b[1024] = {0};
    b[3] = 0x23232323;
    b[8] = 512;
    b[9] = b[10] = 0x02000000;
    b[11] = 512;
    b[12] = 1024;
    b[13] = b[14] = 0x02380000;
    b[15] = 1024;
    assert(check(b));
    b[3] = 0;
    assert(!check(b));
    b[3] = 0x23232323;
    b[11] = UINT32_MAX;
    assert(!check(b));
    b[11] = 512;
    b[9] += 512;
    assert(!check(b));
    b[9] = b[10];
    b[4] = 1u << 17;
    b[112] = 4096;
    b[114] = 0x02400000;
    b[115] = 64;
    assert(!check(b));
    b[112] = 2048;
    assert(check(b));
    b[116] = 2112;
    b[118] = 0x0240003c;
    b[119] = 64;
    assert(!check(b));
    b[118] += 4;
    assert(check(b));
    b[14] = b[13] = 0x020001fc;
    assert(!check(b));
    b[14] = b[13] = 0x02000200;
    assert(check(b));
    b[114] = b[14];
    assert(!check(b));
    puts("PASS homebrew section ranges and entry point checks");
}
