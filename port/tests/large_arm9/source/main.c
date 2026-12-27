// Exercise the executable load itself, independent of the filesystem after launch.
#include <nds.h>
#include <stdio.h>

enum { BYTES = 3 * 1024 * 1024 };
static const unsigned char payload[BYTES] = {
    [0 ... BYTES - 1] = 0xa5,
};

int main(int argc, char **argv)
{
    consoleDemoInit();
    printf("ARM9 load check / %s\n", isDSiMode() ? "DSi" : "DS");
    if (argc && argv && argv[0])
        printf("%.30s\n", argv[0]);
    const volatile unsigned char *data = payload;
    unsigned i;
    for (i = 0; i < BYTES && data[i] == 0xa5; i++) {}
    if (i == BYTES)
        printf("PASS 3 MiB ARM9 payload\n");
    else
        printf("Mismatch at %u\n", i);
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & KEY_START));
    return 0;
}
