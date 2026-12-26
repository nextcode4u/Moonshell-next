# Classic WMA decoder

[Rockbox 176f2d2](https://github.com/Rockbox/rockbox/tree/176f2d273a42e256c294b2927f7c2fcef2082c6f/lib/rbcodec/codecs) supplies the fixed-point decoder in libwma, the FFmpeg bitstream and FFT helpers, MDCT, lookup tables and codeclib_misc.h from lib. The decoder is derived from FFmpeg. See the source headers, the LGPL in port/tta-LICENSE.txt and the Tremor license in source/arm9/source/plugin/Sound/libogg/COPYING.

The port uses C math and omits architecture-specific includes. The scratch buffer uses signed samples. Local compatibility headers supply fixed-width types, no-op section attributes and ASF format fields. stream.c and stream.h implement the file reader, playback and approximate seeking for a single WMAv1 or WMAv2 stream in fixed-size ASF packets. Protected and multi-stream files, compressed payload grouping, WMA Pro, Voice and Lossless are unsupported. Only the caller owns the file. No decoder binaries or recordings are included.
