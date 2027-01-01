#include "../source/stock_queue.h"
#include <assert.h>
#include <string.h>

static void test(FILE *f, const char *a, const char *b, const char *target)
{
    StockQueue q;
    char path[MEDIA_PATH];
    assert(stock_begin(&q, f) && q.remaining == 2 && !strcmp(q.current, target));
    assert(stock_next(&q, path) == 1 && !strcmp(path, a));
    assert(stock_next(&q, path) == 1 && !strcmp(path, b));
    assert(stock_next(&q, path) == 0);
    fclose(f);
}

int main(int argc, char **argv)
{
    unsigned char data[548] = {'P', 'L', 'S', '2', 15};
    unsigned char row[] = {2, 3, '/', 0, 0, 0, 'a', 0, 'b', 0, 0, 0, 0, 0};
    memcpy(data + 512, row, sizeof row);
    memcpy(data + 526, row, sizeof row);
    data[544] = 2;
    for (unsigned i = 0; i < sizeof data; i++) {
        FILE *f = tmpfile();
        assert(f && fwrite(data, 1, i, f) == i);
        StockQueue q;
        char path[MEDIA_PATH];
        if (stock_begin(&q, f)) {
            int result;
            do
                result = stock_next(&q, path);
            while (result > 0);
            assert(result < 0);
        }
        fclose(f);
    }
    for (int bad = 0; bad <= 4; bad++) {
        FILE *f = tmpfile();
        assert(f && fwrite(data, 1, sizeof data, f) == sizeof data);
        if (!bad) {
            test(f, "/ab", "/ab", "");
            continue;
        }
        int offset = (int[]){0, 518, 512, 523, 541}[bad];
        fseek(f, offset, SEEK_SET);
        fputc(bad == 1 ? ':' : 255, f);
        StockQueue q;
        char path[MEDIA_PATH];
        assert(stock_begin(&q, f));
        int result;
        do
            result = stock_next(&q, path);
        while (result > 0);
        assert(result < 0);
        fclose(f);
    }
    if (argc == 4) {
        test(fopen(argv[1], "rb"), "/A.wav", "/Track 02.wav", "/A.wav");
        test(fopen(argv[2], "rb"), "/A.mp3", "/Track 02.mp3", "/A.mp3");
        test(fopen(argv[3], "rb"), "/Albums/A.wav", "/Albums/Track 02.wav", "/Albums/Track 02.wav");
    }
    puts("PASS PLS2 ordered paths, repeats, current selection, bounds, truncation and invalid "
         "names");
}
