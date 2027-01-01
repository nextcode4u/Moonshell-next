#include "../source/classic.h"
#include "../source/skin.h"
#include "../source/labels.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"

static uint16_t top[256 * 192], bottom[256 * 192];
int main(int argc, char **argv)
{
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int row = -1;
            for (int i = 0; i < 3; i++)
                if (x >= 8 && x <= 247 && y >= 40 + 40*i && y <= 73 + 40*i)
                    row = i;
            assert(classic_reader_hit(x, y) == row);
        }
    for (int i = 0; i < 256 * 192; i++)
        bottom[i] = 0xffff;
    classic_dim(bottom);
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++)
            assert(bottom[y * 256 + x] ==
                   (x && x < 255 && y && y < 191 ? 0xbdef : 0x8000));
    unsigned frames = 0;
    for (unsigned duration = 1; duration <= 120; duration++) {
        for (unsigned i = 0; i < duration; i++)
            assert(classic_press(&frames, !i, true, false) == PRESS_WAIT);
        assert(classic_press(&frames, false, false, false) ==
               (duration < 40 ? PRESS_OPEN : PRESS_OPTIONS));
        assert(classic_press(&frames, false, false, false) == PRESS_NONE);
        assert(classic_press(&frames, true, true, false) == PRESS_WAIT);
        assert(classic_press(&frames, false, true, true) == PRESS_CANCEL);
        assert(classic_press(&frames, false, false, false) == PRESS_NONE);
    }
    for (int pitch = 18; pitch <= 34; pitch += 16) {
        int offset = 0;
        for (int i = 0; i < 65536; i++) {
            int item = i < 32768 ? i : 65535 - i;
            offset = classic_follow(offset, item, 32768, pitch);
            int y = item * pitch - offset;
            assert(y >= 0 && y + pitch <= 192);
            assert(classic_hit(offset, y, 32768, pitch) == item);
            assert(classic_hit(offset, y + pitch - 1, 32768, pitch) == item);
        }
        assert(classic_hit(0, -1, 3, pitch) == -1);
        assert(classic_hit(0, 192, 3, pitch) == -1);
        assert(classic_hit(0, 3 * pitch, 3, pitch) == -1);
    }
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++)
            assert(classic_menu_hit(x, y) ==
                   (x >= 48 && x < 208 && y >= 36 && y < 156 ? (y - 36) / 24 : -1));
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++)
            assert(classic_quick_hit(x, y) ==
                   (x >= 54 && x < 154 && y >= 46 && y < 142 ? (y - 46) / 24 : -1));
    for (int pack = 0; pack < argc; pack++) {
        if (pack)
            assert(skin_load(argv[pack]));
        for (int i = 0; i < LANGUAGES; i++) {
            skin_classic_wall(bottom, true);
            classic_reader_options(bottom, i, i % 3);
            classic_help(top, i, false, "sd:/folder", "long document.txt", NULL);
            classic_time(top, 2026, 12, 28, 23, 59, 59, true, false);
            classic_music(top, i, "file.wav", "", "artist", 60, 120, 32000, 127, true, false, false, i % 5);
            classic_captions(top, NULL, "sample", "next", -100);
            classic_menu(bottom, i % 6 - 1, i, false);
            classic_quick(bottom, i, i % 4);
            classic_memo(top, i, 1, false, "MoonMemo_sample.bmp", translated(i, UI_SAVED_OK));
            Preferences draft = {.language = i};
            classic_setup(top,bottom,&draft,i%6,false);
            classic_photo_icons(bottom);
            for (int y = 0; y < 192; ++y)
                for (int x = 0; x < 256; ++x)
                    assert((bottom[256*y+x]!=0) == ((x<28 || x>=228) && (y<28 || y>=164) &&
                            x>=4 && x<252 && y>=4 && y<188));
            classic_photo_info(top,i,"sample.png",NULL,8192,8192,200,12,99,true,true,false,false);
            classic_photo_info(top,i,"long UTF-8 文書 image.bmp",translated(i,UI_SAVED),
                               3,320,50,1,1,false,false,true,true);
            for (unsigned k=0;k<=4;k++) {
                draft.photo_corner = k;
                draft.slide_seconds = k ? 30 : 0;
                classic_photo_options(bottom,&draft,i%7,k==4);
            }
            assert(classic_setup_hit(203,175)==5);
            assert(classic_setup_hit(12,175)==-1);
            for (int tab = 0; tab < 4; tab++) {
                OptionPage group = option_page(false, tab);
                for (int j = 0; j < group.count; j++)
                    classic_options(top, bottom, &draft, tab, j < 4 ? 0 : j - 3, j, false);
            }
        }
        for (int y = -33; y < 192; y++) {
            classic_row(bottom, y, 1, true, true, true, "Playing.ogg", 99999999, true);
            classic_row(bottom, y, 2, false, false, true, "photo.png", 499, true);
            classic_row(bottom, y, 3, true, false, false,
                        "Long UTF-8 文書 test with \xE2\x82\xAC and partial rows", 8192, true);
        }
        skin_scroll_at(bottom, 1, 5, 0, 0);
        skin_scroll_at(bottom, 32768, 10, 32767, 0);
    }
    puts("PASS classic scrolling, clipped rows, touch menu, 15 languages and playback");
}
