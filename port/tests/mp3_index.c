#include "../source/mp3_index.h"
#include <assert.h>
#include <string.h>

static void check_window(void)
{
    static unsigned char input[2 * MP3_WINDOW], out[MP3_WINDOW];
    for (unsigned i = 0; i < sizeof input; i++)
        input[i] = i % 251;
    for (unsigned i = 0; i < 3; i++)
        memcpy(input + 512 + i * 384, "\xff\xfb\x94\x64", 4);
    FILE *f = tmpfile();
    assert(f && fwrite(input, 1, sizeof input, f) == sizeof input);
    const unsigned ends[] = {1664, MP3_PROBE, MP3_PROBE + 512, 16895, 16896, sizeof input};
    for (unsigned i = 0; i < sizeof ends / sizeof ends[0]; i++) {
        unsigned want = ends[i] - 512;
        if (want > MP3_WINDOW)
            want = MP3_WINDOW;
        assert(mp3_seek_window(f, 17, ends[i], 48000, out) == want);
        assert(!memcmp(out, input + 512, want) && ftell(f) == 512 + (long)want);
    }
    assert(!mp3_seek_window(f, 513, sizeof input, 48000, out));
    assert(!mp3_seek_window(f, 16, 1663, 48000, out));
    assert(!mp3_seek_window(f, 0, sizeof input, 44100, out));
    assert(!mp3_seek_window(f, 0, 0, 48000, out));
    fclose(f);
    puts("PASS aligned seek data, next byte, short windows and rejected MPEG frames");
}

static void check_vbri(void)
{
    unsigned char frame[384] = {255, 251, 148, 0};
    unsigned char *v = frame + 36;
    memcpy(v, "VBRI", 4);
    v[5] = 1;
    v[12] = 150; // 38400 bytes
    v[17] = 100;
    v[19] = 2;
    v[21] = 128;
    v[23] = 1;
    v[25] = 50;
    v[26] = 75;
    v[27] = 225;
    Mp3Index idx = mp3_index(frame, sizeof frame, 38400);
    assert(idx.samples == 115200 && idx.has_toc && mp3_offset(&idx, 57600) == 9600);
    for (unsigned i = 0; i < idx.samples; i += 100)
        assert(mp3_offset(&idx, i) <= mp3_offset(&idx, i + 100));
    for (unsigned n = 0; n < 64; n++)
        assert(!mp3_index(frame, n, 38400).has_toc);
    assert(!mp3_index(frame, sizeof frame, 38399).samples);
    v[27] = 226;
    idx = mp3_index(frame, sizeof frame, 38400);
    assert(idx.samples && !idx.has_toc && mp3_offset(&idx, 57600) == 19200);
    v[23] = 4;
    memset(v + 26, 255, 8);
    assert(!mp3_index(frame, sizeof frame, 38400).has_toc);
    v[25] = 0;
    assert(!mp3_index(frame, sizeof frame, 38400).has_toc);
    v[5] = 2;
    assert(!mp3_index(frame, sizeof frame, 38400).samples);
    puts("PASS VBRI duration, uneven seek groups, invalid metadata and linear fallback");
}

int main(int argc, char **argv)
{
    check_window();
    check_vbri();
    unsigned char tag[48] = "ID3\003\000\000\000\000\000\000ID3\004\000\020";
    FILE *f = tmpfile();
    unsigned at;
    unsigned char stream[1600] = {0xff, 0xfd, 0x6a, 0x6f, 0xff, 0xfb, 0x94, 0};
    for (int j = 0; j < 3; j++)
        memcpy(stream + 66 + 384 * j, "\xff\xfb\x94\x64", 4);
    assert(mp3_sync(stream, sizeof stream, 48000) == 66);
    assert(mp3_sync(stream, sizeof stream, 44100) == sizeof stream);
    for (unsigned n = 0; n < 66 + 3 * 384; n++)
        assert(mp3_sync(stream, n, 48000) == n);
    unsigned char lsf[600] = {0};
    for (int j = 0; j < 3; j++)
        memcpy(lsf + 17 + 192 * j, "\xff\xf3\x84\x00", 4);
    assert(mp3_sync(lsf, sizeof lsf, 24000) == 17);
    assert(f && fwrite(tag, 1, sizeof tag, f) == sizeof tag);
    assert(mpeg_start(f, sizeof tag, &at) && at == 30);
    assert(!mpeg_start(f, 28, &at));
    rewind(f);
    tag[8] = 255;
    assert(fwrite(tag, 1, sizeof tag, f) == sizeof tag && !mpeg_start(f, sizeof tag, &at));
    fclose(f);
    unsigned char first[384] = {255, 251, 148, 0};
    memcpy(first + 36, "Xing", 4);
    first[43] = 7;
    first[47] = 100;
    first[50] = 150;
    for (int i = 0; i < 100; i++)
        first[52 + i] = i * 2;
    Mp3Index idx = mp3_index(first, sizeof first, 38400);
    assert(idx.samples == 115200 && idx.has_toc && mp3_offset(&idx, 57600) == 15000);
    assert(mp3_offset(&idx, 115200) == 38400 && mp3_offset(&idx, 115199) < 38400);
    assert(!mp3_index(first, 39, 38400).samples);
    assert(!mp3_index(first, 384, 30000).samples);
    memcpy(first + 152, "LAME", 4);
    first[173] = 0x24;
    first[174] = 0x02;
    first[175] = 0xf4;
    Mp3Trim trim = mp3_trim(first, sizeof first, &idx);
    assert(trim.skip == 2257 && trim.length == 115200 - 576 - 756);
    assert(!mp3_trim(first, 175, &idx).length);
    first[174] = 0;
    assert(!mp3_trim(first, sizeof first, &idx).length);
    assert(mp3_first_frame(first, 384, 48000) == 384);
    assert(!mp3_first_frame(first, 383, 48000));
    assert(!mp3_first_frame(first, 384, 44100));
    first[90] = 0;
    assert(!mp3_index(first, 384, 38400).has_toc);
    for (int i = 1; i < argc; i++) {
        FILE *in = fopen(argv[i], "rb");
        assert(in && !fseek(in, 0, SEEK_END));
        unsigned size = ftell(in);
        assert(mpeg_start(in, size, &at) && !fseek(in, at, SEEK_SET));
        assert(fread(first, 1, sizeof first, in) == sizeof first);
        idx = mp3_index(first, sizeof first, size - at);
        assert(idx.samples && idx.bytes && idx.has_toc);
        unsigned prev = 0;
        for (unsigned j = 0; j < 1000; j++) {
            unsigned offset = mp3_offset(&idx, (uint64_t)idx.samples * j / 1000);
            assert(offset >= prev && offset < idx.bytes);
            prev = offset;
        }
        fclose(in);
    }
    printf("PASS MP3 ID3 boundaries, duration, seek interpolation and %d library files\n",
           argc - 1);
}
