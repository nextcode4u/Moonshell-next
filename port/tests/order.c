#include "../source/order.h"
#include <assert.h>
#include <stdio.h>
static bool song(int i) { return i == 1 || i == 3 || i == 6; }
int main(void)
{
    assert(next_song(1, 7, 1, ONCE, false, 0, song) == -1);
    assert(next_song(1, 7, 1, ONCE, true, 0, song) == 3);
    assert(next_song(6, 7, 1, IN_ORDER, false, 0, song) == -1);
    assert(next_song(3, 7, 1, REPEAT_ONE, false, 0, song) == 3);
    assert(next_song(6, 7, 1, REPEAT_ALL, false, 0, song) == 1);
    assert(next_song(1, 7, -1, REPEAT_ALL, true, 0, song) == 6);
    assert(next_song(1, 2, 1, SHUFFLE, false, 0, song) == 1);
    for (unsigned i = 0; i < 100; i++)
        assert(next_song(3, 7, 1, SHUFFLE, false, i, song) == (i % 2 ? 6 : 1));
    puts("PASS playback order, mixed media, repeat, reverse wrap and shuffle");
}
