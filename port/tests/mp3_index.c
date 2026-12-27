#include "../source/mp3_index.h"
#include <assert.h>
#include <string.h>

int main(int argc, char **argv)
{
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
