# Local testing

## Build and check

In a BlocksDS 2.1.0 shell, run the following from the repository root.

```sh
make -C port -j4
make -C port RECORDER=1
make -C port PROBE=1
make -C port ALARM=1
sh port/tests/run.sh
```

The host tests need Linux, FFmpeg, Python 3 and C/C++ compilers with AddressSanitizer and UndefinedBehaviorSanitizer. Pass an absolute path to a skin as an optional argument. The tests create temporary files.

## Development branch audio and migration

- Original 2.10 Stable saves were compared after changing file display, filters, clock, volume and play order. The DS reader previewed and reopened line 11 from an original 112-byte version 6 bookmark. The host checks cover all four slots, precedence and preserving the sidecar.
- An emulated DSi resumed a WAV paused at six seconds across two launches. Playback advanced during a simulated lid closure. Both stereo displays, the music settings and typed search were inspected in melonDS.
- WAV tests cover eleven callback sizes. A local libmad host comparison used two generated 44.1 kHz tracks with encoder padding. Joined PCM matched the separately trimmed output with and without the read-ahead buffer across 926,100 stereo frames. The emulated player moved from the three-second MP3 to the eighteen-second MP3. These are digital checks before the console output stage.
- Fixed-point Opus tests cover mono, stereo, length, seeking and truncation. The DSi emulator played a stereo test at 24 kHz output. Real hardware throughput, latency, battery consumption and audible transitions remain unverified.
- Run the host suite with Bash, FFmpeg with libopus and the normal build prerequisites. The optional features and the test files are described in [hardware checks](HARDWARE.md).

### Queue import, continuous playback and Opus reads

- The stock player generated three PLS2 fixtures with synthetic files. Next restored the selected track in a nested WAV queue and in an MP3 queue in melonDS. File checks compared all 179 files under each original MoonShell folder. The host suite tests duplicates, truncated records and invalid paths.
- FLAC and Opus mono-to-stereo boundaries were compared with independently decoded tails and heads in host tests. In DSi emulation the list advanced to the next track in both formats. After a seek on the first FLAC, the next file's timed text restarted at its own first marker.
- On one 180-second synthetic Opus stream with a 512 KiB comment, 60 nonsequential seeks and 2,000 stereo frames per seek requested 33,207,559 bytes before and 1,217,872 after indexing. The 480,000 output bytes matched. This host measurement counts bytes returned by the file API and does not measure SD speed.

## Upgrade and storage checks

- Two disposable images used state files saved by 2.10 Stable. Next restored MonoBlack and the selected skin file on DSi SD, and the single-row list on DS flashcart. A separate French Next configuration won over the stock settings. Hashes of all 179 files under `moonshl2` stayed unchanged through browsing and test playback in these runs.
- In DSi emulation SELECT opened the storage picker. Choosing an unavailable flashcart displayed an error and A returned to native SD. Simultaneous physical access to both cards still needs a compatible flashcart.
- At nine seek positions on each of 183 local MP3s the decoder received the same input bytes with 13,234,188 fewer bytes requested through the file API. This measures redundant reads, not elapsed time or physical SD traffic. A 24-second synthetic VBRI test showed the expected duration and sought forward and backward in DSi emulation.
- The test build exports the player as `moonshl2.nds` beside the ZIP, checks both DS and DSi CPU sections and compares the standalone copy to the packaged binary.

## 2.10 reference checks

- **Images.** The [ImageViewer source archive](https://github.com/marcosptf/nintendo-ds-moonshell/tree/8e83862f654b47581720b1f646d63f594f9dba0b/moonshell210stable/misctools/ImageViewer) supplied the reference encoder and preview. The local harness used Free Pascal with a scanline adapter and the bundled C transform with 32-bit integers. Five synthetic patterns at 20 quality settings matched all 409,600 RGB555 pixels. The host suite retains a color ramp check, signed DC tests and damaged input cases. DS and DSi emulation opened a two-page book generated from reference tiles.
- **Startup.** The [SetPassword sources](https://github.com/marcosptf/nintendo-ds-moonshell/tree/8e83862f654b47581720b1f646d63f594f9dba0b/moonshell210stable/misctools/SetPassword) define the button order and decimal INI format. Stable and Next accepted the same four-button test followed by A in DS mode. Next also accepted a signed eight-button test in DSi mode. The Windows GUI itself was not run.
- **Skins.** The comparison set includes six bundled browser skins and two extras, MonoBlack and Nekoskin. The two row sizes use a folder-only view. The separate layer suite checks 38 skin files including community examples. Compare the same folder, selection and row size in both players at native resolution. The optional Pillow script checks all 49,152 RGB pixels with no tolerance. For larger captures pass `--origin X Y` for the same screen in both. Live clocks, different help text and the version label will produce real differences.

```sh
python3 scripts/compare_screens.py original.png next.png
```

## Classic music and reading

- DS and DSi emulation both played a temporary card list containing nested WAV files, skipped a hidden folder and returned to the list. The DSi rerun restored the original selection after both shoulders were held. The DS folder test advanced from a short file to a second track.
- Both modes displayed timed text and a 100 ms adjustment. The DS run also covered shoulder gestures, seeking while paused and switching to a track without captions. The backlight check only confirms what the emulator drew.
- In DS emulation, A advanced the reader, X saved a bookmark, Y restored it and the touch menu opened the copy editor. Host tests check progress on 256 pages with three line endings.
- The 36-skin comparison now includes five wallpaper progress positions per skin. Physical sound, battery use and SD timing remain open.

## Classic browser and pictures

- In melonDS, both DS and DSi modes displayed row previews. DS mode also showed the zoom chooser on holding A, opened a picture with a short press and returned to the list with B.
- The DS run covered shoulder-assisted dragging, switching pictures, opening options from the corner, canceling, setting a wallpaper and a 10-second slideshow that stopped on the last image. The French DSi run saved hidden controls and file information settings.
- The skin comparison includes the keyed image overlay across 36 local skins. These checks cover individual layers. Full screens and touch calibration still need console comparisons.

## Local test kit

Run `bash scripts/build_test.sh` in a complete Git checkout with BlocksDS 2.1.0, GCC, Python 3, zip and unzip. The script exports HEAD, runs the host suite, rebuilds all four targets and compares the compiled ARM7 with the SDK core. It keeps link maps and the diagnostic outside the installable ZIP. Uncommitted changes are excluded.

## Image, skin and companion checks

- The [IMGView 0.6 sample](https://www.gamebrew.org/wiki/IMGView) contained four 720 × 480 CustomJPEG pages. The host test visited every tile on each page. DS emulation covered fit, native zoom, pan and page changes. These are compatibility checks, not an exact comparison against the original decoder. Raw BGR555, indexed tiles, compact edges, missing previews and invalid palette indices have synthetic coverage only.
- A 3072 × 1536 progressive JPEG without a thumbnail displayed the expected two colors and zoomed in DS emulation. The split-scan version with reversed component order, chroma subsampling and row restarts also displayed correctly. FFmpeg and the host tests decoded both split and Adobe CMYK fixtures. The preview decodes initial DC scans. Subsequent scan structure is checked through the end marker, without decoding fine coefficients.
- In melonDS the probe reported an 8192 KiB expansion and displayed used and free space on a FAT16 image. The player used Slot-2 on both IPK pages, including a test with a legacy handler present and the internal viewer selected. Host tests exercise the cache with and without a borrowed pool and reject unknown buses, Slot-2 storage and DSi mode.
- The classic settings screen showed the skin checkboxes. Touch Cancel returned to the file list. Touch Launch started the 3 MiB probe. An independent Python reader matched folder row pixels for both sizes and selection states across 29 community packs, six Stable packs and the FishShell default. This also compares music and video controls at both playback states, the endpoints of the seek and volume bars, bookmark slots and app rows. It compares composited layers before console text against a second implementation. Full-screen reference matching is separate. Run `CHECK_ROW_PIXELS=1 sh port/tests/run.sh /absolute/path/to/complete.skn` with complete packs.
- On a disposable DS image the five original accessories reached their own startup code. Language selection and the recorder showed their controls. The morning timer started with a WAV present. On the disposable FAT16 image the original disk checker completed its basic test after L + R + A + B at the language warning. Use a spare image for this write test. Image Viewer 1.2 stopped at “Initialize random seed” during direct boot and through Next, even with a valid book. The last log line alone does not identify the cause. Pressing X at the external launch prompt opened the same book internally, zoomed and returned to the file list. The native probe and internal viewer remain available. The old tools were not modified or included.

## Media and launcher checks

- A 3072 × 1536 baseline JPEG without an embedded thumbnail opened in both DS and DSi mode in melonDS. The DS run also covered zoom and returning to the file. Host tests cover 4:2:0, 4:2:2 and 4:4:4 color, odd dimensions, short input and the progressive fallback.
- Two interleaved WMA streams and video with WMA audio passed host frequency and seek tests. The two-track file played in DS emulation. Video in ASF files is skipped.
- The skin tests include six more color keys for the reader, bookmarks and launcher. The original zlib startup file still loads. The palette LZSS16 tests use generated frames, overlapping copies, cancellation and malformed lengths.
- The DS recorder displayed recording, preview, stop and save for a three-second clip. The alarm recognized a PCM file, started and stopped preview, armed and cancelled. Listening and real microphone capture remain hardware checks.
- The optional [large ARM9 probe](port/tests/large_arm9) checks a 3 MiB array inside the executable. Build it with `make -C port/tests/large_arm9`, then launch `large-arm9.nds` from the player. Both storage paths in melonDS reported a complete read. This complements the 8 MiB NitroFS test below. Large ARM7 sections and nonstandard returns remain untested.

## Storage and compatibility pass

In melonDS, the DS image had a FAT16 volume and a WAV spread over 47 extents. The DSi image had FAT32 with 32 KiB clusters and a WAV in 94 extents. Each also contained 999 text files. Both listed 1,000 items and returned to the selected file after playback. The DSi test used silent PCM. The DS test used the stereo channel fixture.

| Playback checks | DS | DSi |
|---|---:|---:|
| Folder scan | 213 ms | 210 ms |
| Longest audio service gap | 33 ms | 16 ms |
| Late updates | 0 of 333 | 0 of 507 |

These are emulator measurements with different media and skins. The 256 KiB VRAM figure is the A+C bank reservation. Data from stack checkpoints and sampled heap room can miss transient peaks. A separate 32 kHz slow-buffer run showed a 255 ms buffer and zero late updates in 679 checks.

Run `python3 scripts/storage_fixture.py /tmp/test.img` with dosfstools and mtools. Add `--dsi` for a sparse 4 GiB image. This creates a new file and rejects an existing destination. It verifies the extent count and reads the WAV back. The generator deliberately maximizes fragmentation, so the new FAT16 layout differs from the initial test.

The host list test sorts 32,768 UTF-8 names. Parser tests cover 4,000 malformed tag and RIFF inputs, truncated IPK previews, indexed and direct color, BMP downsampling, THM0 bounds, grouped WMA streams and extensible PCM. The MIDI state tests cover key release and pedal behavior. They cannot assess tone or envelope accuracy.

In DS emulation, a 3072 by 1536 BMP opened as a reduced preview. A synthetic two-page IPK opened and changed pages. DPG4 played and sought with a WAV segment and a thumbnail. A UTF-8 copy retained its byte-order mark and normalized CRLF to LF. A long SELECT press produced a 256 by 384 BMP. A homebrew probe read the final byte of its 8 MiB NitroFS payload on both storage paths. Its executable sections were small.

Tested 29 skin files from 28 entries in the [Kernel Themes collection](https://themes.flashcarts.net/moonshell2/) against the [catalog revision](https://github.com/flashcarts/kernel-themes/tree/1901b581381bda28fb3f588b1a2ca47e065ae00f/_moonshell2). Okami and TWEWY Alternate had compressed clock panels over 48 KiB. After deferred panel loading, all 29 supplied both row styles, music and movie controls and three clock panels in the host renderer. No community files are bundled. Visual matching across every screen remains open.

## External launch, skins and codecs

- An authored NDS probe launched from both a DLDI image and DSi SD in melonDS. A separate TXT handler received two arguments, read the file with a space in its name and found the short alias in the generated EXT0 record. A second player launched by full path opened the storage probe and returned to the player on START in both modes.
- Tested accessory paging with six entries, including touch selection. The Japanese menu launched the alarm in Japanese. The reader saved page five in the second slot, moved away and restored it. The host skin tests include the original FishShell default, six Stable skins and synthetic partial packs. The original zlib startup file decoded in the host suite.
- The host label checks cover 191 entries in 15 profiles. The controls use eight-pixel tiles. Screenshot checks included both Chinese variants, Japanese, Korean, Russian and Arabic. These checks do not establish native translation quality.
- Four WMAv1/2 fixtures cover mono at 22,050 Hz and 32 kbps and stereo at 44,100 Hz and 128 kbps. Tests check output length, channel duplication, tone frequency, seeking and truncated input. DS emulation ran mono WMAv1 and stereo WMAv2 without late service intervals in the short samples. These tests do not verify audible quality.
- TTA tests now cover 24 combinations of bit depth, sample rate and channel count. They compare the 16-bit output with FFmpeg including ten seeks per input.

## Earlier compatibility checks

- The host suite compares 16-bit True Audio against FFmpeg PCM at 8, 32, 44.1 and 48 kHz, mono and stereo. It checks ten seek positions per file and rejects a corrupt seek table. In DSi emulation the 32 kHz stereo channel sample played and sought with zero late updates and a 50 ms peak service gap against a 127 ms buffer.
- In DS emulation a synthetic DPG with embedded Vorbis played, sought forward and backward, and returned to the browser. The longest service interval was 100 ms. Check other encoders separately.
- DS emulation showed a rotated EXIF thumbnail and an explicit preview label for a 1600 by 1200 JPEG. The reader opened CP932 Japanese text using original local tables and restored a bookmark on page two. The built-in fonts and tables are not distributed in the kit.
- The calendar crossed December into January and returned to today in all three clock panels. Recent history could be enabled, reopened and cleared. ChildrenMode blocked the options, history and editor controls. The storage probe reported 33 files in two folders on the test image. The alarm could be armed and cancelled. Ringing, sleep and real cards remain unverified.
- The host suite checks every month of a Gregorian 400-year cycle, eight orientation mappings, all 72 core labels in eight languages, history recovery, playback order and scan cancellation. Image and audio fixtures use generated patterns and signals.

## Classic controls and long DPG checks

The host suite loaded the FishShell default and six Stable type 5 packs from `moonshl2/internal`. It also tested incomplete synthetic packs. In melonDS, the Stable default showed both row sizes, the clock, queue marker, scrollbar, setup background and media controls. Full visual parity still needs review.

The 30-minute fixture contains 18,000 video frames and 57,600,000 stereo sample frames. A separate FFmpeg decode confirmed matching sides at the midpoint of each second. Host tests exercised 12 rate combinations over 30 simulated minutes, including buffer drain and MP2 seek calculations.

| melonDS path | Longest audio gap | Late updates | Skipped draws |
|---|---:|---:|---:|
| DS flashcart, Stable default | 100 ms | 0 | 0 |
| DSi SD, FishShell default | 66 ms | 0 | 0 |

These were short seek runs on the long file. Each jumped near the middle, back toward the start and then near the end before returning to the browser. The audio buffer was 127 ms. Seek decoding is excluded from draw counts. Continuous listening, real SD latency and lid behavior remain unverified. See [hardware checks](HARDWARE.md).

## Audio and hardware test pass

Run `HARDWARE_SAMPLES=1 bash scripts/build_test.sh` in the full checkout to include generated diagnostic files and a Gloam shortcut. The [hardware guide](HARDWARE.md) explains the checks. No physical results have been recorded.

The following melonDS 1.1 results cover development builds during this pass. The counters compare the interval between audio updates with one buffer duration. They do not measure audible dropouts or device battery life.

| Sample | DS longest gap | DSi longest gap | Buffer |
|---|---:|---:|---:|
| Stereo AAC-LC | 33 ms | 16 ms | 127 ms |
| DPG channel test | 117 ms | 66 ms | 127 ms |

All four runs had zero late updates. The DPG result on DS leaves little margin. Retest with longer media, sleep and a slower card. An earlier AAC run had 14 late updates out of 14. Moving decoder workspaces out of the stack reduced average time per 1,024-sample stereo block from 30.6 ms to 10.9 ms at 32 kHz in a separate 64-block test. The player runs one AAC decoder at a time.

- **Tracker and game audio**. Silent MOD, XM, IT and S3M test files opened in both modes. Host tests cover end of loop, restart and seeking. A silent SPC ran at 32 kHz with a 30-second duration override.
- **Backlight**. The five-second timeout blanked the lower display in DS emulation. Touch woke the controls without stopping audio. Physical backlight operation remains unchecked.
- **Settings**. The player reads the two M4A extension switches, artwork background color, module voice limit, interpolation, surround, high-quality mixing, channel count, frequency and SPC duration. Host tests cover parsing and bounds. In DSi emulation the reference INI enabled MP4, hid 3GP and selected 32,768 Hz for modules. The DS mixer caps voices at 16. High-quality mixing uses spline interpolation. The newer FLAC accuracy option bypasses embedded seek tables.
- **Reference companions**. Stable includes the disk checker, image viewer, language selector, morning alarm and recorder. Its handlers include the editor, IPK, NES and two large-file loaders. Next handles pictures, language selection and editing inside the player, and recording in a separate app. That earlier build only listed files. Current builds include a read-only check, an alarm and external homebrew handlers. The current player also includes native IPK viewing. The probe does not repair disks.

## December 25, 2026

The checks below span several commits on next. All console checks used melonDS 1.1. Physical testing remains open.

- **Build**. The source-built ARM7 matched the packaged Maxmod core byte for byte. The clean player build matched the development binary. The host suite has 12 test groups.
- **Launch**. Gloam 1.7.0-rc.1 opened `sd:/Music/星 Test File.wav` from a quoted shortcut and from an explicit EXT0 record. A missing target displayed an error. The first short lid sequence stalled. Two slower runs resumed and accepted input, including pause and seek.
- **Browser**. Compared the original FishShell2 executable from 9173b12 and MoonShell 2.10 Stable with the same 32 kHz stereo WAV on disposable DLDI images. Both showed playback in their browser. Next uses a separate track list. Tested 10 single and five double rows, including tapping the lowest double row.
- **Settings**. Recovered a temporary file after an interrupted save, switched row sizes across three boots and toggled the empty-file filter without losing selection. Checked all seven languages in Options and Spanish playback. Run `python3 scripts/check_languages.py /path/to/Moonshell210Stable.zip` to audit the reference messages and font pairs. A mapped glyph does not guarantee correct shaping.
- **Media**. Verified that fit, zoom and fit again restored the same pixels. MP3 title, artist and cover appeared together. Holding Right for 0.9 seconds during paused DPG playback advanced the counter by five seconds. Holding Left reversed it.
- **Sync**. Compared video flashes against the nearest matching tone transitions in 48 kHz stereo SDL captures of a generated 90-second DPG0. Both runs matched 46 transitions. Sound ranged from 66 ms early to 51 ms late in one run and 74 ms early to 45 ms late in the other. Both captures had brief gaps. Host scheduling, emulator buffering and screen sampling affect these figures. The separate 30-minute run used dummy audio and only checked continuity and exit.

## Local results, December 24, 2026

These checks cover several development builds. No physical console results are implied.

| Check | What passed |
|---|---|
| Browser | On a DS DLDI image, the first capture after opening showed 1,000 entries. Enabling hidden files revealed entry 1,001. The earlier build still showed the parent folder at the last capture after 21 seconds. These snapshots are not a hardware benchmark. |
| Audio | WAV pause, seek and return, MP3 artwork, stereo tone captures for WAV, MP3, Vorbis and FLAC. |
| Video | Forward and backward seeking on DPG0. A 30-minute DPG4 test with repeated 256×192 video and MP2 audio returned to the browser. The dummy audio device did not verify audible sync. |
| MIDI and game music | A silent MIDI fixture with a blank test SoundFont advanced and sought. A silent two-track NSF switched tracks. The Game Boy register test checks all 16 packed wave bytes after reset. |
| Skins | Type 4 and 5 backgrounds. Type 5 file icons, row highlights, tap to change row size, drag to scroll and touch playback controls. |
| Reader | Japanese and accented text with a matching font pair. A bookmark restored page two. Keyboard input saved a numbered ASCII copy, preserved the original and refreshed the browser. |
| Recorder | On a disposable image, two recordings used distinct names. The first remained byte-identical. FFprobe identified 16 kHz mono PCM. A real microphone is still needed to check sound quality. |
| DSi SD | A 4 GiB FAT32 image with 32 KiB clusters opened WAV, MP3 and DPG with the single-pass directory reader and returned to the browser on a damaged WAV. |

### Pause and seek regression

An earlier DSi run stalled after a paused WAV seek and continued repeating a short audio buffer. The revised build keeps the stream open across seeks and moves the PCM scratch array off the stack. The two changes were tested together, so the exact cause remains unconfirmed.

1. Open a 25-second, 32 kHz stereo PCM WAV on the DSi SD image.
2. Pause with A, press Right once, resume with A and stop with B.
3. Check the selected item and repeat 20 times. Then open an MP3.

All 20 returns matched the same browser screenshot. The first and last cycles also showed playback advancing beyond the new seek position. The MP3 advanced afterward. A separate pass returned a four-byte WAV to the browser with an error. Recheck on hardware.

The earlier pause regression build SHA-256 was `9057129de6dc9fb0c42720892cb3a3abceaf07518e529a480f034a6ad5db21b5`.

These tests used generated media. They do not establish playback quality or complete player compatibility. The current player uses Maxmod on the standard SDK ARM7. The legacy ARM7 and desktop tools are excluded.

## Build the diagnostic

Use [BlocksDS](https://blocksds.skylyrac.net/docs/) 2.1.0. From the repository root, run the following in a configured SDK shell. Set BLOCKSDS to the SDK core directory if it differs from /opt/blocksds/core.

```sh
make -C port PROBE=1
```

Open `port/moonshell-probe.nds` in melonDS. This builds a new ARM9 diagnostic with the SDK’s standard ARM7 and the inherited EXT0 header. It checks the structure layout at compile time and displays up to ten entries from the working directory. Press A to scan again. The probe makes no explicit writes. Use disposable images because the emulator can copy the executable onto the card.

## Results on 2026-12-23

| Test | Configuration | Observed |
|---|---|---|
| Layout | BlocksDS 2.1.0 | EXT0 size 4624 bytes, first Unicode field at byte 1552 |
| Missing storage | DS mode, DLDI disabled | Reported no FAT volume |
| Flashcart | DS mode, DLDI enabled, 128 MiB FAT image | Listed MUSIC, VIDEOS and the executable |
| Internal slot | DSi mode, DLDI disabled, 4 GiB FAT32 image, 32 KiB clusters | Listed MUSIC, VIDEOS and DSITEST |

For the DSi test, use your own BIOS, firmware and disposable NAND copy. Enable direct boot and the DSi SD image. Disable folder sync. Keep private dumps and card images outside the repository.

These diagnostic runs validate SDK startup and enumeration only. The player results are recorded separately above.

## Compare package contents

Use the complete Git checkout for this inventory. The smaller player source archive excludes the legacy runtime package. Download [MoonShell 2.10 Stable](https://sanrax.github.io/flashcart-guides/extras/moonshell/) separately. Run the check from the checkout without extracting the archive.

```sh
python3 scripts/compare_reference.py /path/to/Moonshell210Stable.zip
```

Reference ZIP SHA-256 is `0357f94ed83764b5305b75fbbf49f199bf0e1c904efe0ee5f127d0f04fa6bd9e`. Compare the output with the [roadmap](ROADMAP.md). The script checks active settings, numbered language files and companion executables. It does not check decoder behavior.

## Playback matrix for future builds

Run each test on melonDS in both modes, then on a DS flashcart and a DSi SD card. Record the commit, SDK, device, card geometry, sample details, expected behavior, actual result and any regressions against 2.10 Stable.

- Start with an empty folder, then 1,000 entries, long names, non-Latin names and a missing data folder. Check scroll latency and selection after reopening.
- Play a generated stereo WAV with separate left and right tones. Pause, seek, close the lid, resume and repeat the open/close cycle 20 times. Check memory usage and listen for underruns.
- Repeat with owned tagged audio, malformed covers and truncated files. Verify a bad file leaves the browser usable. Compare independent volume levels after restarting.
- Play DPG samples for 30 minutes. Check synchronization at the start, after seeking and at the end. Test EOF, playlist advance, sleep and return.
- Exercise skins, language switching, image zoom, text encodings, bookmarks and editor limits using expendable copies. Check originals remain intact on write failure.

### DPG end-of-file regression

With the long diagnostic kit, start a file from the beginning and let it finish
without seeking. Open **SELECT → START** after returning to the browser.
Expect 240 pictures for file 04 and 18,000 for file 07. Record skipped draws
separately. The generated raw MPEG-1 stream ends in a slice. The first long
DS emulation run counted 17,998 pictures because the decoder needed a sequence
end marker. The player now supplies that marker once when the stream runs out.
The 24-second retest counted all 240 pictures.

Retest with player build `7f7e279` in melonDS DS mode using a disposable
DLDI image and the Stable default skin completed all 18,000 pictures.
The 30-minute file played without seeking at accelerated emulator speed.
Playback checks showed zero skipped draws, zero late updates and a longest
service gap of 117 ms against a 127 ms buffer. The browser returned to the
same file. This measures emulator behavior only. Audible sync and physical
card timing still need verification.

## Additional software checks

- In DS and DSi emulation, a 192 KiB ARM7 section reached its entry point and the program verified all 65,536 bytes of the tail. To reproduce, build in `port/tests/large_arm7`, run `python3 extend.py` and open `arm7-tail.nds` from the player. This exercises shared main RAM.
- Host checks cover alternating 16/32-bit ASF packet lengths, seeking both ways, malformed lengths, float WAV clipping and invalid samples, thumbnail offsets for DPG0 through DPG4 and 24 clock and buffer combinations. DS emulation displayed playback progress for the variable ASF and a 250 × 138 DPG with float WAV audio.
- DS emulation displayed the classic encoding picker, Arabic options and the exported storage report. The host checks cover UTF-16 conversion, invalid surrogate pairs, the last bookmark slot at the new page limit, font offsets and layout hashes.
- Direct boot of unmodified Image Viewer 1.2 still stopped at the same log line using the local melonDS build based on a94381e4. The built-in IPK viewer remains available.

## Music library checks

- FFmpeg decoded all 183 local MP3s to a null output. The host MP3 index reader validated frame counts and monotonic seek offsets in all 183. The cover reader decoded all 183 embedded JPEGs. No personal files are bundled.
- The earlier player listed all 183 under default settings. Disabling **Show archive** reproduced the empty listing. A DSi emulation run on a FAT32 copy showed the filter reason, revealed 183 entries and played the first two tracks. This reproduction does not establish the settings on another card.
- DS emulation covered a 640 × 640 MP3 cover, playback, seeking, skipping, ordered playlist duplicates and returning to the original file. Audio output levels were measured on selected tracks. This was not a listening test of the whole library.
- Upper-screen browsing, the first touch, D-pad navigation and normal bottom-screen settings were checked in melonDS. Idle expiration, range checks and both GME filter strengths have host coverage. Actual power-off and listening checks remain for hardware.
- A temporary DSi instrumentation build scanned the entire FAT32 music folder, opened each track with the player's audio code, checked for its seek table, decoded more frames, sought to the midpoint and decoded again. Two of 183 tracks failed at the seek. After verifying three consecutive matching Layer III headers before restarting the decoder, all 183 passed. A separate host check found matching frame boundaries at 1,830 sampled positions. These checks do not assess hardware sound quality or playback through every track to its end.


## Stable configuration and controls

Run the full host checks with the original Stable INI and complete skin packs by setting `STABLE_INI` to the INI path and `CHECK_ROW_PIXELS=1` before `sh port/tests/run.sh /absolute/path/to/skin.skn`. Without an original configuration the test still varies every key independently and rejects the same key under an unrelated section.

- All 42 original keys have independent parsing checks. The original unedited INI also produced the expected values. The player deliberately limits side effects from inherited settings. See the [player guide](PLAYER.md).
- The DS emulator showed the MIDI voice and event panel with a silent event fixture. The mixer tests exercise tone and drum sends, feedback, clipping and reset. Listening quality remains unverified.
- Both FLAC seek strategies produced the same samples as sequential decoding at six positions. Slow-disk MP3 playback kept the artwork and time displays and saved an exit report.
- In DS emulation the storage probe accepted both alignments of the generated 512-byte pattern and rejected a damaged copy. Alignment tests stop on baseline failure. SDK buffering and physical drivers may differ.
- The original hide list hid SYSTEM. Toggling hidden entries restored it. Selecting a picture book replaced the file clock with the preview and moving away restored the clock. Holding an item opened the text, picture and movie choices. Paused video showed its first frame.
- Using a generated stereo diagnostic signal, emulator output contained only the selected channel after each change and both channels after returning to stereo. Closing and reopening the emulated lid paused and resumed output. Physical power loss, backlights and the ten-minute cutoff remain unverified.

## Reading and bookmark previews

The reader tests cover 256 pages of exact-width UTF-8 lines per newline
style, an unbroken final character, legacy conversion and failed previews.
The original Stable and FishShell CP950 tables tested here duplicate CP936.
The kit builds separate tables from Python codecs and checks a Big5 sample
through the editor. The 933 entry follows Stable’s second Japanese table.

In DS emulation with the Stable default skin, loading the bookmark menu from
page three showed the saved second page. Cancelling returned to page three.
Confirming restored page two. A separate test opened a mixed Latin, Japanese,
Traditional Chinese, Simplified Chinese and Korean file, displayed those scripts
in the editor and saved a copy. Native language review remains open.

For the optional fallback font, set `READER_FONT` to the Fusion Pixel 8px
monospaced BDF ZIP identified in [the interface font notes](port/languages/README.md)
before running `scripts/build_test.sh`. The converter checks the archive digest.
The kit includes the font notices. Without the archive the build skips this
asset. The fallback uses 292,792 bytes of heap for 28,407 glyphs.


In DS emulation the second Options page switched with R. Turning off extensions
and NDS files hid the probe and shortened `Article.v2.txt` to `Article.v2` in
the list. The upper screen kept the full name. Reopening Options showed both
choices. The host checks cover persistence for all five switches.

## Classic controls and damaged books

The independent pixel comparison covered 36 packs including the six Stable
skins. It checks error panels after clock removal and both pressed states of
the launch dialog as well as the normal state. In DS emulation, a malformed
JPEG showed the classic error panel. Moving away restored the clock. The
startup history opened a saved document with A. Empty histories, direct
launches and ChildrenMode skip automatic history.

A 301 by 221 synthetic IPK checks all 49,152 screen pixels in each of 54
frames at 50%, 100% and 200%, including odd pan offsets and letterboxing.
In melonDS, touching inside the overview frame left the picture unchanged.
Dragging moved the frame and tapping outside it jumped to the selected area.

A nine-page synthetic IPK in melonDS opened at page two after an unreadable
first page. R advanced to four and L returned to two. Both used embedded
previews. The host test also checks a broken later header and stops after
four failed candidates. The separate YUV411 tests cover native tile decoding.

## Standby and music controls

The skin comparison now checks 43 rendered regions or states per pack.
It compares the browser clock at midnight and noon, all three clock styles,
the wallpaper backing behind the digits, three song order icons and the
restored area when leaving shuffle. It uses an independent Python decoder,
not screenshots of the original executable.

In DS emulation a five-second idle clock consumed the first A press. A second
press opened the selected document. A ten-second clock woke by touch on the
lower wallpaper. The manual calendar crossed from December to January. A
24-second diagnostic WAV continued playing past the idle deadline as touch
and X cycled through all five play modes. Host tests check the shutdown
deadline independently. Physical sleep, power-off and audio still need testing.

## Classic file list and system menu

Compared captures of 2.10 Stable and Next in melonDS with the Stable default
skin and English font. The browser uses the skin’s full brightness, file
icons, 18- and 34-pixel rows and 14-pixel scrollbar. The START menu uses the
original 160 by 24 selection bar and five hit regions. Tests exercise partial
rows, 32,768 entries, every menu coordinate, all language profiles and a
built-in fallback. Pixel checks cover the two clipped list layouts, menu
background with selection bar and clock with seconds.

DS emulation covered music in the browser, switching to controls, scrolling,
long filenames and compact mode. DSi emulation covered Arabic labels,
touch selection, switching row sizes and opening Options. Native language
review remains pending. The reference screenshots use local assets that are not in the
test kit. The built-in alphabet uses DejaVu Sans. Rebuild it with
`python3 port/tools/browser_font.py /path/to/DejaVuSans.ttf` and Pillow.

Memo opens the drawing surface. L + SELECT opens Recent. Clock occupies the restore
row until a custom wallpaper is active. Exit follows the current launcher. Next retains its own setup and playback controls. These checks do not establish pixel parity
across entire screens or physical console performance.


Wallpaper tests cover indexed and 15-bit input, separate upper and lower
images, truncated data, fallback after an interrupted save and protection
of unrelated files. The host tests check both tint formulas across all 32,768 colors,
rotation and the 72-line hinge skip. In melonDS, a gradient spanned the screens
with both pastel effects enabled and Restore wallpaper returned to the skin.
Memo checks include stroke overlap, edge clipping, erasing and a melonDS
draw, undo, redo, save and reopen cycle.

The classic SELECT panel keeps the original four-row geometry. Options
occupies the last row instead of the original power-off timer. In melonDS,
Audio player opened a WAV from the folder and a second SELECT opened
Options. The host test checks every touch coordinate of both menus.

## Memo and settings

The Stable build tested in melonDS opened a blank drawing surface from
the first START menu item. Next uses the same four pen colors, X/Y width
controls, L/R eraser, SELECT undo and A/B save. A DS-mode test saved and
reopened a drawing and wrote a second edited BMP. Host checks cover stroke
interpolation, clipping, row padding, collision handling and truncated input.
Editing always saves a copy. The original destructive delete action is absent.

The classic screen groups Next’s 31 preferences into four categories. A
host test checks that each setting appears exactly once in each layout and
that reverse input restores its previous value. DSi emulation checked touch
selection, applying the file extension filter and cancelling a later change
in Arabic. The skin suite compares classic options and memo art including
the memo information strip. Text, pen smoothing and
the complete set of original settings still differ from Stable.

## Initial setup

A clean DS-mode installation in melonDS started with setup. Enabling storage
checks and clicks, choosing Single and saving persisted all three values.
Restarting the same virtual card went to the single-row browser and played
the test WAV. Host checks cover direct launch and ChildrenMode bypass, plus
repeat setup. The optional check uses the existing alignment test. Physical
click playback and storage behavior still need console testing.
