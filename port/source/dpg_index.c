#include "dpg_index.h"

// Use an embedded GOP table only if the selected offset can restart MPEG.
// Some encoders point to a GOP without the necessary sequence header.
static bool indexed(FILE *f, DpgIndex *idx, uint32_t target, DpgPoint *out)
{
    unsigned lo = 0, hi = idx->entries;
    DpgPoint chosen = {0};
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        DpgPoint p;
        if (fseek(f, idx->table + mid * 8, SEEK_SET) || fread(&p, 8, 1, f) != 1 ||
            p.offset >= idx->size)
            return false;
        if (p.frame <= target) {
            chosen = p;
            lo = mid + 1;
        } else
            hi = mid;
    }
    unsigned char magic[4];
    if (!lo || idx->size - chosen.offset < 4 || fseek(f, idx->start + chosen.offset, SEEK_SET) ||
        fread(magic, 1, 4, f) != 4 || magic[0] || magic[1] || magic[2] != 1 || magic[3] != 0xb3)
        return false;
    *out = chosen;
    return true;
}

static void remember(DpgIndex *idx, DpgPoint point)
{
    if (idx->slot && idx->recent[(idx->slot - 1) % 64].offset == point.offset)
        return;
    idx->recent[idx->slot++ % 64] = point;
}

// Track sequence starts while video data is already resident. No extra reads
// and no on-card index. Preserve the rolling prefix across buffer boundaries.
void dpg_observe(DpgIndex *idx, const unsigned char *data, unsigned bytes, uint32_t offset,
                 uint32_t frame)
{
    if (idx->entries)
        return;
    if (!offset || idx->observed_offset != offset) {
        idx->observed_frame = frame;
        idx->rolling_code = ~0u;
    }
    unsigned code = idx->rolling_code;
    for (unsigned i = 0; i < bytes; i++) {
        code = (code << 8) | data[i];
        if (code == 0x1b3)
            remember(idx, (DpgPoint){idx->observed_frame, offset + i - 3});
        if (code == 0x100)
            idx->observed_frame++;
    }
    idx->rolling_code = code;
    idx->observed_offset = offset + bytes;
}

bool dpg_find(FILE *f, DpgIndex *idx, uint32_t target, DpgPoint *out)
{
    if (idx->entries) {
        if (indexed(f, idx, target, out))
            return true;
        if (ferror(f))
            return false;
        // A table pointing at an unusable start code would otherwise force
        // another SD search on every seek and suppress playback observations.
        idx->entries = 0;
        idx->rolling_code = ~0u;
    }
    DpgPoint best = {0};
    for (unsigned i = 0; i < 64; i++)
        if (idx->recent[i].frame > best.frame && idx->recent[i].frame <= target)
            best = idx->recent[i];
    if (fseek(f, idx->start + best.offset, SEEK_SET))
        return false;
    uint32_t pos = best.offset, frame = best.frame, code = ~0u;
    static unsigned char data[8192];
    while (pos < idx->size && frame <= target) {
        if (idx->poll && !idx->poll())
            return false;
        unsigned n = idx->size - pos;
        if (n > sizeof(data))
            n = sizeof(data);
        if (fread(data, 1, n, f) != n)
            return false;
        for (unsigned i = 0; i < n && frame <= target; i++) {
            code = (code << 8) | data[i];
            if (code == 0x1b3) {
                best = (DpgPoint){frame, pos + i - 3};
                remember(idx, best);
            }
            if (code == 0x100)
                frame++;
        }
        pos += n;
    }
    *out = best;
    return frame > target;
}
