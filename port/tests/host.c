#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/wave.h"
#include "../source/skin.h"
#include "../source/splash.h"
#include "../source/calendar.h"
#include "../source/settings.h"
#include "../source/art.h"
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../stb/stb_image.h"

static void wave_tests(void)
{
    unsigned char wav[] = {'R', 'I', 'F',  'F',  50, 0, 0, 0,   'W', 'A', 'V',  'E',
                           'J', 'U', 'N',  'K',  1,  0, 0, 0,   1,   0,   'f',  'm',
                           't', ' ', 16,   0,    0,  0, 1, 0,   1,   0,   0x40, 0x1f,
                           0,   0,   0x40, 0x1f, 0,  0, 1, 0,   8,   0,   'd',  'a',
                           't', 'a', 4,    0,    0,  0, 0, 128, 255, 64};
    Wave w;
    int16_t pcm[8];
    for (unsigned i = 0; i <= sizeof(wav); i++) {
        FILE *f = tmpfile();
        assert(f);
        assert(fwrite(wav, 1, i, f) == i);
        assert(wave_open(f, &w) == (i == sizeof(wav)));
        if (i == sizeof(wav)) {
            assert(w.rate == 8000 && w.start == 54 && w.bytes == 4);
            assert(wave_read(f, &w, 0, pcm, 8) == 4);
            assert(pcm[0] == -32768 && pcm[1] == -32768 && pcm[2] == 0 && pcm[4] == 32512);
            assert(wave_read(f, &w, 4, pcm, 1) == 0);
        }
        fclose(f);
    }
    for (int i = 0; i < 4; i++) {
        unsigned index = (unsigned[]){16, 32, 44, 50}[i];
        unsigned char old = wav[index];
        wav[index] = 255;
        FILE *f = tmpfile();
        assert(f && fwrite(wav, 1, sizeof(wav), f) == sizeof(wav));
        assert(!wave_open(f, &w));
        fclose(f);
        wav[index] = old;
    }
    wav[32] = 2;
    wav[38] = 0;
    wav[39] = 125;
    wav[42] = 4;
    wav[44] = 16;
    FILE *f = tmpfile();
    assert(f && fwrite(wav, 1, sizeof(wav), f) == sizeof(wav));
    assert(wave_open(f, &w) && wave_read(f, &w, 0, pcm, 1) == 1);
    assert(pcm[0] == -32768 && pcm[1] == 16639);
    fclose(f);
    // A bounded DPG audio segment, with one float sample in each test.
    wav[30] = 3;
    wav[32] = 1;
    wav[44] = 32;
    uint32_t samples[] = {0x3f000000, 0xbf000000, 0x40000000, 0xbf800000, 0x7fc00000, 0x7f800000};
    int expected[] = {16384,-16384,32767,-32768,0,0};
    for (unsigned i = 0; i < sizeof samples / sizeof *samples; i++) {
        memcpy(wav+54, samples+i, 4);
        f=tmpfile();
        assert(f && fwrite("DPG0",1,4,f)==4 && fwrite(wav,1,sizeof wav,f)==sizeof wav);
        assert(!wave_open_range(f,&w,4,sizeof wav-1));
        assert(wave_open_range(f,&w,4,sizeof wav) && w.floating);
        assert(wave_read(f,&w,0,pcm,1)==1 && pcm[0]==expected[i] && pcm[0]==pcm[1]);
        fclose(f);
    }
}

static void artwork_tests(void)
{
    unsigned char tag[] = {'I', 'D', '3', 3,   0,  0, 0, 0, 0,   27,  'A', 'P', 'I',
                           'C', 0,   0,   0,   17, 0, 0, 0, 'i', 'm', 'a', 'g', 'e',
                           '/', 'p', 'n', 'g', 0,  3, 0, 1, 2,   3,   4};
    for (int v = 3; v <= 4; v++) {
        tag[3] = v;
        for (unsigned i = 0; i <= sizeof(tag); i++) {
            FILE *f = tmpfile();
            assert(f && fwrite(tag, 1, i, f) == i);
            TrackInfo info;
            id3_scan(f, &info, true);
            bool success = info.bytes > 0;
            assert(success == (i == sizeof(tag)));
            if (success)
                assert(info.offset == 33 && info.bytes == 4);
            fclose(f);
        }
    }
}

static bool stop_splash(unsigned ticks) { return ticks == 0; }
static void corrupt_media(void)
{
    // Check bounded reads on small, deterministic corrupt files without
    // invoking full playback or leaving files on the SD card.
    unsigned char b[640];
    uint32_t random = 0x4213;
    FILE *f = tmpfile();
    assert(f);
    for (unsigned i = 0; i < 2000; i++) {
        for (unsigned j = 0; j < sizeof b; j++) {
            random = random * 1664525u + 1013904223u;
            b[j] = random >> 24;
        }
        memcpy(b, "RIFF", 4);
        memcpy(b + 8, "WAVEfmt ", 8);
        b[4] = 120;
        b[5] = 2;
        b[6] = b[7] = 0;
        b[16] = 16;
        b[17] = b[18] = b[19] = 0;
        rewind(f);
        assert(fwrite(b, 1, sizeof b, f) == sizeof b);
        fflush(f);
        Wave w;
        if (wave_open(f, &w))
            assert(w.bytes <= sizeof b - w.start);
        memcpy(b, "ID3", 3);
        b[3] = 3 + (i & 1);
        b[4] = 0;
        b[5] = 0;
        b[6] = b[7] = 0;
        b[8] = 4;
        b[9] = 118;
        rewind(f);
        assert(fwrite(b, 1, sizeof b, f) == sizeof b);
        rewind(f);
        TrackInfo track = {0};
        id3_scan(f, &track, true);
        if (track.bytes)
            assert(track.offset >= 0 && (size_t)track.offset <= sizeof b &&
                   track.bytes <= sizeof b - (size_t)track.offset);
    }
    fclose(f);
    puts("PASS 4000 malformed RIFF and ID3 inputs");
}

int main(int argc, char **argv)
{
    static uint16_t splash[256 * 192];
    assert(splash_play("test.ani", splash, NULL) && splash[0] == 0x8001 && splash[2] == 0xffee);
    assert(!splash_play("test.ani", splash, stop_splash));
    assert(!splash_play("bad.ani", splash, NULL));
    assert(!splash_play("palette.ani", splash, stop_splash));
    assert(splash[0] == 0x801f && splash[49151] == 0x83e0);
    assert(splash_play("palette.ani", splash, NULL));
    assert(splash[0] == 0xfc00 && splash[49151] == 0x801f);
    assert(!splash_play("short.ani", splash, NULL));
    assert(!splash_play("color.ani", splash, NULL));
    assert(!splash_play("distance.ani", splash, NULL));
    assert(!splash_play("overrun.ani", splash, NULL));
    if (getenv("TEST_SPLASH"))
        assert(splash_play(getenv("TEST_SPLASH"), splash, NULL));
    puts("PASS startup key frame, sparse updates, cancel and bounds");
    assert(argc >= 2);
    unsigned char tags[] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0,   29,  'T', 'I',  'T',
                            '2', 0,   0,   0, 4, 0, 0, 0, 'A', 27,  'B', 'T',  'P',
                            'E', '1', 0,   0, 0, 5, 0, 0, 1,   255, 254, 0xe5, 0x65};
    FILE *song = tmpfile();
    assert(song && fwrite(tags, 1, sizeof(tags), song) == sizeof(tags));
    TrackInfo info;
    id3_scan(song, &info, false);
    assert(!strcmp(info.title, "A B") && !strcmp(info.artist, "日") && info.bytes == 0);
    fclose(song);
    corrupt_media();
    artwork_tests();
    puts("PASS ID3v2.3/2.4 artwork offsets and truncation");
    wave_tests();
    for (unsigned k = 3; k <= 4; k++) {
        unsigned char sample[] = {1, 2, 3, 4, 5, 6, 7, 8};
        FILE *w = tmpfile();
        assert(w);
        unsigned n = 2 * k;
        unsigned char hdr[44] = {'R', 'I',   'F', 'F', 36 + n, 0,   0,   0, 'W', 'A', 'V',
                                 'E', 'f',   'm', 't', ' ',    16,  0,   0, 0,   1,   0,
                                 2,   0,     64,  31,  0,      0,   0,   0, 0,   0,   n,
                                 0,   8 * k, 0,   'd', 'a',    't', 'a', n, 0,   0,   0};
        unsigned r = n * 8000;
        hdr[28] = r;
        hdr[29] = r >> 8;
        assert(fwrite("DPG", 1, 3, w) == 3 && fwrite(hdr, 1, 44, w) == 44 &&
               fwrite(sample, 1, n, w) == n);
        Wave wave;
        int16_t pair[2];
        assert(!wave_open_range(w, &wave, 3, n + 43));
        assert(wave_open_range(w, &wave, 3, n + 44) && wave_read(w, &wave, 0, pair, 1) == 1);
        assert(pair[0] == (int)(k * 256 + k - 1) && pair[1] == (int)(n * 256 + n - 1));
        fclose(w);
    }
    unsigned char ext[] = {'R', 'I', 'F', 'F', 64, 0,   0,   0,   'W', 'A', 'V', 'E', 'f', 'm', 't',
                           ' ', 40,  0,   0,   0,  254, 255, 1,   0,   64,  31,  0,   0,   0,   125,
                           0,   0,   4,   0,   32, 0,   22,  0,   24,  0,   4,   0,   0,   0,   1,
                           0,   0,   0,   0,   0,  16,  0,   128, 0,   0,   170, 0,   56,  155, 113,
                           'd', 'a', 't', 'a', 4,  0,   0,   0,   0,   0,   255, 127};
    for (int subtype = 1; subtype <= 3; subtype += 2) {
        ext[44] = subtype;
        FILE *input = tmpfile();
        Wave range;
        int16_t pair[2];
        assert(input && fwrite(ext, 1, sizeof ext, input) == sizeof ext);
        assert(wave_open(input, &range) == (subtype == 1));
        if (subtype == 1)
            assert(wave_read(input, &range, 0, pair, 1) == 1 && pair[0] == 32767 &&
                   pair[1] == 32767);
        fclose(input);
    }
    puts("PASS extensible PCM with 24 valid bits and unsupported subtype rejection");
    puts("PASS PCM chunks, padding, short reads, lengths and stereo conversion");
    for (int i = 1; i < argc; i++) {
        assert(skin_load(argv[i]));
        static uint16_t top[256 * 192], bottom[256 * 192];
        skin_draw(top, false, -1);
        assert(!skin_browser_clock(top,2026,0,1,1,1));
        if (skin_browser_clock(top,2026,12,31,23,59)) {
            memcpy(bottom,top,sizeof top);
            assert(skin_browser_clock(top,2026,12,31,23,59));
            assert(!memcmp(bottom,top,sizeof top));
        }
        skin_cache(false);
        skin_draw(bottom,true,5);
        skin_cache(true);
        assert(skin_load(argv[i]));
        static uint16_t cached[256*192];
        skin_draw(cached,true,5);
        assert(!memcmp(bottom,cached,sizeof cached));
        skin_draw(bottom, true, 4);
        assert(top[0] & 0x8000);
        assert(bottom[4 * 8 * 256] == (0x8000 | 4 | (11 << 5) | (16 << 10)));
        for (int large = 0; large <= 1; large++)
            if (skin_rows(large)) {
                for (unsigned i = 0; i < (large ? DOUBLE_ROWS : SINGLE_ROWS); i++)
                    skin_item(bottom, i, i % 8, large, i % 2);
                skin_item(bottom, 0, 6, large, false);
                skin_item(bottom, 1, 7, large, true);
                assert(!skin_item(bottom, 1, 8, large, true));
                assert(!skin_item(bottom, large ? DOUBLE_ROWS : SINGLE_ROWS, 0, large, false));
            }
        assert(scroll_target(0, 1000, 10, 32) == 0);
        assert(scroll_target(999, 1000, 10, 191) == 999);
        assert(scroll_target(10, 1000, 10, 46) == 0);
        assert(scroll_target(10, 1000, 10, 177) == 999);
        assert(scroll_target(2, 3, 5, 177) == 2);
        for (int y = 46; y < 177; y++)
            assert(scroll_target(0, 1000, 10, y) <= scroll_target(0, 1000, 10, y + 1));
        for (int y = 32; y < 192; y += 5) {
            skin_press(y);
            skin_scroll(bottom, 1000, 10, y);
        }
        for (unsigned frame = 0; frame < 8; frame++) {
            assert(skin_hold(bottom, 0, 0, frame));
            assert(skin_hold(bottom, 255, 191, frame));
        }
        assert(!skin_hold(bottom, 0, 0, 8));
        skin_press(-1);
        for (int slot = 0; slot < 12; slot++) {
            int y = 20 + slot % 6 * 16, x = slot / 6 * 128;
            assert(skin_radio_hit(x,y)==slot && skin_radio_hit(x+127,y+15)==slot);
            skin_radio(bottom,slot,false);
            skin_radio(bottom,slot,true);
        }
        assert(skin_radio_hit(0,19)<0 && skin_radio_hit(128,116)<0 && skin_radio_hit(256,25)<0);
        skin_confirm_press(bottom,1);
        assert(bottom[146*256+6] != bottom[146*256+134]);
        skin_confirm_press(bottom,-1);
        assert(bottom[146*256+6] != bottom[146*256+134]);
        for (int i = PAGE_WALL; i < WALL_COUNT; i++)
            skin_panel(bottom, i);
        for (int i = 0; i < 4; i++)
            skin_slot(bottom, i, i == 3);
        assert(!skin_slot(bottom, 4, true));
        for (int i = 0; i < 4; i++)
            skin_app_row(bottom, i, i == 3);
        assert(!skin_app_row(bottom, 4, true));
        skin_scroll(bottom, 1000, 10, 999);
        skin_scroll(bottom, 6, 5, 0);
        assert(!skin_playing(bottom, 5, true));
        if (i > 2)
            skin_playing(bottom, 4, true);
        bool clock = skin_clock(top, 23, 59, 0);
        if (strstr(argv[i], "fishell2/skins/default.skn"))
            assert(clock);
        assert(!skin_clock(top, 24, 0, 0) && !skin_clock(top, 0, 0, 3));
        for (unsigned j = 1; j <= 2; j++) {
            bool ok = skin_clock(top, 10, 35, j);
            if (strstr(argv[i], "stable/moonshl2/internal/"))
                assert(ok);
        }
        assert(calendar_days(1900, 2) == 28 && calendar_days(2000, 2) == 29);
        assert(calendar_start(2000, 1) == 6 && calendar_start(2024, 2) == 4);
        for (int m = 0; m < 4800; m++)
            assert((calendar_start(2000 + m / 12, 1 + m % 12) +
                    calendar_days(2000 + m / 12, 1 + m % 12)) %
                       7 ==
                   calendar_start(2000 + (m + 1) / 12, 1 + (m + 1) % 12));
        skin_options(top, false);
        skin_options(bottom, true);
        for (int row = 0; row < 9; row++) {
            int corner = (14 + row * 16) * 256 + 228;
            bottom[corner] = 0;
            skin_check(bottom, row, true);
            assert(bottom[corner] & 0x8000);
            skin_check(bottom, row, false);
        }
        bottom[158 * 256 + 228] = 0;
        skin_check(bottom, 9, true);
        assert(!bottom[158 * 256 + 228]);
        skin_confirm(bottom);
        assert(skin_confirm_hit(4, 144) == 1 && skin_confirm_hit(123, 183) == 1);
        assert(skin_confirm_hit(132, 144) == -1 && skin_confirm_hit(251, 183) == -1);
        assert(!skin_confirm_hit(124, 156) && !skin_confirm_hit(129, 180));
        assert(!skin_confirm_hit(40, 143) && !skin_confirm_hit(160, 184));
        assert((top[0] & 0x8000) && (bottom[49151] & 0x8000));
        if (i <= 2) {
            assert(skin_text(true, false, false) == 0x801f);
            assert(skin_text(false, false, false) == 0xffff);
            assert(skin_text(false, true, true) == 0x83ff);
            assert(skin_ink(INK_READER, false) == 0xc3ff);
            assert(skin_ink(INK_APP, false) == 0xffe0);
            assert(skin_ink(INK_APP_EMPTY, false) == 0x83ff);
            assert(skin_ink(INK_BOOK_TITLE, false) == 0xffe0);
            assert(skin_ink(INK_BOOK_PAGE, false) == 0x83ff);
            assert(skin_ink(INK_BOOK_EMPTY, true) == 0xfc00);
            assert(skin_ink(INK_BOOK_EMPTY, false) == 0xffff);
        }
        if (strstr(argv[i], "fishell2/skins/default.skn"))
            assert(skin_music_ready());
        if (i <= 2)
            assert(!skin_order(bottom, 2));
        assert(!skin_order_ready(99));
        skin_music(bottom, true);
        skin_music(bottom, false);
        bool transport = skin_transport_ready();
        if (i <= 2)
            assert(!transport);
        if (strstr(argv[i], "fishell2/skins/default.skn"))
            assert(transport);
        skin_transport(bottom, 0, 0, 0, false);
        skin_transport(bottom, 13, 25, 68, true);
        skin_transport(bottom, 25, 25, 127, false);
        assert(!skin_load("/dev/null"));
        assert(transport == skin_transport_ready());
    }
    puts("PASS skin loading and selection highlight");
    assert(settings_setup_needed(false, false));
    assert(!settings_setup_needed(true, false) && !settings_setup_needed(false, true));
    prefs.hide_photo_info = prefs.hide_photo_controls = true;
    prefs.photo_corner = 4;
    prefs.lid_music = prefs.gapless = prefs.resume_music = prefs.extra_buffer = true;
    prefs.meters = 2;
    prefs.eq = 3;
    prefs.slide_seconds = 30;
    prefs.keep_zoom = prefs.fast_pan = prefs.fast_drag = true;
    prefs.boot_check = prefs.menu_click = true;
    prefs.history = prefs.start_recent = true;
    assert(open_recent_on_start(&prefs, false, false));
    assert(!open_recent_on_start(&prefs, true, false));
    assert(!open_recent_on_start(&prefs, false, true));
    prefs.history = false;
    assert(!open_recent_on_start(&prefs, false, false));
    prefs.hide_readonly = prefs.hide_archive = prefs.hide_covers = true;
    prefs.hide_extensions = prefs.hide_nds = prefs.hide_sizes = prefs.hide_thumbnails = prefs.lock_folder = true;
    prefs.order = 4;
    prefs.hide_empty = false;
    prefs.screen_timeout = 10;
    prefs.clock_style = 2;
    prefs.clock_background = 1;
    prefs.clock_twelve = true;
    prefs.clock_delay = 30;
    prefs.language = 3;
    prefs.compact_browser = true;
    prefs.double_rows = true;
    strcpy(prefs.skin, "/Theme folder/Space = Moon.skn");
    prefs.player_home = true;
    prefs.music_buttons = 23;
    prefs.music = 55;
    assert(settings_save());
    prefs.music = 33;
    assert(settings_save());
    assert(settings_save());
    assert(!settings_setup_needed(false, false));
    prefs.repeat_setup = true;
    assert(settings_setup_needed(false, false) && !settings_setup_needed(true, false));
    prefs.hide_photo_info = prefs.hide_photo_controls = false;
    prefs.photo_corner = prefs.slide_seconds = 0;
    prefs.lid_music = prefs.gapless = prefs.resume_music = prefs.extra_buffer = false;
    prefs.meters = prefs.eq = 0;
    prefs.keep_zoom = prefs.fast_pan = prefs.fast_drag = false;
    prefs.repeat_setup = prefs.boot_check = prefs.menu_click = false;
    prefs.start_recent = false;
    prefs.hide_readonly = prefs.hide_archive = prefs.hide_covers = false;
    prefs.hide_extensions = prefs.hide_nds = prefs.hide_sizes = prefs.hide_thumbnails = prefs.lock_folder = false;
    prefs.order = 0;
    prefs.hide_empty = true;
    prefs.screen_timeout = 0;
    prefs.clock_style = prefs.clock_background = prefs.clock_delay = 0;
    prefs.clock_twelve = false;
    prefs.language = 0;
    prefs.compact_browser = false;
    prefs.double_rows = false;
    prefs.skin[0] = 0;
    prefs.music = 1;
    prefs.player_home = false;
    prefs.music_buttons = 0;
    settings_load();
    assert(prefs.music_buttons == 23 && prefs.player_home);
    assert(prefs.music == 33 && prefs.language == 3 && prefs.screen_timeout == 10);
    assert(prefs.hide_photo_info && prefs.hide_photo_controls);
    assert(prefs.photo_corner == 4 && prefs.slide_seconds == 30);
    assert(prefs.lid_music && prefs.gapless && prefs.meters == 2 && prefs.resume_music &&
           prefs.extra_buffer && prefs.eq == 3);
    assert(prefs.keep_zoom && prefs.fast_pan && prefs.fast_drag);
    assert(prefs.boot_check && prefs.menu_click && !prefs.repeat_setup);
    assert(prefs.start_recent && !prefs.history);
    assert(prefs.clock_style == 2 && prefs.clock_background == 1);
    assert(prefs.clock_twelve && prefs.clock_delay == 30);
    assert(prefs.order == 4);
    assert(prefs.hide_extensions && prefs.hide_nds && prefs.hide_sizes && prefs.hide_thumbnails && prefs.lock_folder);
    assert(prefs.hide_readonly && prefs.hide_archive && prefs.hide_covers && !prefs.hide_empty);
    assert(prefs.compact_browser);
    assert(prefs.double_rows && !strcmp(prefs.skin, "/Theme folder/Space = Moon.skn"));
    FILE *invalid = fopen("data/settings.ini", "wb");
    assert(invalid);
    fputs("music_volume=99999999999999999999\nshow_hidden=2\n", invalid);
    fclose(invalid);
    settings_load();
    assert(prefs.music == 55);
    assert(remove("data/settings.ini") == 0);
    settings_load();
    assert(prefs.music == 55);
    FILE *partial = fopen("data/settings.ini", "wb");
    assert(partial);
    fputs("; Moonshell-next 1\nmusic_volume=12\n", partial);
    fclose(partial);
    prefs.music = 1;
    settings_load();
    assert(prefs.music == 55);
    prefs.music = 77;
    assert(settings_save());
    assert(remove("data/settings.ini") == 0);
    settings_load();
    assert(prefs.music == 55);
    assert(remove("data/settings.bak") == 0);
    partial = fopen("data/settings.tmp", "wb");
    assert(partial);
    fputs("music_volume=43\n", partial);
    fclose(partial);
    settings_load();
    assert(prefs.music == 43);
    puts("PASS unchanged saves, interrupted settings writes and legacy temporary recovery");
    return 0;
}
