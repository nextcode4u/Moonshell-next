// Included after the bundled stb_image implementation. Use its JPEG parser and
// block decoder without allocating full image planes. Keep this adapter local
// to the implementation translation unit and test it when updating stb.
#pragma once

static int preview_scan(stbi__jpeg *j)
{
    if (!stbi__decode_jpeg_header(j, STBI__SCAN_header) || (j->s->img_n != 1 && j->s->img_n != 3))
        return 0;
    for (int m = stbi__get_marker(j); !stbi__SOS(m); m = stbi__get_marker(j)) {
        if (stbi__EOI(m) || !stbi__process_marker(j, m) || stbi__at_eof(j->s))
            return 0;
    }
    if (!stbi__process_scan_header(j) || j->scan_n != j->s->img_n)
        return 0;
    // Progressive previews need a complete first DC scan. AC scans can
    // refine the image without ever being materialized on a memory-limited DS.
    if (j->progressive && (j->spec_start || j->spec_end || j->succ_high))
        return 0;
    unsigned seen = 0;
    for (int i = 0; i < j->scan_n; i++) {
        int k = j->order[i];
        if ((seen & (1u << k)) || j->img_comp[k].h > 2 || j->img_comp[k].v > 2 ||
            !j->dequant[j->img_comp[k].tq][0] || !j->huff_dc[j->img_comp[k].hd].size[0] ||
            (!j->progressive && !j->huff_ac[j->img_comp[k].ha].size[0]))
            return 0;
        seen |= 1u << k;
    }
    if (j->scan_n == 1)
        j->img_comp[0].h = j->img_comp[0].v = 1;
    stbi__jpeg_reset(j);
    return 1;
}

typedef struct {
    stbi__jpeg jpeg;
    unsigned char plane[3][16 * 16];
    short block[64];
} PreviewTile;

static int preview_tile(PreviewTile *tile, int scale)
{
    stbi__jpeg *j = &tile->jpeg;
    for (int i = 0; i < j->scan_n; i++) {
        int k = j->order[i], ac = j->img_comp[k].ha;
        for (int y = 0; y < j->img_comp[k].v; y++) {
            for (int x = 0; x < j->img_comp[k].h; x++) {
                if (j->progressive) {
                    if (!stbi__jpeg_decode_block_prog_dc(j, tile->block,
                                                         j->huff_dc + j->img_comp[k].hd, k))
                        return 0;
                    int dc = tile->block[0] * (int)j->dequant[j->img_comp[k].tq][0];
                    if (dc < -32768 || dc > 32767)
                        return 0;
                    tile->block[0] = dc;
                } else if (!stbi__jpeg_decode_block(j, tile->block, j->huff_dc + j->img_comp[k].hd,
                                                    j->huff_ac + ac, j->fast_ac[ac], k,
                                                    j->dequant[j->img_comp[k].tq]))
                    return 0;
                unsigned char *out = tile->plane[k] + y * 128 + x * 8;
                // If a whole block contributes at most one sample, its DC
                // coefficient gives the block mean without an inverse transform.
                if (scale >= 8)
                    *out = stbi__clamp(128 + ((tile->block[0] + 4) >> 3));
                else
                    stbi__idct_block(out, 16, tile->block);
            }
        }
    }
    return 1;
}

static unsigned char *jpeg_preview(FILE *file, int *width, int *height)
{
    if (fseek(file, 0, SEEK_SET))
        return NULL;
    stbi__context stream;
    stbi__start_file(&stream, file);
    PreviewTile *tile = calloc(1, sizeof *tile);
    if (!tile)
        return NULL;
    stbi__jpeg *j = &tile->jpeg;
    j->s = &stream;
    unsigned char *rgb = NULL;
    if (!preview_scan(j) || stream.img_x > 8192 || stream.img_y > 8192 ||
        stream.img_x * stream.img_y > 24u * 1024 * 1024)
        goto fail;
    int w = stream.img_x, h = stream.img_y, scale = j->progressive ? 8 : 1;
    while (w > 512 * scale || h > 512 * scale)
        scale *= 2;
    int out_w = (w + scale - 1) / scale, out_h = (h + scale - 1) / scale;
    int mw = 8, mh = 8;
    for (int k = 0; k < j->scan_n; k++) {
        if (mw < 8 * j->img_comp[k].h)
            mw = 8 * j->img_comp[k].h;
        if (mh < 8 * j->img_comp[k].v)
            mh = 8 * j->img_comp[k].v;
    }
    int direct = j->rgb == 3 || (j->app14_color_transform == 0 && !j->jfif);
    rgb = malloc(out_w * out_h * 3);
    if (!rgb)
        goto fail;
    int restart = 0;
    for (int top = 0; top < h; top += mh) {
        for (int left = 0; left < w; left += mw) {
            if (!j->todo) {
                if (j->code_bits < 24)
                    stbi__grow_buffer_unsafe(j);
                if (j->marker != 0xd0 + restart)
                    goto fail;
                restart = (restart + 1) & 7;
                stbi__jpeg_reset(j);
            }
            if (!preview_tile(tile, scale))
                goto fail;
            j->todo--;
            for (int y = (top + scale - 1) / scale; y < out_h && y * scale < top + mh; y++) {
                for (int x = (left + scale - 1) / scale; x < out_w && x * scale < left + mw; x++) {
                    unsigned char sample[3], *dst = rgb + (y * out_w + x) * 3;
                    for (int k = 0; k < j->scan_n; k++) {
                        int u = (x * scale - left) * (8 * j->img_comp[k].h) / mw;
                        int v = (y * scale - top) * (8 * j->img_comp[k].v) / mh;
                        if (scale >= 8) {
                            u &= ~7;
                            v &= ~7;
                        }
                        sample[k] = tile->plane[k][16 * v + u];
                    }
                    if (j->scan_n == 1)
                        memset(dst, sample[0], 3);
                    else if (direct)
                        memcpy(dst, sample, 3);
                    else {
                        unsigned char pixel[4];
                        stbi__YCbCr_to_RGB_row(pixel, sample, sample + 1, sample + 2, 1, 4);
                        memcpy(dst, pixel, 3);
                    }
                }
            }
        }
    }
    if (j->marker == STBI__MARKER_none)
        j->marker = stbi__skip_jpeg_junk_at_end(j);
    if (j->progressive) {
        // Validate the remaining scan structure without allocating full-size
        // coefficient planes. Require a real AC scan and the end marker.
        unsigned scans = 0;
        int marker = stbi__get_marker(j);
        while (!stbi__EOI(marker)) {
            if (marker == STBI__MARKER_none || stbi__at_eof(j->s))
                goto fail;
            if (stbi__SOS(marker)) {
                if (!stbi__process_scan_header(j))
                    goto fail;
                if (j->spec_start)
                    scans++;
                do {
                    marker = stbi__skip_jpeg_junk_at_end(j);
                } while (STBI__RESTART(marker));
            } else {
                if (!stbi__process_marker(j, marker))
                    goto fail;
                marker = stbi__get_marker(j);
            }
        }
        if (!scans)
            goto fail;
        j->marker = marker;
    }
    if (!stbi__EOI(j->marker) || ferror(file))
        goto fail;
    *width = out_w;
    *height = out_h;
    free(tile);
    return rgb;
fail:
    free(tile);
    free(rgb);
    return NULL;
}
