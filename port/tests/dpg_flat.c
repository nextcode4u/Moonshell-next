#include "config.h"
#undef CODE_IN_ITCM_DPG
#define CODE_IN_ITCM_DPG
#include "slice.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  static mpeg2_decoder_t dec;
  dec.coding_type = I_TYPE;
  for (int dc = -32768; dc <= 32767; dc++) {
    _Alignas(8) int16_t ref[64] = {dc};
    uint8_t a[128] = {0}, b[128] = {0};
    dec.DCTblock[0] = dc;
    dec.bitstream_buf = 0x8a5a5a5a;
    dec.bitstream_bits = -16;
    copy_intra(&dec, a, 16);
    mpeg2_idct_copy(ref, b, 16);
    assert(!memcmp(a, b, 128) && !memcmp(ref, dec.DCTblock, sizeof ref));
    assert(dec.bitstream_bits == -14 &&
           dec.bitstream_buf == (0x8a5a5a5au << 2));
  }
  // A nonzero AC coefficient must still take the full transform path.
  uint8_t scan[64] = {0, 1};
  uint16_t quant[64] = {0, 2048};
  dec.scan = scan;
  dec.quantizer_matrix[0] = quant;
  for (int negative = 0; negative < 2; negative++) {
    _Alignas(8) int16_t ref[64] = {16384, negative ? -2032 : 2032};
    uint8_t a[128] = {0}, b[128] = {0};
    dec.DCTblock[0] = ref[0];
    // B-14 run one, level one, sign, then end of block.
    dec.bitstream_buf = negative ? 0xf0000000u : 0xd0000000u;
    dec.bitstream_bits = -16;
    copy_intra(&dec, a, 16);
    mpeg2_idct_copy(ref, b, 16);
    assert(!memcmp(a, b, sizeof a) && !memcmp(ref, dec.DCTblock, sizeof ref));
    assert(dec.bitstream_bits == -11 && !dec.bitstream_buf);
  }
  puts("PASS 65536 flat MPEG blocks, signed AC fallback, cleared blocks and bit positions");
}
