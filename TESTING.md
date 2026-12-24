# Local testing

## Build and check

In a BlocksDS 2.1.0 shell, run the following from the repository root.

```sh
make -C port -j4
make -C port RECORDER=1
make -C port PROBE=1
sh port/tests/run.sh
```

The host tests need Linux, Python 3 and C/C++ compilers with AddressSanitizer and UndefinedBehaviorSanitizer. Pass an absolute path to a skin as an optional argument. The tests create temporary files.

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
