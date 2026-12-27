#pragma once
#include <stdbool.h>

// Never touch a Slot-2 device on behalf of a Slot-2 storage driver.
// An unknown bus is also left alone.
static inline bool expansion_allowed(bool dsi, bool slot1, bool slot2)
{
    return !dsi && slot1 && !slot2;
}

#ifndef HOST_CHECK
#include <nds.h>
#include <nds/arm9/dldi.h>

static inline bool expansion_detect(void)
{
    if (isDSiMode() || !io_dldi_data || !dldiIsValid(io_dldi_data))
        return false;
    unsigned flags = io_dldi_data->ioInterface.features;
    if (!expansion_allowed(false, flags & FEATURE_SLOT_NDS, flags & FEATURE_SLOT_GBA))
        return false;
    if (!peripheralSlot2IsDetected() && !peripheralSlot2Init(SLOT2_PERIPHERAL_EXTRAM))
        return false;
    return (peripheralSlot2GetSupportMask() & SLOT2_PERIPHERAL_EXTRAM) &&
           peripheralSlot2RamStart() && peripheralSlot2RamSize();
}
#endif
