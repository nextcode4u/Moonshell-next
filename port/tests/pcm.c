#include "../source/wave.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    uint8_t b[80] = {0};
    Wave w;
    int16_t out[4];
    for (int i = 0; i < 6; i++) {
        memset(b, 0, sizeof b);
        unsigned n;
        if (i < 4) {
            memcpy(b, ".snd", 4);
            b[7] = 24;
            b[11] = 2 * (i + 1);
            b[15] = 2 + i;
            b[18] = 0xac;
            b[19] = 0x44;
            b[23] = 1;
            b[24] = 0x80;
            b[25 + i] = 0x7f;
            n = 24 + b[11];
        } else {
            memcpy(b, "FORM", 4);
            b[7] = 54;
            memcpy(b + 8, "AIFCCOMM", 8);
            b[19] = 22;
            b[21] = 1;
            b[25] = 2;
            b[27] = 16;
            b[28] = 0x40;
            b[29] = 0xe;
            b[30] = 0xac;
            b[31] = 0x44;
            memcpy(b + 38, i == 4 ? "twos" : "sowt", 4);
            memcpy(b + 42, "SSND", 4);
            b[49] = 12;
            b[58 + (i == 5)] = 0x80;
            b[60 + (i == 5)] = 0x7f;
            n = 62;
        }
        FILE *f = tmpfile();
        assert(f);
        fwrite(b, 1, n - 1, f);
        assert(!wave_open(f, &w));
        fseek(f, 0, SEEK_END);
        fputc(b[n - 1], f);
        assert(wave_open(f, &w) && w.rate == 44100);
        assert(wave_read(f, &w, 0, out, 3) == 2 && out[0] == -32768 && out[1] == out[0] &&
               out[2] == 32512 && out[3] == out[2]);
        fseek(f, i < 4 ? 15 : 38, SEEK_SET);
        fputc(1, f);
        assert(!wave_open(f, &w));
        fclose(f);
    }
    puts("PASS signed Sun PCM, AIFC both byte orders, truncated and unsupported streams");
}
