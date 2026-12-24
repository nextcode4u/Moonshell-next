# Moonshell-next roadmap

The first playable milestone is opening a folder, playing a WAV, pausing, seeking, and returning to the same file without losing the selection. Keep the DS memory budget viable before adding DSi enhancements.

## Current milestone

- [x] Build the player and probe independently using BlocksDS 2.1.0. Keep the historical player outside the active build.
- [x] Browse folders, stream WAV, pause, seek, resume and keep the selected file in melonDS.
- [x] Exercise MP3, Vorbis, FLAC, MP2-backed DPG0, text paging, PNG and two generations of skin backgrounds. See [tests and limits](TESTING.md).
- [x] Add host regression tests for WAV, artwork, background loading and saved preferences.
- [ ] Confirm this build on a physical DSi SD card and DS flashcart. Compare against the reference player on the same media.

The current interface uses the BlocksDS console over bitmap backgrounds. Full theme rendering, companion apps, languages, format coverage and hardware validation are still open.

## 1. Establish the baseline

- [x] Preserve [FishShell2 at 9173b12](https://github.com/ipwndev/fishshell2/tree/9173b12ff2b8295f2aaf1a1423418072f2f5e2a4) on main. Develop on next.
- [x] Inventory the 2.10 Stable package and boot a [BlocksDS diagnostic](TESTING.md) locally.
- [ ] Inventory the licenses and source availability for each decoder, fonts, sound banks, skins and companion apps before packaging. Separate inherited build products from required runtime data. Rebuild from source in a clean checkout.
- [ ] Record screenshots, controls and playback results with the same sample files on the legacy player and 2.10 Stable. Record the exact version and hardware for each observation.

## 2. Port the player to BlocksDS

- [ ] Pin a reproducible BlocksDS 2.1.0 build. Replace the old devkitARM rules in a separate target. Build both CPUs from source, save link maps and check static RAM, stack, heap and VRAM usage.
- [ ] Review [IPC6](source/ipc6.h), ARM7 timers, audio buffers, touch, lid and wake handling. Check for collisions with libnds services. Verify repeated start, stop and wake cycles without dropped input.
- [ ] Adapt [legacy FAT calls](source/arm9/source/gba_nds_fat) to mounted filesystems. Start read-only. Exercise DLDI and native DSi SD independently. Test long Unicode paths, fragmented files and missing assets before enabling writes.
- [ ] Restore the file list, fonts, skins, touch controls and settings in an isolated data directory. Avoid overwriting an existing MoonShell installation.
- [ ] Finish remaining music coverage including MIDI and game music. Measure buffering and underruns while browsing. Restore DPG audio/video sync, text and images before tackling feature gaps.

## 3. Match MoonShell 2.10 Stable

The [upstream README](https://github.com/ipwndev/fishshell2/blob/9173b12ff2b8295f2aaf1a1423418072f2f5e2a4/README.md) identifies Beta 5 ancestry. FishShell added its own changes. The [historical changelog](https://gbatemp.net/threads/moonshell-2-changelog.200282/) is incomplete, especially for the final betas. These are test targets by release, not a claim that every item is missing. Compare against the [Stable package](https://sanrax.github.io/flashcart-guides/extras/moonshell/) separately from ChildZwai.

| Release | Behavior to verify or restore | Acceptance test |
|---|---|---|
| Beta 5 to 2.00 final | Establish the missing baseline from reference builds | Record controls, browser, supported formats and default skin side by side |
| 2.01–2.03 | Localization, JPEG EXIF previews, single-row thumbnails, screensaver tags, custom splash and background packs | Switch language, load a tagged photo and song, restart with a custom skin |
| 2.04–2.05 | M4A audio, embedded JPG/PNG covers in MP3 and M4A, encoding choice, accented text wrapping | Compare tagged and untagged audio, open UTF-8 and Japanese text and check line endings |
| 2.06 | Flick scrolling in lists, text and images, editor handoff, VRAM cache switch | Test dragging versus tapping, edit a small copy, reject oversized edits safely, compare cache modes |
| 2.07 | Independent movie and music volumes, optional recent history, cover and screensaver controls, large homebrew handoff, DPG sound fixes | Switch media twice, disable history and reboot, run a sample homebrew, check sync after seeking |
| 2.08 | Dedicated audio screen, file attribute filters, playlist overrides, startup password, expansion memory and WMA fixes | Hold A and use SELECT, toggle hidden files, check next track, test 32 kbps / 22 kHz audio |
| 2.09 | Storage latency and IRQ fixes, off timer, empty and extensionless file filtering, TTA and ROMEO2 channel fixes | Stress a slow card, confirm shutdown timer, check left/right output and one-line text |
| 2.10 betas and final | Backlight timeout, alternate boot option, encoding menu, recorder companion, reported DSi capture | Verify each on Stable first. Test recording, playback and capture on actual hardware |

### Confirmed package differences

Run the [inventory comparison](TESTING.md) after changes. Settings and filenames establish packaging differences only.

- [ ] Compare 15 numbered language message files in Stable with two in FishShell. Check glyph coverage, missing keys and fallback before shipping translations.
- [ ] Test the 11 reference-only INI keys for M4A, FLAC, SPC and MikMod. Check decoder availability independently. Preserve the fork’s children mode and ARM7 log options where supported.
- [ ] Compare five launch tools and five external handlers against one of each. Track the editor, viewer, language picker, morning timer, recorder, large homebrew loaders and NES handler separately. Document compatible alternatives for unavailable tools.
- [ ] Exercise existing [cover and filter settings](source/arm9/source/libs/procstate.h), [audio screen code](source/arm9/source/procbody/proc_AudioPlay) and [encoding UI](source/arm9/source/procbody/proc_FileList/proc_FileList_SelEnc_ui.h) before rewriting them.

## 4. Integration and release checks

- [ ] Support standalone launch and direct file arguments from Gloam. Preserve EXT0 interoperability. Verify spaces, Unicode, bad paths and return to the launcher.
- [ ] Complete the [local and hardware matrix](TESTING.md). Log remaining differences, including optional accessories and desktop tools. Track each as verified, missing, deferred or untested.
- [ ] Package only rebuilt software and reviewed resources. Include installation, upgrade and rollback instructions, source and checksums. Keep existing Gloam handlers available while testing.
