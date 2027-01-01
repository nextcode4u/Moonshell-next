# Moonshell-next roadmap

## Working in local tests

- BlocksDS player, storage probe and voice recorder build separately.
- Tested browsing, playback, seeking and returning to the selected file in melonDS.
- Classic skins can supply backgrounds, list colors, two row sizes, scrollbars, the clock and music and movie controls.
- The reader supports several encodings, manual bookmarks and editing UTF-8 copies of Unicode and legacy text.
- AAC-LC playback, covers and seeking worked on the diagnostic M4A. MP4 playback is audio only.
- MOD, XM, S3M, IT, MIDI, NSF and SPC have passed silent tests. Audible playback still needs validation.

See the [player guide](PLAYER.md) and [test results](TESTING.md).

The 30-minute DPG clock and seek checks pass locally. Continuous playback on a console is still pending.

## 2.10 acceptance checklist

The target is full 2.10 behavior. All 42 original INI keys pass parser tests. Overall 2.10 parity remains unverified.
These groups have different scopes. Count individual reference comparisons
once the full behavior inventory is available. Keep hardware results separate.

| Area | Checked locally | Still open |
|---|---|---|
| Browser | Incremental music scanning, name search, folder and card playback, hold A or stylus for file options, idle row previews in both sizes, full-height scrolling list, START and SELECT menus, playback in the browser, optional startup history, filter recovery, upper-screen browsing, flick scrolling, natural ordering, screenshots, 1,000 files on fragmented images | Slow physical card latency and larger real libraries |
| Theme | Wallpaper progress during write and verification, indexed and direct wallpaper import, repeat and split snapshots with optional hinge spacing and pastel effects, file and standby clocks, long-press frames, pressed scrollbar, reader, bookmark previews, error dialogs, setup, accessory and media panels, checkboxes and launch confirmation, zlib and palette LZSS16 splash | Setup screens, real palette files, remaining dialogs and whole-screen reference comparison |
| Playback | WAV, FLAC, Opus and tagged MP3 joins, 2.10 PLS2 import, pause-on-resume, EQ, read-ahead, stereo displays, music list shoulder controls, timed UTF-8 LRC text, MP3 Info and Xing, M3U and M3U8 lists, common audio, TTA1 8/16/24-bit input, WMAv1/2 including variable packets, grouped and interleaved payloads, play order | More independent ASF encoders and physical listening tests |
| Movies | MP2, Vorbis and PCM/float WAV in DPG, DPG0–4 THM0 previews | Remaining encodings and real-time sync on hardware |
| Images | Touch canvas, upper overview, corner controls, start position, timed slides, EXIF, 50/100/200% zoom, session zoom memory, adjustable pan and drag, large BMP, baseline and progressive JPEG previews, separate DC scans, Adobe CMYK, IPK zoom, YUV411 decoding and damaged-page recovery | More independent IPK samples and exact decoder comparison |
| Reader | Read-only version 6 bookmarks, classic shortcuts and page progress, eight legacy tables, mixed-script editor copies, exact-width wrapping, 16,384-page limit, touch paging and four bookmark previews | More real documents, missing glyphs and editor coverage |
| Languages | 191 labels across all 15 choices and mirrored Arabic settings | Untranslated strings, Arabic layout and native review |
| Preferences | First-run setup, four classic settings categories, browser idle clock and shutdown, 12/24-hour time, clock backgrounds, key repeat, GME filtering and reverb, MIDI, simplified ChildrenMode, SetPassword and Next startup buttons and slow-card buffering | ROMEO2, ARM7 logs and real power transitions |
| Utilities | Memo editor and BMP copies, recorder preview, WAV alarm, counter reports and read-only file scan | Real mic and speaker checks, physical disk checks and original Image Viewer 1.2 startup |
| Launcher | Direct NDS, argv, EXT0, cooperative return, 3 MiB ARM9, 192 KiB ARM7 and 8 MiB NitroFS samples in melonDS | Physical cards, more memory layouts and nonstandard exits |
| Devices | DS and DSi emulation, optional Slot-2 RAM cache | Physical RAM packs, DLDI and DSi SD, lid, memory and sustained playback |

## Next checks

- [ ] Test physical DS flashcart and DSi SD playback, sleep and wake.
- [ ] Compare long-video audio sync, MIDI voices and game music against real hardware.
- [ ] Finish remaining skin controls, localization and companion tools.

## 1. Establish the baseline

- [x] Preserve [FishShell2 at 9173b12](https://github.com/ipwndev/fishshell2/tree/9173b12ff2b8295f2aaf1a1423418072f2f5e2a4) on main. Develop on next.
- [x] Inventory the 2.10 Stable package and boot a [BlocksDS diagnostic](TESTING.md) locally.
- [ ] Inventory the licenses and source availability for each decoder, fonts, sound banks, skins and companion apps before packaging. Separate inherited build products from required runtime data. Rebuild from source in a clean checkout.
- [x] Compare the same WAV and browser controls in FishShell2 and 2.10 Stable under melonDS. See [test results](TESTING.md).
- [ ] Repeat the comparison on hardware and with the remaining formats.

## 2. Port the player to BlocksDS

- [x] Build ARM7 and ARM9 with the pinned 2.1.0 test script. Save link maps and static memory totals.
- [x] Report sampled heap growth room, audio service timing and per-function stack sizes.
- [ ] Measure actual peak stack and VRAM use during heavy playback on hardware.
- [ ] Review [IPC6](source/ipc6.h), ARM7 timers, audio buffers, touch, lid and wake handling. Check for collisions with libnds services. Verify repeated start, stop and wake cycles without dropped input.
- [ ] Adapt [legacy FAT calls](source/arm9/source/gba_nds_fat) to mounted filesystems. Start read-only. Exercise DLDI and native DSi SD independently. Test long Unicode paths, fragmented files and missing assets before enabling writes.
- [x] Restore file browsing, bitmap fonts, classic row graphics, touch controls and isolated settings.
- [ ] Compare remaining skin coverage, including dialogs, pressed states and additional color keys.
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

- [x] Audit 15 Stable language files and two FishShell files for missing keys and glyphs.
- [ ] Review translations, companion startup errors, editor and diagnostic wording against all 15 Stable choices.
- [x] Test all 42 Stable INI keys, their sections and the original default values. See [differences](TESTING.md).
- [x] Verify PCM results with and without FLAC seek tables.
- [ ] Compare ChildrenMode behavior and ARM7 logging.
- [ ] Close remaining format gaps including remaining ASF and DPG variants.
- [x] Inventory the companion tools and file handlers in the reference package.
- [ ] Compare the new timer and file scan with the original companions on hardware. Verify legacy tools on hardware.
- [ ] Exercise existing [cover and filter settings](source/arm9/source/libs/procstate.h), [audio screen code](source/arm9/source/procbody/proc_AudioPlay) and [encoding UI](source/arm9/source/procbody/proc_FileList/proc_FileList_SelEnc_ui.h) before rewriting them.

## 4. Integration and release checks

- [x] Test standalone, Gloam shortcuts, explicit EXT0 records, Unicode paths, spaces and missing targets.
- [ ] Verify return to each launcher on hardware. Test legacy automatic EXT0 handoff if a compatible caller is available.
- [ ] Complete the [local and hardware matrix](TESTING.md). Log remaining differences, including optional accessories and desktop tools. Track each as verified, missing, deferred or untested.
- [x] Build a local kit with source, checksums, install and rollback instructions. Leave existing Gloam handlers alone.
- [ ] Complete the remaining resource review before public distribution.

## Remaining reference checks

Use these IDs in test reports. One successful sample does not establish complete coverage.

| ID | Evidence needed |
|---|---|
| 01 | Both browser row sizes compared in melonDS. Check other screens, pressed states and palette animations on hardware. |
| 02 | Compare independent variable ASF files, DPG encoders, MIDI banks and game music by ear. |
| 03 | YUV411 matched the 2.10 encoder preview on generated tiles. Compare more independently authored books on hardware. |
| 04 | Check long documents, mixed-script filenames and editor copies with native readers of all 15 languages. |
| 05 | SetPassword input tested in emulation. Compare ChildrenMode restrictions on hardware. |
| 06 | Compare original Image Viewer 1.2 startup on a flashcart and direct emulation with matching storage. |
| 07 | Measure storage stalls, channel balance, microphone, sleep and video drift on both consoles. |
| 08 | Validate removable Slot-2 hardware, ROMEO2 routing and launcher-specific exit behavior. |
| 09 | Review original assets, fonts and companion licenses before publishing. |

The inherited source implements the legacy VRAM write-cache entry points as no-ops in `source/arm9/source/vramcache.s`. Next leaves the SDK memory configuration intact. Its FLAC decoder already seeks by PCM frame. The original logging interface and ARM7 logs differ from the opt-in player reports.
