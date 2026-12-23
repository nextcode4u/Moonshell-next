# Local testing

## Build the diagnostic

Use [BlocksDS](https://blocksds.skylyrac.net/docs/) 2.1.0. From the repository root, run the following in a configured SDK shell. Set BLOCKSDS to the SDK core directory if it differs from /opt/blocksds/core.

```sh
make -C port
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

These runs validate SDK startup and enumeration only. The original ARM7, player UI, media decoding, EXT0 handoff and physical hardware remain untested.

## Compare package contents

Download [MoonShell 2.10 Stable](https://sanrax.github.io/flashcart-guides/extras/moonshell/) separately. Run the check from the checkout without extracting the archive.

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
