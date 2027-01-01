#include "../source/alac.h"
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
int main(void)
{
    uint8_t cookie[24] = {0, 0, 16, 0, 0, 16, 40, 10, 14, 2};
    cookie[22] = 172;
    cookie[23] = 68;
    Alac *a = alac_new(cookie);
    assert(a);
    cookie[2] = 17;
    assert(!alac_new(cookie));
    cookie[2] = 16;
    cookie[5] = 24;
    assert(!alac_new(cookie));
    assert(!alac_decode(a, 0) && !alac_decode(a, sizeof a->packet + 1));
    for (unsigned i = 0; i < 5000; i++) {
        unsigned n = i % 1024;
        for (unsigned j = 0; j < n; j++)
            a->packet[j] = rand();
        a->packet[0] = 32;
        a->packet[1] = 0;
        a->packet[2] = 0;
        assert(alac_decode(a, n) <= 4096);
    }
    free(a);
    puts("PASS ALAC cookie limits, packet boundaries and malformed predictors");
}
