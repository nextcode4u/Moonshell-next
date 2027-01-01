# Player build inputs

The Makefile uses the BlocksDS 2.1.0 ARM9 rules and rebuilds the [stock Maxmod ARM7](https://github.com/blocksds/sdk/tree/v2.1.0/sys/arm7/main_core) from its original source and generic makefile. See [the ARM7 license](arm7/COPYING). Keep certificates, NAND, BIOS, game data, legacy executables, commercial skins, music and generated media outside distributable builds. This target uses no original runtime asset bundle.

| Component | Source | Terms and changes |
|---|---|---|
| Project | [FishShell2 snapshot](https://github.com/ipwndev/fishshell2/tree/9173b12ff2b8295f2aaf1a1423418072f2f5e2a4) | See [project license](../source/license.txt). Retain the inherited project license with this target. |
| Opus | [libopus 1.6.1](codecs/opus/UPSTREAM.md) | [BSD-style terms](codecs/opus/COPYING). Fixed-point decoder subset with a local Ogg reader. |
| AAC-LC | [FAAD2 2.11.4](https://github.com/knik0/faad2/tree/2.11.4) | GPL-2.0-or-later. Fixed-point LC-only build with an explicit section bound and a single-instance scratch area. Code from FAAD2 is copyright (c) Nero AG, www.nero.com |
| MP4 reader | [minimp4 06f20cb](https://github.com/lieff/minimp4/tree/06f20cb7a5bb6efd3899eb7e1ff920782cb98392) | CC0. Reduced allocation ceiling, disabled timestamp tables and added bounded cover offsets. |
| MPEG audio | [libmad](../source/arm9/source/plugin/Sound/libmp3) | GPL-2.0-or-later. Corrected the declared output span of fastsdct. |
| Vorbis | [Tremor](../source/arm9/source/plugin/Sound/libogg/COPYING) | Xiph BSD-style license. Excluded legacy plugin includes and initialized the raw-seek end-of-stream flag. |
| Tracker modules | [libxmp-lite 4.7.4](https://github.com/libxmp/libxmp/releases/tag/libxmp-4.7.4) | MIT. Original source and notices retained. Archive SHA-256 `d4b6108b6e8c7ecc106403bc4bab28fb46686867a7b5247567371ad557634c12`. |
| Game music | [Game_Music_Emu 0.5.2](../source/arm9/source/plugin/Sound/libgme/documents/license.txt) | Inherited LGPL-2.1-or-later library. Include source for relinking. |
| FVDS | [Gericom encoder format](https://github.com/Gericom/FastVideoDSEncoder/tree/1a25c4fcd7f4975beaf8312c0d8cc87496992ed6/Gericom.FastVideoDS) and [FastVideoDSPlayer-2 v2.5.1](https://github.com/nextcode4u/FastVideoDSPlayer-2/tree/v2.5.1) | Local C implementation of the record layout, bitstream, RGB555 prediction and stereo ADPCM. The compact symbol list in `source/fv_codes.inc` represents the format's 102 variable-length codes derived from VlcTables. No player executable, assembly decoder, GUI or external runtime is included. Review provenance of the numeric table before distribution. |
| MPEG video | [libmpeg2](../source/arm9/source/plugin/Video/libmpeg2) | GPL-2.0-or-later per source headers. Legacy console and allocator includes are conditional. |
| Images and zlib | [stb_image 2.34](https://github.com/nothings/stb/blob/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h) | Unmodified, dual MIT/public domain. See [notice](stb/LICENSE). |
| Homebrew launch | [nds-bootloader](third_party/nds-bootloader/UPSTREAM.md) with [Gloam](https://github.com/nextcode4u/gloam-shell-ndx) handoff adaptations | GPL-3.0, component notices preserved |
| Interface tiles | [Fusion Pixel and DejaVu Sans](languages/README.md) | See [notices](languages/licenses) |
| Windows Media Audio | [Rockbox fixed-point WMA](codecs/wma/UPSTREAM.md) and local ASF reader | LGPL and BSD-style source notices retained. |
| True Audio | [TTA1](source/tta.c), adapted from FFmpeg n7.1 [tta.c](https://github.com/FFmpeg/FFmpeg/blob/n7.1/libavcodec/tta.c) and [ttadsp.c](https://github.com/FFmpeg/FFmpeg/blob/n7.1/libavcodec/ttadsp.c) | LGPL-2.1-or-later. See [license](tta-LICENSE.txt). |
| FLAC | [dr_flac 0.13.4](https://github.com/mackron/dr_libs/blob/806ee9ada8ca9827b22f76827f739c290f37ba48/dr_flac.h) | Unmodified, MIT-0 or public domain as documented in the header. |
| MIDI | [TinySoundFont and TinyMidiLoader](https://github.com/schellingb/TinySoundFont/tree/a3621a19c6504885cd9583e6e26c35bc954fc8ec) | MIT and zlib respectively. Original notices are in the headers. No SoundFont bundled. |

This inventory covers the active player target. The original desktop utilities, companion apps, fonts, skins and unused plugins still require individual review before distribution.

### Directory metadata

The BlocksDS 2.1.0 build reads attributes in the directory pass using the SDK's FatFs library. The matching headers come from [wf-fatfs](https://github.com/blocksds/wf-fatfs/blob/2b5c26e2a1eb4cdbbcb57070d49a6ebf7b60c7f9/source/ff.h) and [libnds](https://github.com/blocksds/libnds/blob/0a32e336bf76f08b1e8dfd55d7fda7365d031dff/source/arm9/libc/fatfs/ffconf.h). Other SDK versions use the portable directory API. Recheck the ABI before enabling direct enumeration for another SDK.

WavPack decoding uses the [BSD-licensed upstream sources](https://github.com/dbry/WavPack/tree/5de856633c87c2c89fd8e3a3002329efdfee548d) in `codecs/wavpack`. The build includes the current lossless decoder and seek path, without encoding, legacy, DSD or worker modules.

The bounded 16-bit ALAC reader in `source/alac.c` uses the [Apple codec](https://github.com/macosforge/alac/tree/c38887c5c5e64a4b31108733bd79ca9b2496d987/codec) as a format reference. The local minimp4 change reads a 24-byte ALAC configuration inside version-zero sound entries.

H.264 Baseline uses [h264bsd](https://github.com/oneam/h264bsd/tree/42bcb5d753ad86d84903354bf3c68423c28adb7b/src) under Apache-2.0 and MIT notices. The vendored SPS parser restricts dimensions, profile and reference count before picture allocation. Trailing whitespace has been normalized.

VP8 uses the generic C decoder subset of [libvpx](https://github.com/webmproject/libvpx/tree/c178e2fa2dce5e72d48414952b0b7595f6f4492e). The configuration disables VP9, encoding, runtime CPU detection, threads, examples, tools, docs, unit tests, WebM I/O and libyuv. See the BSD license and patent grant in `codecs/vpx`.

The Xvid decoder subset comes from [Tuna-viDS](https://github.com/chishm/tuna-vids/tree/d4e6bffb179478c2a5f31eb7fbf7578d9ad41735/arm9/source/xvid). See the GPL and LGPL headers, including FFmpeg IDCT and Robin Watts' color conversion. Local changes normalize whitespace and assembly filenames, correct vector initialization and release fixed-size allocations on setup failure, move C routines out of ITCM, set the display opacity bit and remove encoder-only tables. MoonShell supplies its own container, timing, audio and controls.
