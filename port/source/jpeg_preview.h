// Included after the bundled stb_image implementation. Use its JPEG parser and
// block decoder without allocating full image planes. Keep this adapter local
// to the implementation translation unit and test it when updating stb.
#pragma once

static void preview_rgb(stbi__jpeg *j, const unsigned char *c, unsigned char *out)
{
    unsigned char rgba[4];
    if (j->s->img_n == 1) {
        memset(out, c[0], 3);
        return;
    }
    if (j->s->img_n == 4 && j->app14_color_transform == 0) {
        for (int i = 0; i < 3; i++)
            out[i] = stbi__blinn_8x8(c[i], c[3]);
    } else if (j->s->img_n == 3 && (j->rgb == 3 || (!j->app14_color_transform && !j->jfif))) {
        memcpy(out, c, 3);
    } else {
        stbi__YCbCr_to_RGB_row(rgba, c, c + 1, c + 2, 1, 4);
        if (j->s->img_n == 4 && j->app14_color_transform == 2)
            for (int i = 0; i < 3; i++)
                rgba[i] = stbi__blinn_8x8(255 - rgba[i], c[3]);
        memcpy(out, rgba, 3);
    }
}

static int preview_restart(stbi__jpeg *j, int *restart)
{
    if (!j->todo) {
        if (j->code_bits < 24)
            stbi__grow_buffer_unsafe(j);
        if (j->marker != 0xd0 + *restart)
            return 0;
        *restart = (*restart + 1) & 7;
        stbi__jpeg_reset(j);
    }
    j->todo--;
    return 1;
}

// A single-component scan has one block per MCU, even for subsampled
// components. Write each block directly into the reduced output channels.
static int preview_dc_scan(stbi__jpeg *j, unsigned char *dst, int w, int h, int scale, int mw,
                           int mh)
{
    int single = j->scan_n == 1, first = j->order[0], restart = 0;
    int cols = single ? j->img_comp[first].h : 1, rows = single ? j->img_comp[first].v : 1;
    int stride = j->s->img_n == 4 ? 4 : 3;
    stbi__jpeg_reset(j);
    for (int y = 0; y < (int)j->s->img_y * rows; y += mh)
        for (int x = 0; x < (int)j->s->img_x * cols; x += mw) {
            if (!preview_restart(j, &restart))
                return 0;
            for (int i = 0; i < j->scan_n; i++) {
                int k = j->order[i], hs = j->img_comp[k].h, vs = j->img_comp[k].v;
                int dx = scale * hs, dy = scale * vs;
                for (int by = 0; by < (single ? 1 : vs); by++)
                    for (int bx = 0; bx < (single ? 1 : hs); bx++) {
                        short data[64];
                        if (!stbi__jpeg_decode_block_prog_dc(j, data,
                                                             j->huff_dc + j->img_comp[k].hd, k))
                            return 0;
                        int dc = data[0] * (int)j->dequant[j->img_comp[k].tq][0];
                        if (dc < -32768 || dc > 32767)
                            return 0;
                        int sx = single ? x : x * hs + bx * mw, sy = single ? y : y * vs + by * mh;
                        for (int v = (sy + dy - 1) / dy; v < h && v * dy < sy + mh; v++)
                            for (int u = (sx + dx - 1) / dx; u < w && u * dx < sx + mw; u++)
                                dst[(v * w + u) * stride + k] = stbi__clamp(128 + ((dc + 4) >> 3));
                    }
            }
        }
    return 1;
}

static int preview_progressive(stbi__jpeg *j, unsigned char *dst, int w, int h, int scale, int mw,
                               int mh)
{
    unsigned dc = 0, ac = 0;
    int marker = stbi__get_marker(j);
    for (int scans = 0; !stbi__EOI(marker);) {
        if (marker == STBI__MARKER_none || stbi__at_eof(j->s))
            return 0;
        if (!stbi__SOS(marker)) {
            if (!stbi__process_marker(j, marker))
                return 0;
            marker = stbi__get_marker(j);
            continue;
        }
        if (++scans > 256 || !stbi__process_scan_header(j))
            return 0;
        unsigned channels = 0;
        for (int i = 0; i < j->scan_n; i++) {
            int k = j->order[i];
            if (channels & (1u << k))
                return 0;
            channels |= 1u << k;
            if (!j->spec_start && !j->succ_high &&
                (!j->huff_dc[j->img_comp[k].hd].size[0] || !j->dequant[j->img_comp[k].tq][0]))
                return 0;
        }
        if (!j->spec_start && j->spec_end)
            return 0;
        if (!j->spec_start && !j->succ_high) {
            if ((dc & channels) || !preview_dc_scan(j, dst, w, h, scale, mw, mh))
                return 0;
            dc |= channels;
            marker = j->marker;
            if (marker == STBI__MARKER_none)
                marker = stbi__skip_jpeg_junk_at_end(j);
            j->marker = STBI__MARKER_none;
        } else {
            // Skip refinement and AC payloads, retaining restart boundaries.
            if ((dc & channels) != channels || (j->spec_start && j->scan_n != 1))
                return 0;
            if (j->spec_start)
                ac |= channels;
            do {
                marker = stbi__skip_jpeg_junk_at_end(j);
            } while (STBI__RESTART(marker));
        }
    }
    if (dc != (1u << j->s->img_n) - 1 || !ac)
        return 0;
    int stride = j->s->img_n == 4 ? 4 : 3;
    for (int i = 0; i < w * h; i++) {
        unsigned char pixel[3];
        preview_rgb(j, dst + i * stride, pixel);
        memcpy(dst + 3 * i, pixel, 3);
    }
    return 1;
}

typedef struct {
    stbi__jpeg jpeg;
    unsigned char plane[4][32 * 32];
    short block[64];
} PreviewTile;

static int preview_tile(PreviewTile *tile, int scale)
{
    stbi__jpeg *j = &tile->jpeg;
    for (int i = 0; i < j->scan_n; i++) {
        int k = j->order[i], ac = j->img_comp[k].ha;
        for (int y = 0; y < j->img_comp[k].v; y++) {
            for (int x = 0; x < j->img_comp[k].h; x++) {
                if (!stbi__jpeg_decode_block(j, tile->block, j->huff_dc + j->img_comp[k].hd,
                                             j->huff_ac + ac, j->fast_ac[ac], k,
                                             j->dequant[j->img_comp[k].tq]))
                    return 0;
                unsigned char *out = tile->plane[k] + y * 256 + x * 8;
                // If a whole block contributes at most one sample, its DC
                // coefficient gives the block mean without an inverse transform.
                if (scale >= 8)
                    *out = stbi__clamp(128 + ((tile->block[0] + 4) >> 3));
                else
                    stbi__idct_block(out, 32, tile->block);
            }
        }
    }
    return 1;
}

static unsigned char *jpeg_reduced(FILE *file, const unsigned char *src, int size,
                                   int *width, int *height)
{
    if (file && fseek(file, 0, SEEK_SET))
        return NULL;
    stbi__context stream;
    if (file)
        stbi__start_file(&stream, file);
    else if (src && size > 0)
        stbi__start_mem(&stream, src, size);
    else
        return NULL;
    PreviewTile *tile = calloc(1, sizeof *tile);
    if (!tile)
        return NULL;
    stbi__jpeg *j = &tile->jpeg;
    j->s = &stream;
    unsigned char *rgb = NULL;
    if (!stbi__decode_jpeg_header(j, STBI__SCAN_header) || stream.img_x > 8192 ||
        stream.img_y > 8192 || stream.img_x * stream.img_y > 24u * 1024 * 1024)
        goto fail;
    int w = stream.img_x, h = stream.img_y, scale = j->progressive ? 8 : 1;
    // Album art is displayed at 72 px. Decode into a small RGB buffer
    // instead of allocating full-sized JPEG planes on the console.
    int limit = file ? 512 : 144;
    if (!file && (w > 1536 || h > 1536))
        goto fail;
    while (w > limit * scale || h > limit * scale)
        scale *= 2;
    int out_w = (w + scale - 1) / scale, out_h = (h + scale - 1) / scale;
    int mw = 8, mh = 8;
    for (int k = 0; k < stream.img_n; k++) {
        if (mw < 8 * j->img_comp[k].h)
            mw = 8 * j->img_comp[k].h;
        if (mh < 8 * j->img_comp[k].v)
            mh = 8 * j->img_comp[k].v;
    }
    rgb = malloc(out_w * out_h * (stream.img_n == 4 && j->progressive ? 4 : 3));
    if (!rgb)
        goto fail;
    if (j->progressive) {
        if (!preview_progressive(j, rgb, out_w, out_h, scale, mw, mh) || (file && ferror(file)))
            goto fail;
        goto ready;
    }
    for (int marker = stbi__get_marker(j); !stbi__SOS(marker); marker = stbi__get_marker(j))
        if (stbi__EOI(marker) || !stbi__process_marker(j, marker) || stbi__at_eof(j->s))
            goto fail;
    if (!stbi__process_scan_header(j) || j->scan_n != stream.img_n)
        goto fail;
    unsigned seen = 0;
    for (int i = 0; i < j->scan_n; i++) {
        int k = j->order[i];
        if ((seen & (1u << k)) || !j->dequant[j->img_comp[k].tq][0] ||
            !j->huff_dc[j->img_comp[k].hd].size[0] || !j->huff_ac[j->img_comp[k].ha].size[0])
            goto fail;
        seen |= 1u << k;
    }
    if (j->scan_n == 1) {
        mw = mh = 8;
        j->img_comp[0].h = j->img_comp[0].v = 1;
    }
    stbi__jpeg_reset(j);
    int restart = 0;
    for (int top = 0; top < h; top += mh) {
        for (int left = 0; left < w; left += mw) {
            if (!preview_restart(j, &restart) || !preview_tile(tile, scale))
                goto fail;
            for (int y = (top + scale - 1) / scale; y < out_h && y * scale < top + mh; y++) {
                for (int x = (left + scale - 1) / scale; x < out_w && x * scale < left + mw; x++) {
                    unsigned char sample[4], *dst = rgb + (y * out_w + x) * 3;
                    for (int k = 0; k < j->scan_n; k++) {
                        int u = (x * scale - left) * (8 * j->img_comp[k].h) / mw;
                        int v = (y * scale - top) * (8 * j->img_comp[k].v) / mh;
                        if (scale >= 8) {
                            u &= ~7;
                            v &= ~7;
                        }
                        sample[k] = tile->plane[k][32 * v + u];
                    }
                    preview_rgb(j, sample, dst);
                }
            }
        }
    }
    if (j->marker == STBI__MARKER_none)
        j->marker = stbi__skip_jpeg_junk_at_end(j);
    if (!stbi__EOI(j->marker) || (file && ferror(file)))
        goto fail;
ready:
    *width = out_w;
    *height = out_h;
    free(tile);
    return rgb;
fail:
    free(tile);
    free(rgb);
    return NULL;
}

static unsigned char *jpeg_preview(FILE *file, int *width, int *height)
{
    return jpeg_reduced(file, NULL, 0, width, height);
}
