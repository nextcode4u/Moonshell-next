# Player guide

## Install or update

Copy `apps/Moonshell-next` from the test kit to the same place on your SD card. Launch `moonshell-next.nds`. For text support, merge the kit’s `moonshell-next` folder into the SD root. Back up any existing tables or fonts first. Keep your settings and bookmarks. Basic playback only needs the app.

To update, back up the app files you use and replace them. To roll back, restore those copies. Keep `/moonshell-next/` for your preferences and bookmarks. The player does not replace your launcher or an existing MoonShell installation.

## Upgrading from MoonShell 2.10

1. Back up the original `moonshl2.nds` and `moonshl2` folder on your computer.
2. Keep the original folder on the card. To try Next side by side, copy `moonshell-next.nds` anywhere your launcher can open it. To keep an existing shortcut, replace only the main `moonshl2.nds` with the stock-named build. Both builds contain the same player. Leave alternate loaders and your console’s boot file alone.
3. Launch it and check the skin, row size, language, selected folder and music playback. To roll back, restore your original executable.

Without a Next configuration the player reads the known 2.10 Stable layout in `/moonshl2/internal/moonshl2.dat` and the three-digit language in `/moonshl2/language.set`. It can restore the skin, language, row size, last folder and selection. It also reads the original file filters, folder lock, file sizes, cover and thumbnail choices, clock preferences, menu clicks, boot check, music order and volume settings. Original volume boost is capped at normal full scale. Start with the console volume low. A launch with an explicit media file opens that file. Missing folders fall back to the root and a missing skin uses the usual fallback chain. An unrecognized state file leaves first-run setup available.

Existing Next settings take priority. Saving settings writes to `/moonshell-next/`. The importer does not rewrite the old configuration or resume playback. The reader can open matching 2.10 bookmarks. Use the manual music queue import below for 2.10 playback state. Other original resume files and individual plug-in binaries are outside this import. External apps can still use the shared `extlink.dat` handoff described below.

## Choosing storage

Launch the same NDS file in **DSi mode** to use the console’s own SD slot (`sd:/`). A DS-mode flashcart uses `fat:/`. A DS-mode launcher cannot enable DSi hardware just by passing an SD path.

Normally the player follows the launch device chosen by BlocksDS. In DSi mode hold **SELECT** while starting without a file to choose storage before the skin and settings load. Press **A** for DSi SD, **B** for the flashcart or **START** for the launch default. If the chosen device is unavailable, pick another one. A flashcart needs a working DLDI driver and must be accessible from the launch environment.

An argv-capable launcher can pass `--sd` or `--flashcart` followed by an optional file. An explicit `sd:/` or `fat:/` media path also selects its own card. A conflicting drive and path are rejected. Cross-card returns depend on the launching software.

## First launch

On a new standalone installation, use L/R to choose a language. Use Up/Down
and A or tap the controls to select single or double rows. SELECT, START
or OK saves. B continues without writing a setup file. Leave **Skip setup
next time** checked to go straight to the browser on later starts.

**Menu clicks** and **SD check on boot** start off on a fresh card. The latter reads
`chk16bit.bin` to check storage access and alignment. Copy the kit’s
`moonshell-next` folder for this feature. A missing file or failed read
shows a message. The check does not scan, repair or format the card.
`AlwaysDisabledCheckDisk=1` suppresses the automatic check.

Existing settings, direct file launches and ChildrenMode skip first-run
setup. To request it again, set `repeat_setup=1` in
`/moonshell-next/settings.ini` and start the player by itself.

## Browse

The classic browser fills the lower screen with files. The upper screen shows
the path, time, controls and selected name. A fresh setup uses two-line rows
and 12-hour time. Existing row and time preferences still apply.

Press **START** for **Memo**, **Single** or **Double**, **Options**, **Clock**
and **Exit**. The row-size command names the layout you can switch to. Tap a
command or highlight it with Up/Down and press A. B or START cancels.

Press **SELECT** for **App launcher**, **Audio player**, **System menu**
and **Options**. The audio shortcut opens the highlighted music file or
the first track in the folder. Press SELECT again for Options, or B to
cancel. Empty folders and the compact browser open Options directly.

### Draw a memo

Open a writable folder, then press **START → Memo**. The first stroke
clears the pen illustration. Use the D-pad to choose ink.

| Down | Left | Up | Right |
|---|---|---|---|
| Black | Red | Green | Blue |

- X selects a thick line and Y a thin line. Hold L or R while drawing to erase.
- SELECT swaps between the last two states for undo and redo.
- Press A or B to save and exit. Press START twice to discard. Blank or unchanged pages create no file.
- If saving fails, the drawing stays open. Retry with A or discard with START twice.

The player saves a cropped 24-bit `MoonMemo_*.bmp` in the open folder. Open
it like a picture and press SELECT to edit a copy. This also accepts
`FishMemo_*.bmp` in the same format, up to 256 by 192 pixels. The original
file stays untouched. These controls are available in the classic browser.

### Classic settings

Open **START → Options**. Tap **Apply** or press SELECT to save the whole
draft. Tap **Cancel** or press B to abandon it. START opens Playback checks.

| Category | Controls |
|---|---|
| Global | Language, browser layout, startup history, folder navigation, SD check and menu clicks |
| File list | Extensions, NDS files, file sizes, thumbnails, attribute filters and picture controls |
| ScrSaver | Idle clock, time format, style and background |
| Music | Play mode, covers, timeout, extra buffering, resume, lid playback, gapless audio, meters and EQ |

### Set a wallpaper

Open a picture and press **START**. Choose a layout with **Y** or tap the layout row.

- **Repeat** uses your current zoom and pan on both screens.
- **Span** centers and crops the decoded picture to fill both screens. For large images this may use a reduced preview.
- **Span + 72 px** skips the strip behind the hinge.

Tap **Top** or **Bottom** to lighten that screen, or cycle the combinations with **X**.
Press **A** to save or **B** to cancel. To undo a saved change, press
**START → Restore wallpaper → A** in the classic browser. While a wallpaper
is active, press **Y** in the START menu to open Clock.

Next stores two rotating snapshots in `/moonshell-next/wallpaper0.msw` and
`wallpaper1.msw`. With neither snapshot present, it checks for an existing
`bgbmp.dat` in `/moonshell-next/`, `/moonshl2/internal/` or
`/fishell2/internal/`. Original wallpapers and images are read-only.

### Switch layouts

Prefer the previous layout? Open **Options → Global → Classic browser**, turn
it off and press SELECT to save. To switch back, use page three of compact Options. ChildrenMode retains the compact layout.

- Move with Up/Down and change pages with Left/Right or L/R. A opens your selection and B goes up a folder.
- Choose **START → Clock** or tap **Clock** in the compact header for the time. Use L/R to change the style, Left/Right to browse months, A for today and B to return.
- Hold L and press SELECT for Recent. X turns history on or off and saves the current settings. History starts off. When enabled it remembers up to eight files as you close them. Press Y twice to clear the list. Turning it off keeps the saved list. Enable **Options → Global → Recent on startup** to open a nonempty history at boot. History must also be on. ChildrenMode and direct launches skip this menu.
- Drag the right edge to jump through a long folder. Tap its arrows to move one item. In the song list, tap the bar to jump.
- Flick the list to keep moving after release. Touch again or press a key to stop it. Numbers sort naturally, so Volume 2 comes before Volume 10.
- Hold SELECT for three seconds in the browser to save a BMP of both screens under `/moonshell-next/screenshots/`. A short press opens the SELECT menu in the classic list.
- Drag the list to scroll. Tap an item to select it and tap it again to open it.
- X toggles hidden files. Y toggles system files. Choose **START → Exit** to return to your launcher. In the compact browser START exits directly.
- In the classic browser choose **START → Options**. Use L/R or tap a category. Drag the bar on the right to reach more rows. Use Up/Down to choose a setting and A or Left/Right to change it. Press SELECT again to save, or B to cancel.

If a folder looks empty, check the lower screen. **Filtered items** lists the settings that hid supported files. Press **A** or tap **Show once** to reveal them until the next scan. For a lasting change, press **SELECT**, turn on **Show archive** and press **SELECT** again. The archive attribute is common on copied MP3s and other ordinary files. **Show once** is unavailable in ChildrenMode. If the card could not be read, A retries the scan.

Hold a text file, picture or DPG still for about two thirds of a second, then lift the stylus. In the classic list, you can also highlight the file and hold **A** for the same time, then release. Pick an encoding before reading, choose picture zoom or start the video paused on its first frame. Dragging cancels the hold. ChildrenMode keeps the normal tap controls.

To hide specific folders, list their full card paths in `/moonshell-next/hidepath.ini`. Use UTF-8 and one path per line, up to 64. For example, `/media/private` hides only that folder. X shows hidden entries. An existing `/moonshl2/hidepath.ini` or `/fishell2/hidepath.ini` works as a fallback. These are display filters and do not block explicit file launches.

Under **ScrSaver**, **Idle clock** opens the clock after 5, 10, 30 or 60 seconds without input in the file browser. It starts off. Tap or press a button to wake the browser. An existing power-off timer keeps counting while the idle clock is visible. The clock never interrupts playback.

Choose **Time format** for 12-hour or 24-hour time, **Clock style** for one of three skin layouts, and **Clock background** for the skin clock, upper or lower wallpaper. Use SELECT to save. The file-list clock follows the same time format.

Under **File list** you can show or hide filename extensions in list rows, NDS files, file sizes and image or movie thumbnails. Pause on a picture or video for about half a second to see an available preview. Move the selection to bring back file details. Both classic row sizes show available thumbnails and DS banner icons. Loading pauses during navigation. For pictures without previews, only a small selected file can be decoded in the list. Open larger files to view them. In **Global**, turn **Change folders** off to keep A and B from changing directories. This is a navigation preference. Recent files and direct launches can still open another path.

Options include language, cover art, folder playback and file filters. **Bottom light** turns off the lower screen during playback after 5, 10 or 15 seconds. The default is off. Tap once to wake the controls. The language picker has 15 choices. Arabic, Russian, both Japanese profiles, Simplified Chinese, Traditional Chinese and Korean have built-in control fonts. The Japanese entries share menu glyphs. Fixed Japanese uses half and full cells for reader text and bitmap filenames. Next looks for a matching installed Japanese, Korean, Chinese or Western font pair when a custom pair is absent. Save the selection with SELECT before opening the separate tools. Some startup errors and technical details remain English.

## Accessories and homebrew

Hold R and press SELECT. In the compact browser you can also tap the folder path. Use the arrows or L/R to change pages. The top screen shows the selected path. Press A to open the confirmation, then tap **Launch** or **Cancel**, or use A and B. With touch, tap an unselected row once to highlight it and again to confirm its path. B or SELECT leaves the list. You can also open a homebrew `.nds` directly in the browser. Keep retail games in your game launcher.

The menu discovers up to 64 tools at startup in `/moonshell-next/launch/`, `/moonshl2/launch/` and `/apps/Moonshell-next/`. Exit support depends on the application. MoonShell can offer a return path when the launcher supplies its full `sd:/` or `fat:/` executable path. Flashcart return also requires a DLDI driver no larger than 8 KiB.

### Open files with another app

Put a compatible application in `/moonshell-next/extlink/`. Name it for the file extension, for example `txt.nds` or `txt.viewer.nds`. Restart MoonShell. Opening a TXT now asks before handing its full path to the app as the first argument. Move the handler out and restart to restore the built-in reader.

Next checks that folder before `/moonshl2/extlink/`. A plain extension name takes precedence over a named variant in the same folder. Up to 64 extension mappings are supported. Classic handlers also receive `/moonshl2/extlink.dat` with Unicode and short FAT paths. The first existing non-EXT0 file is retained as `msnext.orig`. Long or unrepresentable classic paths can fail. Back up existing configurations before testing older applications.

## Music and video

### Restore a MoonShell 2.10 music queue

From a folder, hold **SELECT** and press **X**. Next reads `/moonshl2/internal/resume.pls` on the active card and leaves the original file alone. Press B during loading to cancel. This shortcut is unavailable inside a playlist, in ChildrenMode or with the folder lock enabled.

If the saved song is available, it opens paused. Press **A** to continue. WAV positions use the original sample count. MP3 positions are approximate because the original player saved its read position ahead of the sound. Other formats start at the beginning. Missing entries, external handlers and nested playlists are skipped. If only the saved song is missing, choose another track from the remaining list.

Use **B** to stop and **B** again to return to the original folder. This command reads the binary PLS2 format from 2.10 Stable. It does not read a desktop PLS radio playlist.

### Listening Home

The classic browser is still the default. Hold **SELECT**, then press a direction in the browser. These shortcuts are available outside Children Mode and Folder Lock.

| Button with SELECT held | Action |
|---|---|
| Right | Open Continue Listening |
| Left | Open Up Next |
| Up | Insert the highlighted track after the queue's current position |
| Down | Append the highlighted track |
| B | Inspect a file's media header and compatibility hints |
| A on a playlist | Create a Gloam shortcut beside the playlist on DSi SD |

Tap a tab or use **L/R** to switch between Resume, Queue and Top. Tap a row to select it and tap again to open it. Press **B** to return to the browser. **SELECT** toggles whether this screen opens on startup. An explicit file launch or the existing resume-on-start setting takes priority.

Enable history under **L + SELECT → X** to see up to five unfinished tracks and a list ranked by plays. MoonShell keeps up to 48 recent items here. A completed track or a stop at least ten seconds into a track counts as a play. **X** forgets an entry. Opening an unfinished entry seeks to its saved time and pauses. The cover can come from the file or a folder picture.

In Queue, press **A** to play from the selected occurrence. Use **Left/Right** to reorder, **X** to remove and **Y** to undo the last removal. Otherwise Y starts the track from the beginning. The queue plays in order. Stop normally before powering off. The two generations of `listen0.bin` and `listen1.bin` in `/moonshell-next/` store the queue, position and recent listening information. Queue persistence works with history disabled. Disabling history hides earlier activity. Clearing history is separate.

### Edit Up Next while listening

Press **Y** on the music controls to see the track list. Highlight a playable track and use the following combinations.

| Hold | Press | Action |
|---|---|---|
| R | A | Play the selection after the current track |
| R | B | Append the selection to Up Next |
| L | SELECT | View Up Next without adding a track |

Adding a track keeps the current song playing and switches to queue order. An existing copy of the current song is reused when possible. The first transition after an edit may have a gap. CUE chapters and multi-song game music are excluded from live additions.

In Up Next, press **Up/Down** to select a row. **Left/Right** moves an upcoming track and **X** removes it. The asterisk marks the current song. **B** returns to the browser list while playback continues. To save immediately, press **A** to pause and **Y** to save. Otherwise changes are written on a normal stop or track change. If you opened a queue unrelated to the playing song, first use R + A or R + B in the music list.

### Albums and recently added music

Press **START** in Listening Home or tap Albums. The scan checks the current card, respects file filters and reads tags only for new or changed entries. Press **B** to cancel. The album cache is `/moonshell-next/albums.idx`. A missing cache can be rebuilt. The timestamp and file size identify changes, so replace the cache if a tag editor preserved both.

- **A** opens an album or plays a track. **Y** queues the highlighted album or song.
- **L/R** switches between albums and recently added tracks. New means first discovered by this index. The initial list follows scan order.
- Albums group by title, album artist and year when available. The track artist is used when album artist is missing. Set a consistent album artist and year on compilation tracks to keep them together. Untagged albums fall back to folder names. The first scan after upgrading refreshes older album labels. The index is bounded at 1,800 tracks in DS mode and 12,000 in DSi mode. Available memory may lower this limit. An incomplete scan does not replace a complete cache.

### Listening shortcuts

- In the music list, hold **R** and press **SELECT** for the spectrum. **X** cycles through three styles. **A** pauses. **B** returns to the list. With a matching LRC file, Up/Down scrolls lines, **Y** follows the current cue and Left/Right adjusts timing.
- **START** in the spectrum view switches both screens off and locks the controls. L/R adjusts volume. Hold START for about a second to unlock.
- Open Bookmarks with **L + Y** in the music list or **Y** in video. Save a slot with **X**. **L** names it with the touch keyboard. Hold **R** to record a voice note and release to save up to ten seconds. **B** cancels recording. **SELECT** plays the note. WAV files remain in `/Recordings/` even when a reference changes.
- In Bookmarks, Left goes back ten seconds and Right skips thirty seconds. **START** opens Chapters. Highlight a chapter and press **A** to jump, **X** to stop at its end or **Y** to cancel the stop. Use B to close each panel. Stopping returns to the list without powering off the console.

Use a UTF-8 sidecar such as `Episode.chapters.txt` beside `Episode.mp3` for up to 128 chapter starts. CUE tracks are also available when opened via their sheet. Without chapters the end of the track is available.

```text
00:00:00 Introduction
00:03:30 Interview
00:28:10 Closing notes
```

### Launch from Gloam

Save a UTF-8 text file with the extension `.argv`. Use the actual SD paths and double quotes around names with spaces. For example, this shortcut starts the first playable entry of a playlist.

```text
"sd:/apps/Moonshell-next/moonshell-next.nds" --play "sd:/Music/Road trip.m3u8"
```

Replace the arguments after the executable with `--listen`, `--queue` or `--albums` to open a page. A playlist path alone opens the list without autoplay. The test kit includes `Moon tests/Play playlist.argv`. Generating a shortcut with SELECT + A requires an SD-absolute launcher path.

### Search for music

Hold **SELECT** and press **Y** in a folder or loaded playlist. Type part of a filename with the touch keyboard. Spaces separate terms, so `live 02` matches both terms in either order. ASCII letters ignore case. Use Up/Down to pick a result, Left/Right to page, A to play, X to clear the query or B to return. This filters the results screen and leaves the playback order alone.

Press **R** to scan the active card without starting playback. Press it again to return to the loaded list. **B** cancels. Folder lock prevents a whole-card scan. **L** cycles through path, artist, album, genre and title. Tag search checks MP3, M4A, FLAC, Vorbis and Opus one file at a time. Use path search for untagged files and large libraries.

In Artist, Album and Genre, the number next to each group counts tracks. Press A to see the files. Type to narrow them by path. Press B to return. Missing tags go under **(Untagged)**. After scanning, album tracks sort by disc, track number and filename. Press Y on a group to add it in one step. If the group exceeds the remaining mix capacity, nothing is added.

**Y** adds the highlighted result to the persistent queue. Press **START** to edit. Up/Down selects a track, Left/Right moves it and X removes it. Press START, type a new name or accept the numbered suggestion, then press START again to save an M3U8 in the current folder. Existing files are protected. The mix holds 256 entries including repeats.

### Playback tools

In the music list, hold **L** and press **X** for live sound controls. Adjust low, mid, high, balance, mono or **Map ABXY**. The four letters show what the physical A, B, X and Y buttons do during music playback. For example, BAYX swaps both pairs. Choose a layout with Left/Right. Y saves the layout in settings. X resets the panel and mapping, then Y saves the reset. Shoulder combinations and the panel itself always use the original buttons. On-screen help shows the default layout. ReplayGain reads track or album gain on FLAC, Vorbis and Opus. Positive gain requires a matching peak. Enabling it disables gapless staging so the next track can load its own tags. Sound adjustments last until reset or restart. X resets and B closes the panel. Choose **Pocket lock** with A and hold START for a second to unlock. Reserve shows buffered samples when MP3 read-ahead is active. Refills count fallback decoding and Late counts overdue updates. Neither counter measures audible dropouts directly.

Press **Y** during video or **L + Y** in the music list to open four bookmarks for the current file. Choose a slot, press X to save or A to jump. B closes the panel. The last saved video and subtitle offsets apply to all slots for that file. Marks live under `/moonshell-next/marks`. Replacing or renaming the file can invalidate them. For a whole-second loop, press Y inside the panel at the start, repeat at the end, then repeat once more to clear. FV seeks to the preceding keyframe.

Place a UTF-8 `Movie.srt` next to `Movie.fv`, `Movie.dpg` or another supported movie. X toggles captions. Hold L and press Left/Right to shift video, or hold R to shift subtitles. Each press changes timing by 100 ms within five seconds either way. The reader accepts up to 192 KiB and 2,048 cues.

### Optional music features

Choose **Options → Music** or page four of compact Options. Save with SELECT. These additions start off.

| Setting | Behavior |
|---|---|
| Extra buffer | Doubles the normal playback buffer and adds up to 16 KiB of decoded MPEG audio when memory allows. Try it on a slow card. It adds control latency. |
| Resume music | Exit with START while playing a seekable track. The next regular launch opens it paused. Press A to continue. B stops without making a checkpoint. |
| Lid playback | Keep playing with the lid closed. Open it to wake the displays. Car supply mode takes priority. |
| Gapless | Join adjacent tracks of the same type and output rate in ordered or repeating playback. WAV, FLAC, Opus and tagged MP3 are supported. Use matching extensions. MP3 needs recognized Xing/Info encoder delay and padding. Other transitions, including insufficient memory for another decoder, use normal track changes. |
| Stereo meters | Choose Peak or Wave on the classic music list. Cover art, timed text, MIDI and multi-track information take priority. |
| Equalizer | Flat leaves PCM unchanged. Bass, Treble and Voice change the mix, which may also affect perceived volume. |

Resume stores a path, file size, modification time and whole seconds in rotating `music0.pos` and `music1.pos` files under `/moonshell-next/`. A successful restore consumes the checkpoint. A direct file launch, ChildrenMode or folder lock skips restoration. Multi-track game music and shutdown without a clean exit do not create a checkpoint.

### Classic music shortcuts

In the classic file browser, hold **R** and press **A** to play the current folder in order. Hold **L + R** and press **A** to search the current card for music. Press **B** during the scan to cancel. The list lives in RAM and respects your file filters. A folder lock disables the card scan. ChildrenMode uses the compact browser.

The card scan skips playlists and external handlers. It stops if a path, folder depth or memory limit is reached. Press **B** to stop playback and **B** again to return from the card list. Starting an ordered session leaves your usual play mode intact unless you change it.

With the classic music list open, try these controls.

| Buttons | Action |
|---|---|
| L or R once | Page through the list after a short pause |
| L or R twice | Previous or next track |
| Hold L or R | Seek backward or forward in five-second steps |
| L three times, L + R or L + Up | Pause or resume |
| R three times | Turn both lights off while playing. Press a button to wake |
| L + A / B | Next / previous track |
| L + Down / Left | Cycle play mode / show controls |
| R + Left / Right | Seek back / forward by 1% |
| R + Up / Down | Seek back / forward by 5% |

For timed text, put a UTF-8 file such as `Track.lrc` next to `Track.mp3`. Use a timestamp such as `[00:12.50]` before each line. The classic list shows the previous, current and next lines. If cover art takes priority, turn it off before reopening the track. MIDI and multi-track displays keep their own information. Use **R + X** or **R + Y** to move the text 100 ms earlier or later for this session. The player reads up to 1,024 timestamps from a file smaller than 64 KiB.

### Playback controls

These shortcuts apply on the playback controls screen. Press Y from the music list to reach it.

| Button | Action |
|---|---|
| A / B | Pause or resume / stop |
| Left / Right | Seek about five seconds |
| Up / Down | Adjust volume |
| L / R | Previous or next track |
| X | Cycle music playback modes |
| Y | Browse audio in this folder while the current track plays |
| SELECT | Cycle the playback timer through 5, 15, 30, 60, 90 minutes and off |

Open a local M3U, M3U8, PLS or CUE file to browse its entries in playlist order, including repeats. Select a track and press A to play. Choose **Folder** to continue in order. Press B to stop and B again to return to the playlist file. Hold B to cancel a long playlist scan. Save playlists in UTF-8 and use relative paths or absolute paths on the same card. Missing files, nested playlists, external handlers and URLs are skipped. M3U and M3U8 can mix native movies and music. PLS entries follow file order. CUE uses up to 99 AUDIO tracks with INDEX 01 and whole-second precision. The binary 2.10 resume.pls has its own shortcut.

The classic browser normally keeps the file list open during music playback.
A pauses or resumes the current track, or opens another selection. B stops
playback. Y switches to the player controls. Cover art, MIDI, multi-track files
and an explicit `WhenMusicShowMP3Cnt` preference can change the starting view.

On the controls screen, tap the playback bar to seek. Press X in the track list to show the entire current folder, then X again to filter to tracks. Audio continues while you browse. Opening another item stops the current file. In the track list, a skin icon or `*` marks the playing file. Press A to switch tracks or Y to return to the controls. In compact mode B also returns to the controls. The timer stops playback and returns to the browser. It never powers off the console.

With a compatible skin, the music buttons run from previous, pause or resume, next, to stop. The middle button below them changes the play mode. Repeat 1, Loop all and Shuffle use the skin’s original buttons when available. Tap the button or the play mode label, or press X. In video, the arrows jump five seconds. Tap the vertical volume bar to set the level and the bottom strip to change the timer.

**Once** stops at the end of the track. **Folder** continues to the last song. **Repeat 1** repeats the current track. **Loop all** wraps around the folder. **Shuffle** chooses another song when possible. Save your choice in Options.

**Native video** includes FVDS and DPG. The following additional profiles are experimental. Start at 10 fps. Keep clips small and use frequent keyframes for seeking. A filename extension alone cannot tell you which codecs are inside.

| File | Picture | Sound |
| --- | --- | --- |
| MP4 or M4V | H.264 Baseline with up to two reference frames, or MJPEG | AAC-LC |
| AVI | MPEG-4 Part 2 I/P pictures at 256 pixels wide with even height, or MJPEG | Constant-rate MP3, signed 16-bit PCM or silent |
| WebM | VP8, one visible picture per block | Opus |
| MKV | VP8 or MJPEG | Opus or little-endian 16-bit PCM |

Use constant frame rate and at most 256×192. AVI, MP4, MKV and WebM can try sources up to 60 fps. The player follows the audio clock and displays as many frames as the console can decode. When playback falls behind, it skips extra MJPEG pictures and keeps the reference pictures needed by other codecs. For smoother playback on an original DS, try 10–12 fps and frequent keyframes. Higher rates can still cause stutter or audio gaps.

Try 160×112 for H.264 and VP8. Use DSi mode for VP8. DS-mode tests missed audio deadlines even at 160×112. AVI needs one RIFF with video first. For MPEG-4 Part 2, try 10–12 fps and disable B-frames. Recognized tags include XVID, FMP4, DIVX, DX50 and MP4V. The tag alone does not guarantee compatibility. MP3 seeking uses the declared byte rate and can be approximate. MKV and WebM use two unlaced tracks, millisecond timestamps and an in-memory index limited to 16,384 packets per track. Hold B to cancel indexing. VP9, AV1, H.264 Main/High and B-frame Xvid are unsupported.

**Lossless audio** includes integer WavPack (.wv, up to 24 bits) and 16-bit ALAC in M4A with standard compression parameters and up to 4,096 samples per packet. Use mono or stereo at 8–48 kHz. Hybrid WavPack and raw ALAC streams are unsupported.

**Additional PCM** includes signed 8/16/24/32-bit AIFF, uncompressed AIFC (NONE, twos, sowt) and AU/SND. Compressed AIFC and µ-law AU are unsupported.

Try PCM WAV (8, 16, 24 or 32 bits, including extensible PCM), 32-bit float WAV, MP2, MP3, Ogg Vorbis, Ogg Opus, FLAC, 8-, 16- or 24-bit mono or stereo TTA1, AAC-LC in M4A or MP4, and DPG with MP2, embedded Ogg Vorbis or a complete PCM or float WAV stream. DPG files with a THM0 thumbnail show it after a short pause. Direct MP4 and M4V files with constant-rate MJPEG and AAC-LC can play video. Other supported MP4 audio tracks keep audio-only playback. MoonShell plays the first classic WMAv1 or WMAv2 track in fixed or variable packet `.wma` and `.asf` files with declared packet sizes. Other streams, including video, are skipped. Grouped payloads with complete blocks are supported. Seeking is approximate. WMA Pro, Lossless, Voice, protected files and HE-AAC are unsupported. MPEG seeking and duration are approximate. Mono and stereo sample rates from 8 to 48 kHz are supported. Rates above 32,768 Hz are halved for output.

Use `.opus` or `.ogg` for a single mono or stereo Opus stream. The fixed-point decoder outputs 24 kHz stereo. Multi-channel mapping, chained streams and oversized packets are unsupported.

MP3, M4A, FLAC, Vorbis and Opus can display the title, artist and an embedded JPEG or PNG. MP3 reads Xing, Info and VBRI indexes for duration and seeking. It reads ID3v2.2, v2.3 and v2.4 tags. Supported JPEG covers up to 1536 pixels per side and 512 KiB use reduced decoding when large. Xing and Info headers improve MP3 duration and seek estimates. Folder pictures can use `jacket.bmp`, `cover.jpg` or `cover.png`.

**MIDI** needs a user-supplied `/moonshell-next/bank.sf2`. Try a small SoundFont up to 768 KiB on DS or 4 MiB on DSi. Seeking restarts held notes, including pedal-held notes, using the current program. A restarted note can sound different from its original attack.

**Tracker modules** can be MOD, XM, S3M or IT. The file limit is 512 KiB on DS and 4 MiB on DSi. Playback stops at the first loop.

**Game music** supports AY, GBS, HES, KSS, NSF, NSFe, SAP, SPC and experimental uncompressed GYMX and VGM/VGZ. The VGM reader accepts a subset through 1.50 with PSG and YM2612 writes. Data blocks, YM2413 and newer chip commands are unsupported. L/R changes tracks within a file first. The default track limit is three minutes. Tests for modules, MIDI, NSF and SPC used silent fixtures.

### Optional 2.10 settings

The player checks `/moonshell-next/moonshl2.ini` first, then `/moonshl2/moonshl2.ini`. It never writes either file.

The original **SetPassword** utility writes to the second file. If you maintain a separate Next INI, copy the complete `Password` line into its `[System]` section. A valid `StartupButtons` setting takes priority. The original prompt accepts one to eight buttons. A confirms the entry and a mismatch lets you retry. If Next reports an invalid setting, check the INI with the original utility. Both prompts are convenience features and leave the files on the card readable.

MP4 is visible by default. To show AAC-LC in 3GP files, add the following to your own INI file.

```ini
[M4APlugin]
Ext3GPisProcessedAsM4A=1
```

The player also reads key repeat, game music track limits and MIDI voice and volume settings. MIDI voices are capped at six on DS and twelve on DSi.

For a simpler interface, add `ChildrenMode=1` under `[System]`. This hides Options, recent files, hidden and system file toggles, skin files, row switching, copy editing, external handlers and NDS launching. Bookmarks, playback and launcher shortcuts remain available. It provides no access control.

Other optional switches belong in their own sections of the same INI file. Leave a key out to retain the default.

| Section | Key | Behavior in Next |
|---|---|---|
| System | `VRAMCacheEnabled=1` | Precompute the lower wallpaper in 96 KiB of RAM when available. The SDK controls VRAM. |
| System | `DetailsDebugLog=1` | Save one numbered counter report on START exit. No filenames or continuous playback log. |
| System | `UseGBACartForSwapMemory=1` | Permit the IPK expansion cache. An explicit `UseSlot2RAM` takes priority. |
| DiskAdapter | `SlowDiskAccess=1` | Doubles the playback buffer to 8,192 output frames. This uses extra memory and can increase control latency. |
| PlayList | `IgnoreComplexDecoderFlag=1` | Force full music redraws. Otherwise the clock and progress bar can update alone under load. |
| FLACPlugin | `AcculacySeeking=1` | Search for FLAC frames independently of the embedded seek table. Both modes target PCM samples. |
| MIDPlugin | `ShowInfomationMessages=1` | Show tempo and active voices during MIDI playback. |
| MIDPlugin | `ShowEventMessage=1` | Show the last MIDI event number, channel and type, or tempo change. |
| MIDPlugin | `ReverbFactor_ToneMap=64` and `ReverbFactor_DrumMap=48` | Set effects sends from 0 to 127 for melody and percussion. Both default to zero without an INI. |
| PlayList | `IgnorePlayMode_AlwaysOne_FromUserRequest=1` | Manual previous and next use folder order even during shuffle. |
| FileList | `SwapTopBottomDisplay=1` | Put the file list on top. Tap once to move it to the touch screen. Directional navigation moves it back up. |
| FileList | `PowerOffTimerWhileNoInput=3600` | **Powers off the console** after one idle hour in the browser. Set seconds from 1 to 86400 or 0 to disable. Only enabled by an explicit setting in `/moonshell-next/moonshl2.ini`. Playback and dialog time do not count. |
| GMEPlugin | `SimpleLPF=1` | Game music filter. Use 0 for off, 1 for light or 2 for heavy. |
| GMEPlugin | `ReverbLevel=64` | Set echo depth from 0 to 128 for supported game music formats. |
| FileList | `WhenMusicShowMP3Cnt=0` | Start audio with the folder visible. Use 1 for the control screen. |
| TextPlugin | `AlwayUseTextEditor=1` | Open the copy editor when a text file opens. The spelling is intentional. ChildrenMode disables editing. |
| System | `UseInternalIPK=1` | Use the built-in picture book viewer even with an IPK handler installed. |
| System | `UseSlot2RAM=1` | On DS or DS Lite with a Slot-1 storage driver, try a compatible RAM expansion for the IPK cache. Off by default. |
| System | `Password` | Reads the original SetPassword utility's numeric setting. Enter the buttons in order and press A to confirm. START and SELECT can be part of this sequence. |
| System | `StartupButtons` | Optional Next-only prompt. Enter 4 to 12 uppercase letters from A, B, X, Y, L and R. Press those keys one at a time at startup. START exits. |

**Car playback is opt-in.** Set `CarSupplyMode=1` in `[FileList]` to cycle stereo, left only and right only with SELECT while music plays. Closing the lid or disconnecting external power pauses music and turns off the backlights. Open the lid and restore power or press a key with the lid open to resume. **The console powers off after ten minutes of waiting.** The charger signal and shutdown still need physical tests. Use the normal mode for ordinary lid sleep.

Only the INI in `/moonshell-next/` can opt into car playback, idle shutdown, automatic alignment tests, expansion RAM or automatic exit reports. These settings stay off when loading the original installation as a fallback.

The optional startup sequence is visible in the INI file. Anyone with access to the card can remove it. Delete the line or set it to 0 to disable the prompt. It provides no protection for card contents.

### Checking a playback problem

After stopping the file, open Options and press START. Press **X** in **Playback checks** to save the counters to `/moonshell-next/report001.txt` before playing another file. Reports use the next free number up to 999 and exclude filenames. No report is written during playback. See [hardware checks](HARDWARE.md) for the optional test kit. ARM9 SP* shows the deepest stack sample observed at instrumented points. VRAM A+C shows the fixed bank allocation. The Files line reports the last scan size and elapsed milliseconds. RAM counts 4 KiB filename blocks.

## Pictures and skins

Open a JPEG, PNG, BMP or still GIF. Press A for original size and again to fit. Y selects 50% and X selects 200%. L/R steps through pictures in this folder. Oversized uncompressed 24- and 32-bit BMPs can open as reduced previews.

Under **Options → File list**, enable **Remember zoom** to carry the last zoom level across pictures and IPK pages until you quit. The default start position is the center. With this option off, pictures open in Fit. A long press on a picture in the browser lets you pick a different zoom before opening it.

**Fast pan (D-pad)** increases each step from 32 to 64 screen pixels. **Fast drag (stylus)** doubles the distance moved when dragging outside the overview. Both switches start off.

In the **classic viewer**, drag the picture on the touch screen. Hold L or R while dragging to move using the upper overview. The top corners switch pictures. The bottom left cycles zoom and the bottom right opens picture options.

Press **SELECT** on a regular picture to open options even with corner controls off. SELECT on a memo edits a copy. Choose whether to show file info and corner controls, set the starting position for zoomed pictures or advance automatically every 10, 30 or 60 seconds. Slides stop at the end. Press **START** or **SELECT** in options to apply, or **B** to cancel. ChildrenMode restricts these settings.

In the **compact viewer**, the lower display shows an overview when the picture extends past the screen. The yellow outline marks the visible area. Drag the yellow frame to scroll from the point you grabbed. Tap elsewhere in the overview to center the picture there. Outside the overview, drag to pan or tap to switch zoom.

Pause on a built-in IPK entry for a cover or first-page thumbnail. Books without thumbnails wait until you open them. For PackedImages01 IPK books, L/R changes pages. When a page cannot be decoded, the viewer checks up to three more pages in that direction. The page counter shows the actual page and a notice identifies the first skipped page. A valid thumbnail still works if later thumbnail metadata is damaged. Fit uses the embedded preview or builds one from supported tiles if the previews are missing or unreadable. Building one can take longer on large pages. A, X and Y load the visible part of the full picture for supported 64-pixel tiles. Pan with the D-pad or drag the image. **Preview only** means the original detail is unavailable. When prompted to launch an external IPK viewer, press **X** to open this book in MoonShell-next once. A launches the configured app. Set `UseInternalIPK=1` to use the built-in viewer every time.

The normal cache holds up to 24 tiles. With `UseSlot2RAM` enabled, a compatible expansion increases it to 64. Look for **Slot-2** beside the page number. Keep the pack inserted until power-off. DSi mode, Slot-2 storage drivers and unidentified storage buses skip this feature.

JPEGs follow EXIF orientation. Leave a JPEG highlighted to see its embedded thumbnail if present. For oversized photos without one, the player can display a reduced preview up to 512 pixels along the longer side. Progressive previews use coarse color blocks at one eighth size or smaller. Separate color scans and Adobe CMYK are supported. Files over 8192 pixels per side, over 24 megapixels or with unsupported scan layouts may still need an embedded thumbnail. Original photos stay untouched.

Open a compatible `.skn` to try its backgrounds, row graphics and icons. Skins can also supply colors for lists, reader text, bookmarks and the app launcher, the scrollbar, music and video buttons, setup backgrounds and the clock. Missing controls use the built-in layout. Choose Single or Double in the START menu for 18-pixel or 34-pixel rows. The list scrolls to keep the selected row visible. The compact browser retains the header switch with compatible skins. The fallback skin paths are `/moonshell-next/default.skn`, `/fishell2/skins/default.skn` and `/moonshl2/internal/default.skn`.

For an optional startup animation, put your own zlib or palette LZSS16 MoonShell `splash.ani` in `/moonshell-next/`. Next also checks the two original internal folders. Hold a button to skip it. Direct file launches skip the splash.

The internal IPK viewer supports 2.10 CustomJPEG YUV411 pages, including books without thumbnails. If an external viewer is configured, press X at the launch prompt to try the internal one.

## Text and bookmarks

Open a TXT, MD or LOG file. Swipe or tap either half of the bottom screen to turn pages. Left/Right also works. In classic mode A turns the page. The percentage tracks bytes through the end of the displayed page. Press SELECT and choose **Encoding**. In compact mode press X instead. The filled radio button marks the current encoding. Left/Right changes columns. Tap an entry to apply it. A applies a change and returns to page one. B cancels.

UTF-8, UTF-16 LE, UTF-16 BE and Latin-1 work without tables. The test kit includes eight conversion tables. CP950 uses Big5. Some older packs put CP936 data in its place, which the reader rejects. Back up custom tables before updating. The reader checks the `unicode` folder under `/moonshell-next/`, `/moonshl2/` or `/fishell2/`. Supported tables are cp1252, cp437, cp850, cp932, cp933, cp936, cp949 and cp950. Install the appropriate font pair as well.

For multilingual filenames and text, supply matching MoonShell `font12.glf` and `font12.glw` files in `/moonshell-next/`. The reader also checks the selected language’s font folder and the Japanese fallback in MoonShell and FishShell. If no classic font loads, it tries `/moonshell-next/reader.fnt`. The optional compact font covers Latin and many Japanese, Chinese and Korean characters. It lacks Cyrillic and Arabic. Unsupported characters appear as question marks.

If the original book has a matching version 6 `.bkm` beside it, Next offers the four saved positions as `BKM #` entries. Keep both files together and choose the correct encoding first. The number is the original line. Next rebuilds its own pages on load, which may take time on long books. A saved Next slot takes priority. Saving leaves the original bookmark file unchanged.

Press L to save to one of four slots. R opens the load screen. Highlight a saved slot to preview its text on the upper screen. Cancelling keeps your page and encoding. Use Up/Down and A, or tap a row to select and again to confirm. B cancels. In classic mode X also opens Save and Y opens Load. In compact mode Y saves directly to slot one and SELECT reloads it. Existing Next bookmarks occupy slot one. Use the same font layout. The reader indexes up to 16,384 pages as you read, subject to free memory. Earlier bookmarks still load.

Choose **SELECT → Edit a copy** in classic mode or press A in compact mode. For older documents or UTF-16 without a byte-order mark, choose the correct encoding first. The editor converts UTF-16, Latin-1 and supported code pages to UTF-8. Invalid sequences and unmapped bytes stop conversion. The converted copy must fit in 128 KiB. The cursor and backspace move by code point. The on-screen keyboard inserts ASCII. UTF-8 byte-order marks are preserved. Use the keyboard and move with the D-pad. L/R jumps to the beginning or end. START writes a numbered copy in the same folder with LF line endings. B cancels.

## Voice recorder

Open `moonshell-recorder.nds`. Press A to record up to 30 seconds, then A to stop. Press X to listen before saving. X stops the preview and keeps the clip in memory. Press A to save or B to discard. Clips go in `/Recordings` as numbered WAV files. START exits while idle.

## Morning timer and storage check

Open `moonshell-alarm.nds`. Press X to test the sound and X again to stop. For a custom alarm, put a PCM WAV at `/moonshell-next/alarm.wav` before opening the timer. Use 0.1 to 30 seconds with at most 524,288 sample frames, such as a 16 kHz recorder clip. Stereo is mixed to mono. The alarm repeats from RAM and falls back to a beep if the file is missing, silent or unsupported.

Set the hour with Left/Right and minutes with Up/Down. Press A to arm the next occurrence. A snoozes for five minutes while ringing. B cancels. Leave the console powered on with the lid open.

Open `moonshell-probe.nds`. Press L to compare word and halfword reads of `/Moon tests/chk16bit.bin`. Use the supplied pattern or the original internal file. A baseline error can mean the file itself is damaged. The result describes the mounted FAT path, which may buffer reads. The probe leaves disk drivers unchanged.

Under `[DiskAdapter]`, `AutoDetect1632bitsReadAccessMode=1` runs this diagnostic when the probe opens. `AlwaysDisabledCheckDisk=1` suppresses the automatic check. `Ignore16bitReadTest=1` skips the halfword pass. `CheckDiskType1=1` shows more frequent scan progress without logging paths to the card.

SELECT reports used and free space. Y checks expansion RAM on DS or DS Lite with supported Slot-1 storage. A returns to the overview. Press X to read every accessible file from the root. Hold B to stop. START exits the overview or report. This test checks readable file lengths and reports the first problem. It does no repairs or write tests. Paths longer than 1,023 bytes or more than 31 folders deep count as errors.

## Launcher shortcuts

Pass the media path as the first argument. A Gloam shortcut can contain this line.

```text
"sd:/apps/Moonshell-next/moonshell-next.nds" "sd:/Music/My File.wav"
```

You can also pass the path to an `extlink.dat` file containing an EXT0 record. Standalone startup ignores old records.
