#include "../source/skin.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"

int main(int argc, char **argv)
{
    static uint16_t screen[256 * 192];
    assert(argc == 2 && skin_load(argv[1]));
    for (int large = 0; large <= 1; large++) {
        assert(skin_rows(large));
        int rows = large ? DOUBLE_ROWS : SINGLE_ROWS;
        int start = list_top(rows), pitch = list_pitch(rows);
        assert(start + rows * pitch == 192);
        for (int selected = 0; selected <= 1; selected++) {
            memset(screen, 0, sizeof screen);
            for (int i = 0; i < rows; i++)
                skin_item(screen, i, 0, large, selected);
            for (int i = 0; i < start * 256; i++)
                assert(!screen[i]);
            assert(fwrite(screen + start * 256, 2, rows * pitch * 256, stdout) ==
                   (size_t)(rows * pitch * 256));
        }
    }
}
