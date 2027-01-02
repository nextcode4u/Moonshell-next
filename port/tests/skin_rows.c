#include "../source/skin.h"
#include "../source/order.h"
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
    assert(skin_music_ready() && skin_transport_ready());
    static uint16_t reference[256 * 192];
    TransportState last = {0};
    skin_transport(screen, 0, 0, 0, false);
    const TransportState steps[] = {
        {1, 3600, 0, false}, {2, 3600, 0, false}, {1, 24, 96, false},    {2, 24, 96, false},
        {2, 24, 96, true},   {2, 24, 127, true},  {24, 24, 127, false},  {23, 24, 36, false},
        {0, 24, 0, true},    {1, 256, 1, true},   {255, 256, 126, true}, {120, 256, 45, false}};
    for (unsigned i = 0; i < sizeof steps / sizeof *steps; i++) {
        TransportState now = steps[i];
        skin_transport_update(screen, &last, &now);
        skin_transport(reference, now.seconds, now.total, now.volume, now.paused);
        assert(!memcmp(reference, screen, sizeof reference));
        last = now;
    }
    for (int selected = 0; selected <= 1; selected++) {
        skin_draw(screen, true, -1);
        skin_music(screen, selected);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
        skin_transport(screen, selected ? 30 : 0, 30, selected ? 127 : 0, selected);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
        skin_draw(screen, true, -1);
        for (int i = 0; i < 4; i++)
            skin_slot(screen, i, selected);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
        skin_draw(screen, true, -1);
        for (int i = 0; i < 4; i++)
            skin_app_row(screen, i, selected);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
    skin_draw(screen, false, -1);
    assert(skin_browser_clock(screen, 2026, 12, 28, 23, 59));
    uint16_t ink;
    assert(skin_error(screen, &ink) && (ink & 0x8000));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    for (int pressed = -1; pressed <= 1; pressed++) {
        skin_draw(screen, true, -1);
        skin_confirm_press(screen, pressed);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
    skin_panel(screen, BOOK_PREVIEW);
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    skin_draw(screen, false, -1);
    assert(skin_browser_clock(screen, 2026, 12, 28, 23, 59));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    skin_clear_clock(screen);
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    skin_draw(screen, true, -1);
    for (int frame = 0; frame < 8; frame++)
        assert(skin_hold(screen, frame * 32 + 16, 144, frame));
    for (int i = 0; i < 12; i++)
        skin_radio(screen, i, i == 3);
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    skin_draw(screen, true, -1);
    for (unsigned mode = REPEAT_ONE; mode <= SHUFFLE; mode++) {
        assert(skin_order(screen, mode));
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
    assert(!skin_order(screen, ONCE) && !skin_order(screen, IN_ORDER));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    for (unsigned h = 0; h <= 12; h += 12) {
        skin_draw(screen, false, -1);
        assert(skin_browser_time(screen, 2026, 12, 28, h, 5, true));
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
        for (unsigned style = 0; style < 3; style++) {
            assert(skin_clock_display(screen, h, 5, style, style, true));
            assert(fwrite(screen, 2, 49152, stdout) == 49152);
        }
    }
    for (int large = 0; large < 2; large++) {
        skin_classic_wall(screen, true);
        int pitch = large ? 34 : 18;
        for (int y = -8; y < 192; y += pitch)
            skin_classic_row(screen, y, 0, large, y == pitch - 8, false);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
    skin_classic_wall(screen, false);
    assert(skin_classic_clock(screen, false, "2026/12/28", "PM10:52:07"));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    skin_classic_wall(screen, true);
    assert(skin_system_menu(screen, 2));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    const unsigned panels[] = {0, 1, CUSTOM_TOP, CUSTOM_BOTTOM, MEMO_BOTTOM, MEMO_TOP};
    for (unsigned i = 0; i < sizeof panels / sizeof *panels; i++) {
        assert(skin_page(screen, panels[i]));
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
    skin_memo_info(screen);
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    for (unsigned x = 0; x <= 300; x += 75) {
        skin_wall_progress(screen, x);
        assert(fwrite(screen + 176 * 256, 2, 4096, stdout) == 4096);
    }
    assert(skin_image_overlay(screen));
    assert(fwrite(screen, 2, 49152, stdout) == 49152);
    for (unsigned step = 0; step < 4; step++) {
        skin_classic_wall(screen, true);
        skin_press(step == 3 ? 99 : -1);
        skin_scroll_at(screen, 12, DOUBLE_ROWS, step * 72, 0);
        assert(fwrite(screen, 2, 49152, stdout) == 49152);
    }
}
