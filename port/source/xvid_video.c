#include "xvid_video.h"
#include "../codecs/xvid/xvid.h"
#include <stdlib.h>
#include <string.h>

static void *handle;
static uint8_t *buffer;
static unsigned rows;

void xv_close(void)
{
    if (handle)
        xvid_decore(handle, XVID_DEC_DESTROY, NULL, NULL);
    handle = NULL;
    free(buffer);
    buffer = NULL;
}
bool xv_open(unsigned height)
{
    xv_close();
    if (!height || height > 192 || height % 2)
        return false;
    xvid_gbl_init_t init = {.version = XVID_VERSION, .cpu_flags = XVID_CPU_FORCE};
    if (xvid_global(NULL, 0, &init, NULL) < 0)
        return false;
    xvid_dec_create_t dec = {.version = XVID_VERSION, .width = 256, .height = height};
    buffer = malloc(65536 + 256);
    if (!buffer || xvid_decore(NULL, XVID_DEC_CREATE, &dec, NULL) < 0) {
        xv_close();
        return false;
    }
    handle = dec.handle;
    rows = height;
    return true;
}
bool xv_frame(FILE *f, unsigned offset, unsigned size, uint16_t *screen)
{
    if (!handle || size < 5 || size > 65536 || fseek(f, offset, SEEK_SET) ||
        fread(buffer, 1, size, f) != size)
        return false;
    memset(buffer + size, 0, 256);
    // Only a single I or P picture per packet. B-frames require reordering.
    unsigned pictures = 0;
    for (unsigned i = 0; i + 4 < size; i++)
        if (!memcmp(buffer + i, "\0\0\1\xb6", 4)) {
            if (++pictures > 1 || buffer[i + 4] >= 128)
                return false;
        }
    if (!pictures)
        return false;
    unsigned used = 0;
    for (int pass = 0; pass < 6 && used < size; pass++) {
        xvid_dec_frame_t frame = {.version = XVID_VERSION,
                                  .general = XVID_LOWDELAY,
                                  .bitstream = buffer + used,
                                  .length = size - used};
        xvid_dec_stats_t stats = {.version = XVID_VERSION};
        frame.output.csp = screen ? XVID_CSP_RGB555 : XVID_CSP_NULL;
        if (screen) {
            frame.output.plane[0] = screen + (192 - rows) * 128;
            frame.output.stride[0] = 512;
        }
        int n = xvid_decore(handle, XVID_DEC_DECODE, &frame, &stats);
        if (n < 0)
            return false;
        if (stats.type == XVID_TYPE_IVOP || stats.type == XVID_TYPE_PVOP)
            return true;
        if (!n || (unsigned)n > size - used)
            return false;
        used += n;
    }
    return false;
}
