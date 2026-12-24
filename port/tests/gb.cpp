#include "Gb_Apu.h"
#include <cassert>
int main()
{
    Gb_Apu apu;
    const unsigned char values[] = {0x84, 0x40, 0x43, 0xaa, 0x2d, 0x78, 0x92, 0x3c,
                                    0x60, 0x59, 0x59, 0xb0, 0x34, 0xb8, 0x2e, 0xda};
    for (int i = 0; i < 16; i++)
        apu.write_register(0, 0xff30 + i, 0xff);
    apu.reset();
    for (int i = 0; i < 16; i++)
        assert(apu.read_register(0, 0xff30 + i) == values[i]);
}
