#include "alignment.h"
#include <string.h>

// Match the original CHK16BIT.BIN format. Check the aligned baseline first
// so a damaged fixture cannot be mistaken for a half-word alignment issue.
static int attempt(const char *path, unsigned offset, PatternRead read_pattern)
{
    static _Alignas(32) uint8_t storage[608];
    memset(storage, 0xa5, sizeof storage);
    int status = read_pattern(path, storage + offset);
    if (status <= 0)
        return status;
    for (unsigned i = 0; i < sizeof storage; i++) {
        unsigned n = i - offset;
        unsigned expected = n >= 512 ? 0xa5 : (n & 1) ? 255 - n / 2 : n / 2;
        if (storage[i] != expected)
            return -1;
    }
    return 1;
}

Alignment alignment_test(const char *path, bool skip_half, PatternRead read_pattern)
{
    int status = attempt(path, 32, read_pattern);
    if (status <= 0)
        return status ? ALIGN_ERROR : ALIGN_MISSING;
    if (skip_half || attempt(path, 34, read_pattern) != 1)
        return ALIGN_WORD;
    return ALIGN_BOTH;
}

#ifndef HOST_CHECK
#include <blocksds_version.h>
#if BLOCKSDS_VERSION_EQUALS(2, 1, 0) && !defined(PORTABLE_DIRECTORY)
#define f_open libnds_f_open
#define f_read libnds_f_read
#define f_close libnds_f_close
#include "../fatfs/ff.h"
static int read_pattern(const char *path, uint8_t *dst)
{
    FIL file;
    FRESULT result = f_open(&file, path, FA_READ);
    if (result != FR_OK)
        return result == FR_NO_PATH || result == FR_NO_FILE ? 0 : -1;
    UINT n = 0;
    bool ok = f_size(&file) == 512 && f_read(&file, dst, 512, &n) == FR_OK && n == 512;
    return f_close(&file) == FR_OK && ok ? 1 : -1;
}
#endif
Alignment alignment_probe(bool skip_half)
{
#if BLOCKSDS_VERSION_EQUALS(2, 1, 0) && !defined(PORTABLE_DIRECTORY)
    static const char *paths[] = {"/moonshell-next/chk16bit.bin", "/Moon tests/chk16bit.bin", "/moonshl2/internal/chk16bit.bin",
                                  "/fishell2/internal/chk16bit.bin"};
    for (unsigned i = 0; i < sizeof paths / sizeof *paths; i++) {
        Alignment result = alignment_test(paths[i], skip_half, read_pattern);
        if (result != ALIGN_MISSING)
            return result;
    }
#else
    (void)skip_half;
#endif
    return ALIGN_MISSING;
}
#endif
