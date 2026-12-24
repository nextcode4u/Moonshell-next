# Local testing

## Local player tests, December 24, 2026

Use the BlocksDS 2.1.0 shell. The player and the earlier diagnostic are separate targets.

```sh
make -C port -j4
make -C port PROBE=1
sh port/tests/run.sh
```

The host tests require Linux, Python 3 and a C compiler with AddressSanitizer and UndefinedBehaviorSanitizer. They create synthetic type 4 and 5 skin samples and use a temporary settings directory. An optional absolute path to a second skin can be passed to the script.

| Area | Local evidence | Remaining checks |
|---|---|---|
| Build | Built the player twice with matching SHA-256, including once from a clean source-only export. Built the diagnostic separately. | Compare link maps after each new decoder. Legacy decoder warnings remain. |
| PCM | Host checks covered odd chunk padding, truncated headers and data, mono 8-bit and stereo 16-bit conversion. In melonDS DS mode, played a 32 kHz WAV, paused, sought forward five seconds and resumed. | Real-time output, clicks, long-term clock drift and 20 reopen cycles on hardware. |
| Compressed audio | Captured distinct left and right test tones from MP3, Vorbis and FLAC in DS mode. Verified MP3 artwork and folder selection after closing playback. | VBR seeking accuracy, malformed codec streams, memory and slow-card behavior. |
| Video | A generated DPG0 with 256×192 MPEG-1 at 10 fps and MP2 sound advanced in DS and DSi emulation. Reopened in DS mode. | Long sync, seeking, GOP indexes, DPG1–4, subtitles, alternate audio and physical playback. |
| Images and text | Opened a 320×240 PNG and switched text pages. | Remaining image formats, large pictures and multilingual text. |
| Skins and settings | Applied FishShell type 4 and MoonShell type 5 default backgrounds, checked a settings write on a disposable FAT card and fallback loading on host. | Full skin controls, colors, languages, damaged-card behavior. |
| DSi | A disposable 4 GiB FAT32 image with 32 KiB clusters booted the player and opened WAV, MP3, Vorbis, FLAC and DPG through the internal slot in melonDS. | Hardware, launcher arguments, lid and wake, actual SD throughput. |

### Pause and seek regression

An earlier DSi run stalled after a paused WAV seek and continued repeating a short audio buffer. The revised build keeps the stream open across seeks and moves the PCM scratch array off the stack. The two changes were tested together, so the exact cause remains unconfirmed.

1. Open a 25-second, 32 kHz stereo PCM WAV on the DSi SD image.
2. Pause with A, press Right once, resume with A and stop with B.
3. Check the selected item and repeat 20 times. Then open an MP3.

All 20 returns matched the same browser screenshot. The first and last cycles also showed playback advancing beyond the new seek position. The MP3 advanced afterward. A separate pass returned a four-byte WAV to the browser with an error. Recheck on hardware.

Test build SHA-256 is `9057129de6dc9fb0c42720892cb3a3abceaf07518e529a480f034a6ad5db21b5`.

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
