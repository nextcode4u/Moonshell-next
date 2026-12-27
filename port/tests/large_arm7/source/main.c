// The ARM7 loader copies this section into shared main RAM before startup.
// Check the last 64 KiB of the extended section from the ARM9 side.
#include <nds.h>
#include <stdio.h>

int main(void)
{
    consoleDemoInit();
    const volatile u8 *tail = (const volatile u8 *)0x023a0000;
    unsigned i = 0;
    while (i < 65536 && tail[i] == (u8)(i * 17 + 53))
        i++;
    printf("ARM7 load check / %s\n", isDSiMode() ? "DSi" : "DS");
    if (i == 65536)
        printf("PASS 192 KiB ARM7 section\n");
    else
        printf("Tail mismatch at %u\n", i);
    do {
        swiWaitForVBlank();
        scanKeys();
    } while (!(keysDown() & KEY_START));
    return 0;
}
