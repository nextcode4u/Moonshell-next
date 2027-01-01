#include <nds.h>
#include "labels.h"

// Encoded label bytes arrive in pairs. The font and map have separate
// regions of BG VRAM. Map block 12 follows the font, including the first 96 ASCII tiles.
bool label_character(void *context, char c)
{
    PrintConsole *con = context;
    static unsigned lead;
    unsigned code = (unsigned char)c;
    if (code < 128) {
        lead = 0;
        return false;
    }
    if (!lead) {
        lead = code;
        return true;
    }
    unsigned id = ((lead - 128) << 7) | (code - 128);
    lead = 0;
    const unsigned char *rows = label_rows(id);
    if (!rows)
        return false;
    // Use libnds to apply line wrap and preserve cursor/palette state.
    consolePrintChar(' ');
    if (con->cursorX < 1 || con->cursorY < 0 || con->cursorY >= con->windowHeight)
        return true;
    unsigned tile = 96 + id % LABEL_TILE_CAP;
    volatile uint16_t *out = con->fontBgGfx + 16 * tile;
    for (int i = 0; i < 8; i++) {
        unsigned row = 0;
        for (int x = 0; x < 8; x++)
            if (rows[i] & (128 >> x))
                row |= 15u << (x * 4);
        *out++ = row;
        *out++ = row >> 16;
    }
    unsigned index =
        (con->cursorY + con->windowY) * con->consoleWidth + con->cursorX - 1 + con->windowX;
    con->fontBgMap[index] = (con->fontBgMap[index] & 0xf000) | tile;
    return true;
}
