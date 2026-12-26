#include "../source/listing.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int cmp(const void *a, const void *b)
{
    return file_order(*(char *const *)a, *(char *const *)b);
}
int main(void)
{
    static char *names[32768];
    Names pool = {0};
    for (unsigned i = 0; i < 32768; i++) {
        char buf[96];
        snprintf(buf, sizeof buf, "東京 - Episode %u.mp3", 32767 - i);
        names[i] = names_add(&pool, buf);
        assert(names[i]);
    }
    qsort(names, 32768, sizeof names[0], cmp);
    for (unsigned i = 0; i < 32768; i++) {
        char buf[96];
        snprintf(buf, sizeof buf, "東京 - Episode %u.mp3", i);
        assert(!strcmp(names[i], buf));
    }
    assert(file_order("A2", "a10") < 0 && file_order("a2", "a002") < 0);
    assert(file_order("x12345678901234567890", "x9999999999999999999") > 0);
    assert(file_order("A", "a") < 0 && file_order("x", "x") == 0);
    printf("PASS 32768 sorted UTF-8 names in %zu blocks (%zu bytes)\n", pool.blocks, pool.bytes);
    names_clear(&pool);
    assert(!pool.head && !pool.blocks);
    for (int i = 0; i < 20; i++) {
        assert(names_add(&pool, "one"));
        names_clear(&pool);
    }
    for (int height = 8; height <= 32; height *= 2) {
        Flick up = {200}, down = {-200};
        int sum = 0;
        for (int i = 0; i < 40; i++) {
            int n = flick_step(&up, height);
            assert(n == -flick_step(&down, height));
            sum += n;
        }
        assert(sum > 0 && !up.speed && !down.speed);
    }
    puts("PASS flick momentum, both directions and all row sizes");
}
