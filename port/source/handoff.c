// ARM9 handoff adapted from Gloam Shell NDX launch_platform.c (GPL-3.0).
#include "handoff.h"
#include "launch.h"
#include "accessories.h"
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

static bool region(const uint32_t *h, unsigned size, unsigned low, unsigned high, bool extended)
{
    if (extended && !h[3])
        return true;
    return h[0] >= 0x170 && h[0] < size && h[3] && h[3] <= size - h[0] && h[2] >= low &&
           h[2] < high && h[3] <= high - h[2] && !(h[2] & 3) &&
           (extended || (h[1] >= h[2] && h[1] - h[2] < h[3]));
}

bool homebrew_header(FILE *f, bool dsi)
{
    uint32_t h[128];
    if (!f || fseek(f, 0, SEEK_END))
        return false;
    long size = ftell(f);
    if (size < 512 || size > 0x10000000 || fseek(f, 0, SEEK_SET) ||
        fread(h, 1, sizeof h, f) != sizeof h)
        return false;
    // Retail titles belong in a game launcher. Accept conventional homebrew
    // IDs and the legacy executable-header branch used by MoonShell tools.
    if (h[3] != 0x23232323 && h[0] != 0xea00002e && h[3] != 0x2e53444e)
        return false;
    if (!region(h + 8, size, 0x02000000, 0x023f4000, false) ||
        !(region(h + 12, size, 0x02000000, 0x02400000, false) ||
          region(h + 12, size, 0x037f0000, 0x03810000, false)))
        return false;
    bool enhanced = dsi && (h[4] & (1 << 17));
    if (enhanced) {
        if (size < 4096 || !region(h + 112, size, 0x02000000, 0x02ff4000, true) ||
            !region(h + 116, size, 0x02000000, 0x03000000, true))
            return false;
    }
    // All executable sections are loaded before either CPU starts. Reject a
    // later section clobbering a live image, including the DSi extensions.
    const uint32_t *sections[] = {h + 8, h + 12, h + 112, h + 116};
    for (int i = 0; i < (enhanced ? 4 : 2); i++) {
        const uint32_t *a = sections[i];
        if (!a[3])
            continue;
        for (int j = 0; j < i; j++) {
            const uint32_t *b = sections[j];
            if (b[3] && a[2] < b[2] + b[3] && b[2] < a[2] + a[3])
                return false;
        }
    }
    return true;
}
#ifndef HOST_CHECK
#include <nds.h>
#include <nds/arm9/dldi.h>
#include <stdlib.h>
#include <strings.h>

extern const unsigned char msn_loader_start[], msn_loader_end[];
extern const unsigned char msn_return_start[], msn_return_end[], msn_stub_start[], msn_stub_end[];
static char self[MEDIA_PATH];

void return_target(const char *exe)
{
    struct __bootstub *stub = __system_bootstub;
    // Disarm only our own stub on re-entry. START should not loop into this app.
    if (stub->bootsig == BOOTSIG && stub->bootsize >= msn_return_end - msn_return_start &&
        !memcmp((uint8_t *)stub + (msn_stub_end - msn_stub_start) + 36, msn_return_start + 36, 64))
        stub->bootsig = 0;
    if (!exe || strlen(exe) >= sizeof self)
        return;
    const char *ext = strrchr(exe, '.');
    if (!ext || strcasecmp(ext, ".nds") || (strncmp(exe, "sd:/", 4) && strncmp(exe, "fat:/", 5)))
        return;
    strcpy(self, exe);
}

// Keep the caller's stub if the original path or driver cannot be recovered.
// Exiting the launched program is cooperative and depends on its runtime.
static void prepare_return(bool sd)
{
    if (!self[0] || sd != (!strncmp(self, "sd:/", 4)))
        return;
    unsigned prefix = msn_stub_end - msn_stub_start, size = msn_return_end - msn_return_start;
    struct stat st;
    if (prefix + size > 0x6000 || stat(self, &st) || st.st_ino < 2 || !S_ISREG(st.st_mode))
        return;
    if (!sd && io_dldi_data->driverSize > 13)
        return;
    const uint32_t *head = (const uint32_t *)msn_return_start;
    unsigned args = strlen(self) + 1;
    unsigned payload = (head[4] + args + 3) & ~3u;
    if (head[6] > size - 8192 || head[4] < size || prefix + payload > 0x6000)
        return;
    struct __bootstub *stub = __system_bootstub;
    memcpy(stub, msn_stub_start, prefix);
    uint32_t *loader = (void *)((uint8_t *)stub + prefix);
    memcpy(loader, head, size);
    if (!sd) {
        DLDI_INTERFACE *copy = (void *)((uint8_t *)loader + head[6]);
        memcpy(copy, io_dldi_data, 1u << io_dldi_data->driverSize);
        copy->allocatedSize = 13;
        dldiRelocate(copy, (void *)(0x06000000 + head[6]));
    }
    memset((uint8_t *)loader + size, 0, payload - size);
    memcpy((uint8_t *)loader + head[4], self, args);
    loader[5] = args;
    loader[1] = st.st_ino;
    loader[2] = 1;
    loader[3] = !sd;
    loader[7] = sd;
    loader[8] = isDSiMode();
    stub->arm9reboot = (VoidFn)(0x02ff4000u + (uintptr_t)stub->arm9reboot);
    stub->arm7reboot = (VoidFn)(0x02ff4000u + (uintptr_t)stub->arm7reboot);
    stub->bootsize = payload;
}

const char *handoff(const char *application, const char *media)
{
    struct stat st;
    bool sd = !strncmp(application, "sd:/", 4);
    if ((!sd && strncmp(application, "fat:/", 5)) || (sd && !isDSiMode()))
        return "Unsupported storage";
    if (stat(application, &st) || st.st_ino < 2 || !S_ISREG(st.st_mode))
        return "App unavailable";
    FILE *f = fopen(application, "rb");
    bool valid = homebrew_header(f, isDSiMode());
    if (f)
        fclose(f);
    if (!valid)
        return "Unsupported NDS homebrew";
    unsigned bytes = msn_loader_end - msn_loader_start;
    const uint32_t *header = (const uint32_t *)msn_loader_start;
    unsigned offset = (header[4] + 3) & ~3u;
    unsigned first = strlen(application) + 1, args = first + (media ? strlen(media) + 1 : 0);
    if (bytes > 98304 || offset < bytes || offset > 120 * 1024 || args > 2 * MEDIA_PATH)
        return "Invalid loader layout";
    uint32_t *image = calloc(1, offset + args + 4);
    if (!image)
        return "Not enough memory";
    memcpy(image, header, bytes);
    if (!sd) {
        const DLDI_INTERFACE *driver = io_dldi_data;
        if (!driver || !dldiIsValid(driver) || driver->driverSize < 7 || driver->driverSize > 15 ||
            image[6] > bytes - 32768) {
            free(image);
            return "Unsupported DLDI driver";
        }
        DLDI_INTERFACE *copy = (void *)((uint8_t *)image + image[6]);
        memcpy(copy, driver, 1u << driver->driverSize);
        copy->allocatedSize = 15;
        dldiRelocate(copy, (void *)(0x06000000 + image[6]));
    }
    image[1] = st.st_ino;
    image[2] = 1;
    image[3] = !sd;
    image[4] = offset;
    image[5] = args;
    image[7] = sd;
    image[8] = isDSiMode();
    memcpy((char *)image + offset, application, first);
    if (media)
        memcpy((char *)image + offset + first, media, args - first);
    const char *root = strchr(application, '/');
    if (media && root && !strncmp(root, "/moonshl2/extlink/", 18) &&
        !publish_ext0(application, media)) {
        free(image);
        return "Cannot prepare extlink.dat";
    }
    prepare_return(sd);
    DC_FlushAll();
    irqDisable(IRQ_ALL);
    VRAM_C_CR = VRAM_ENABLE | VRAM_C_LCD;
    volatile uint32_t *dst = (volatile uint32_t *)0x06840000;
    for (unsigned i = 0; i < (offset + args + 3) / 4; i++)
        dst[i] = image[i];
    DC_FlushAll();
    VRAM_C_CR = VRAM_ENABLE | VRAM_C_ARM7_0x06000000;
    REG_EXMEMCNT |= ARM7_OWNS_ROM | ARM7_OWNS_CARD;
    *(volatile uint32_t *)0x02FFFFFC = 0;
    *(volatile uint32_t *)0x02FFFE04 = 0xE59FF018;
    *(volatile uint32_t *)0x02FFFE24 = 0x02FFFE04;
    resetARM7(0x06000000);
    swiSoftReset();
    return "Launch failed";
}
#endif
