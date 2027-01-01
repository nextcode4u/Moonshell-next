#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../stb/stb_image.h"
#include "../source/game_stream.h"
#include <assert.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    assert(argc == 5);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        assert(f);
        void *p = malloc(2048);
        long n = fread(p, 1, 2048, f);
        fclose(f);
        long bad = n - 1;
        if (i != 4)
            assert(!game_stream(&p, &bad, 2048));
        assert(game_stream(&p, &n, 2048));
        if (i == 3)
            assert(n == 665);
        if (i == 4)
            ((unsigned char *)p)[n - 1] = 2;
        else
            ((unsigned char *)p)[4] = 255;
        if (i == 2 || i == 3)
            ((unsigned char *)p)[64] = 0x67;
        assert(!game_stream(&p, &n, 2048));
        free(p);
    }
    puts("PASS NSFe chunks, bounded VGM commands, VGZ expansion and GYM frames");
}
