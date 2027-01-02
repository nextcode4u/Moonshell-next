Fixed-point decoder subset from [libopus 1.6.1](https://downloads.xiph.org/releases/opus/opus-1.6.1.tar.gz).
Archive SHA-256 `6ffcb593207be92584df15b32466ed64bbec99109f007c82205f0194572411a1`.
The archive contains the decoder files selected by linking opus_decoder_create,
opus_decode and opus_decoder_destroy without the float API. ARM9 also uses the upstream ARMv4 and ARMv5E inline arithmetic headers.
See COPYING for the upstream terms. Build flags are in ../Makefile.inc.

MoonShell places the FFT, inverse MDCT, comb filter, synthesis and deemphasis
loops in ARM9 ITCM. The arithmetic and host build are unchanged.
