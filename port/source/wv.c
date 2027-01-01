#include "wv.h"
#include "../codecs/wavpack/include/wavpack.h"
#include <stdlib.h>

static WavpackContext *ctx;
static unsigned channels, bytes, length, cursor;
void wv_close(void)
{
    if (ctx)
        ctx = WavpackCloseFile(ctx);
}
bool wv_open(const char *path, unsigned *hz, unsigned *frames)
{
    wv_close();
    char err[128];
    ctx = WavpackOpenFileInput(path, err, 0, 0);
    if (!ctx)
        return false;
    int mode = WavpackGetMode(ctx);
    int64_t n = WavpackGetNumSamples64(ctx);
    unsigned rate = WavpackGetSampleRate(ctx);
    channels = WavpackGetNumChannels(ctx);
    bytes = WavpackGetBytesPerSample(ctx);
    if (!(mode & MODE_LOSSLESS) || (mode & (MODE_HYBRID | MODE_FLOAT)) || n <= 0 ||
        n > UINT32_MAX || rate < 8000 || rate > 48000 || !channels || channels > 2 || !bytes ||
        bytes > 3) {
        wv_close();
        return false;
    }
    *hz = rate;
    *frames = length = n;
    cursor = 0;
    return true;
}
bool wv_seek(unsigned sample)
{
    if (!ctx || sample >= length || !WavpackSeekSample(ctx, sample))
        return false;
    cursor = sample;
    return true;
}
unsigned wv_read(int16_t *dst, unsigned count, bool *error)
{
    if (!ctx)
        return 0;
    unsigned done = 0;
    int32_t block[256];
    while (done < count && cursor < length) {
        unsigned n = count - done;
        if (n > 128)
            n = 128;
        if (n > length - cursor)
            n = length - cursor;
        if (WavpackUnpackSamples(ctx, block, n) != n || WavpackGetNumErrors(ctx)) {
            *error = true;
            break;
        }
        for (unsigned i = 0; i < n; i++) {
            for (unsigned c = 0; c < 2; c++) {
                int32_t v = block[i * channels + (channels == 2 ? c : 0)];
                *dst++ = bytes == 1 ? v * 256 : bytes == 2 ? v : v >> 8;
            }
        }
        done += n;
        cursor += n;
    }
    return done;
}
