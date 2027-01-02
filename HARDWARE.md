# DS and DSi checks

Physical results are still pending. These checks use a separate folder and leave your normal launcher in place.

## Set up once

1. Back up any previous test files. Merge the kit’s `apps`, `moonshell-next` and `Moon tests` folders into the card root. Back up any custom conversion tables first. Keep your settings and bookmarks.
2. Start at low volume. Open **Apps → Moonshell-next → moonshell-next.nds**, then **Moon tests**.
3. On a flashcart, open the NDS file directly. The optional `Channel check.argv` shortcut uses the DSi SD path.

## Check an existing installation

Use a backed-up card. Start the separate player from the console SD in DSi mode and the flashcart in DS mode. Confirm the displayed path, active skin and selection. With both devices available in DSi mode, hold SELECT during startup. Try A and B on separate launches. Use a differently named folder on each device to confirm which one is active. Never remove a mounted card during playback.

Try an MP3 with a large embedded cover. Listen for a dropout or click after seeking in both directions, while paused and after resuming. Compare playback counters on the same card. Check that your old player still opens with its settings and bookmarks.

## Check playback

| File | What to check |
|---|---|
| 01 Left and right | In the classic list, check that the timed labels match the active speaker. Press Y for controls. Sound should start on the left and switch sides every two seconds. Pause with A, press Right once, resume with A and stop with B. The same file should stay selected. |
| 02 Test pattern | Press A twice. Check that the original view returns without leftover pixels. |
| 03 Stereo | Check the cover and title. Listen for skips. Press Y, move through the list and press Y again. The track should keep playing. |
| 04 Channel sync | The cyan half should match the active speaker. Check the beginning, after seeking and near the end. Wait for the browser to return. |
| 05 Bookmark | In classic mode press A, then X and confirm a slot. Reopen, press Y and choose that slot. Check that the same page returns. |
| 06 Unicode | With a compatible Japanese bitmap font, check the first line for 東京 and café. Without one, expect fallback characters. |
| 07 Long sync | Optional 30-minute test. Compare picture and sound near the start, middle and end. |
| 08 Lossless | Compare stereo playback with file 01. Seek both directions, pause and resume. |
| 09 Vorbis sync | Repeat the channel and seek checks from file 04. |
| 10 Mono | Check low-bitrate WMAv1. Both speakers should sound alike. |
| 11 Stereo | Listen for WMAv2 side changes and test seeking. |
| 12 Preview and PCM | Leave highlighted to see the green and blue preview. Open it and compare channel timing before and after a seek. |
| 13 Large photo | Open the color pattern, zoom with X and pan. B should return to the same file. |
| 14 Two streams | Start at low volume. Listen for a steady tone on the first track, then seek. The second track is silent. |
| 15 Progressive | Expect red on the left and blue on the right. Zoom, pan and go back. |
| 16 Picture book | Press A to zoom the red and blue checkerboard. Pan across several squares. R switches to a gray pattern. Try A, X and Y on both pages. |
| 17 Split scans and 18 CMYK | Both should show red on the left and blue on the right. Check the colors at the bottom too. |
| 19 No previews | Expect the same patterns as file 16. The player builds each preview from tiles. If prompted to launch an external app, press X to open once in MoonShell-next. |
| 25 Page recovery | Expect the red and blue checkerboard on page 2/4 and a notice about page 1. R skips page 3 and opens the gray pattern on page 4. L returns to page 2. |
| 26 Big5 | Choose SELECT → Encoding, select CP950 and confirm with A. Check for 漢字. Choose SELECT → Edit a copy and press START to write a UTF-8 copy. Check the copy after reopening it. |
| 27 Mixed scripts | With the compact font, check the accented Latin, Japanese, two Chinese lines and Korean. Test both the reader and the editor. |
| 28 Chroma | Use the internal viewer. Look for orange on the left, gray in the center and blue on the right. Press X for 200%, pan across the squares and press B to return. |
| 29 Channels | Play Opus on both consoles. Listen for the left/right alternation, seek twice, pause and resume. |
| 30–31 First and Second | Enable Gapless and Folder order. Start 30 and listen for a break at the four-second WAV boundary. |
| 32–33 First and Second | Repeat with MP3. Test both settings of Extra buffer. Listen at low volume. |
| 34–35 First and Second | Repeat with FLAC. Try a backward seek before the join. |
| 36–37 First and Second | Repeat with Opus. Try entering the music list before the join. |

After a playback test, press **B** to stop, open Options, then press **START** for Playback checks. Photograph that screen before starting another track. The longest service gap measures how long the player went between audio updates. A late gap is a warning, not proof of an audible dropout.

### Music checks

- On a copy of an existing 2.10 card with a saved music queue, press SELECT + X in a folder. Check the saved song, order, pause state and position. Verify that the original `resume.pls` is unchanged after stopping. Repeat with a missing track.
- Use a long Opus recording with large tags. Try several backward and forward seeks, including the first and last minute. Watch for a pause and compare service gaps on the same card.

- Try the equalizer and both stereo displays on the classic list. Check song changes and cover art afterward.
- Play 29 with Lid playback enabled. Close the lid for five seconds and check uninterrupted sound. Compare with the default sleep behavior.
- With Resume music enabled, press START ten seconds into a long track. Launch again, check the paused position, then press A. Verify B stops without resuming on the next launch.
- Search the loaded folder with SELECT + Y. Try two terms, no matches, clearing with X and leaving with B.
- Compare `late` with `ahead_refills` and `ahead_short_frames` in a saved report. The latter two count requests that needed synchronous decoding after read-ahead started, and the missing source frames. They do not directly count audible skips.

## Check the console

- During WAV playback, close the lid for five seconds. Reopen, wait a few seconds and try pause and resume. Repeat three times. Compare the sound with a run that did not use the lid.
- On DSi SD, open **Channel check.argv** in Gloam. Confirm the WAV starts directly and note where START returns you.
- In the morning timer, check the beep and a custom PCM alarm.wav. Use X to preview, arm it for the next minute, then test snooze and cancellation.
- In the recorder, use A to start and stop. Use X to listen twice, then A to save. Make two clips, then play both in the player’s `Recordings` folder. Confirm the first survived.
- For a longer check, play your own DPG for 30 minutes. Compare lip sync at the beginning and end. Try your own MIDI with a small SoundFont and a game-music file you know well.

Record the console, launcher, SD or flashcart model, file, elapsed time, what happened and whether it repeats. Do not include personal files or recordings in a public report.

To remove the test materials, remove only the `Moon tests` folder and the test shortcut you copied. Restore your previous app files if needed.

## Long playback and skin checks

Use `HARDWARE_SAMPLES=long bash scripts/build_test.sh` to include **07 Long sync.dpg**.
Allow 24 MiB extra on the card. Run it twice on each console.

1. Play from the beginning without seeking. Check that the cyan side matches the speaker at the start, 15 minutes and 29 minutes. Note the first mismatch and whether it grows.
2. Tap halfway along the seek bar, then near the beginning and finally near the end. Pause, seek five seconds and resume. Check that playback ends in the same folder with the file selected.
3. After each run, open **Options → START**. Record the longest service gap, late gaps, skipped draws and peak lag. These counters measure scheduling and drawing. Use the left/right signal to judge sound alignment.

Press X on the playback checks screen to save the counters before starting another file. For a full run without pausing or seeking, divide `presented` by the clip duration in seconds to estimate displayed fps. This counts video page flips. Frame and skip counters vary by codec. Keep each report with the console, card and test number.

Try the same controls with your own MoonShell skin and without it. Check both row sizes, drag the right edge to each end, open Clock, then tap to return. Test the song list with Y and return with B.


## Expansion RAM

Use a DS or DS Lite with Slot-1 storage and a known working RAM expansion. Insert it with power off. Press Y in the probe and record the name and size. On a test copy of `/moonshell-next/moonshl2.ini`, add `UseSlot2RAM=1` under `[System]`. If a legacy IPK handler is installed, add `UseInternalIPK=1` there too.

Open file 16 and check for **Slot-2** beside the page. Zoom and change pages repeatedly. Power off before removing the pack, then repeat without it. Both runs should show the same pictures. The second run should omit the Slot-2 indicator.

## Companion checks

Press SELECT to compare the reported capacity and free space with the PC. Use a disposable card to run X in the storage probe. Cancel one scan with B and finish another. Compare the totals with the card contents. In the morning timer, set a time two minutes ahead. Keep the lid open, listen at low volume and check snooze and cancel.


## Accessories

Launch the player by full path, then hold R and press SELECT. Open the storage probe and press START. Note whether it returns to MoonShell, the launcher or another screen. Repeat on DSi SD and on a flashcart. For a classic handler test, use a separate card with a backup of extlink.dat. Check one filename with spaces and another with non-Latin characters.


## Slow cards

Record the card and launcher, then run the same track with SlowDiskAccess disabled and enabled. Photograph Playback checks after each run. Note any audible skip or delayed button response separately. Repeat after closing and reopening the lid. Use expendable copies for the editor and verify the original survives. Test the default album view and a skin with larger panels.


### Additional checks

- On a spare test card, use SetPassword with a known sequence, including a direction. Confirm the active INI in the player guide. Try one wrong sequence followed by A, then the correct one followed by A. Confirm the browser opens without launching a file.

- On file 06, choose SELECT → Edit a copy in classic mode, edit text, then press START. Check that the new UTF-8 copy opens and that the UTF-16 original remains intact.
- Open file 20 and try seeking forward and backward. Listen for a steady tone.
- On file 21, use Right to advance several pages, save a bookmark, leave and reopen it. Continue beyond page 512 and repeat.
- With a launch prompt displayed, slide the stylus off Launch before releasing it. The app should stay in the player.

### Music folder

- Open 22 Stereo.mp3. Look for the test pattern. Check the left and right channels, seek and resume.
- Compare the duration of 23 Variable.mp3 with file 22. Both should be about 24 seconds.
- Open 24 Music.m3u8. Check for file 23, then 22, then 23 again. The missing path should be skipped.
- In a folder containing only copied MP3s with the archive attribute, disable **Show archive**. Confirm the filter message and press A to reveal the tracks. Leave the folder and return to confirm the filter remains active. Restore **Show archive** and save.

### New compatibility checks

1. In the storage probe press L. Check that the 32-bit and 16-bit reads both finish using the included pattern. If the first read fails, compare the pattern with the original archive before diagnosing the card.
2. Test both a stylus hold and holding A in the classic list. Hold file 06 until the indicator fills, then release. Check encoding selection and B to cancel. Repeat on file 16 for zoom and file 12 for paused video. Drag instead of holding and confirm no menu appears.
3. With a complete skin, check the browser clock, selected file, thumbnail and scrollbar in both row sizes. Test `VRAMCacheEnabled` at 0 and 1.
4. With `SlowDiskAccess=1`, play file 22, seek, pause and resume. Stop and save a report. Compare with the default on the same card.
5. Only on a test card, enable car playback explicitly. Use file 22 to check SELECT channel switching. Verify the pause state survives lid changes and reconnection. Expect shutdown if left in the waiting state for ten minutes. Remove the option afterwards.

### Clock and play mode

- Under ScrSaver in classic Options, choose five seconds, 12-hour time and a wallpaper. Save with SELECT. Wait in the file browser. The first A press should wake the display without opening a file.
- Open the clock manually. Try L/R, switch months and tap the screen to return. Check the clock digits against light and dark backgrounds.
- Play file 01. Press Y if the file list stays open. Change modes with X and the button between the volume controls. With a classic skin, check the repeat, loop and shuffle artwork. The idle clock should stay off during playback.

### Classic browser

- Press START and switch between Single and Double. Scroll past the first screen and tap a partially visible row. The highlight and filename should agree.
- Drag out of a menu item before releasing. Check that it does not launch. Use B to cancel.
- In the classic browser, use R + A to play a folder in order. Stop, try L + R + A and cancel the scan with B. Repeat on a small card and confirm hidden folders stay hidden. Check that stopping and backing out restores the original row.
- In the classic music list, double-tap R to skip forward, triple-tap L to pause and hold L to seek. Triple-tap R, listen for uninterrupted playback and press a button to wake. Check that this first press leaves the selection alone.
- Play a WAV with no cover. Check the current track marker, pause with A, then press Y and verify the list clears. B stops playback.
- In Options, turn off Classic browser under Global and save. Check the compact layout, then restore the classic view.
- Enable Remember zoom, press X on a picture and change pictures with R. Check for 200% with a centered view. Compare normal and fast panning and dragging.
- In the classic viewer, press X and drag. Hold L while dragging and release it. Check that the picture stays on the same page. Tap the lower right corner, select a start corner and a 10-second interval, then apply. Check the next picture and the end of the folder. Disable slides and controls. Reopen options with SELECT and restore controls.
- In the compact viewer, zoom a large picture with X. Touch just inside a corner of the yellow frame. Check that the picture stays still until you drag. Tap outside the frame, drag past the overview edge, then use the D-pad. Check that the outline follows the upper screen. Return to Fit and check that the overview disappears.
- Open file 02 and press START, then A. Return to the list and check both screens. Restart the player, check the wallpaper again, then use START → Restore wallpaper → A. Verify your original image is intact. Repeat with Y twice for Span + 72 px. Tap Bottom and check that only the lower panel lightens.

### Memo and settings

- Open a disposable writable folder. Press START → Memo, draw at all four edges, change colors and widths, then hold L to erase. Press SELECT twice to check undo and redo. Press B to save.
- Open the new BMP, press SELECT, add a stroke and save. Confirm both files open and the first is unchanged. START twice should discard an edit without creating another file.
- Change a file filter, tap Apply, then reopen the screen. Change it back and tap Cancel. Check that the saved setting remains in effect after a restart.

### First launch

With a fresh test folder and no existing settings, select Single and turn
on menu clicks and the SD check. Save, then restart. Check that setup stays
closed and test both navigation and audio playback. Try opening a track
from Gloam directly. Do not remove existing settings to perform this test.

### Native playback checks

Use the included samples without external player associations. Record DS and DSi results separately.

- **38** changes color each second. Check the subtitle change at four seconds. Save a position with Y then X, exit and reopen. Try Y then A and verify the time and caption.
- **39** exercises 160×120 MJPEG with PCM. Check pause, backward and forward seeks, speaker changes and return to the folder.
- **40–42** check AIFF, CUE and PLS. The second CUE entry starts at 12 seconds. The PLS should list AIFF before WAV.
- Press SELECT + Y then R. Check that scanning stays silent. Add two tracks with Y, use START to edit and save, then reopen the new M3U8.
- While playing file 22, enter the list and press L + X. Note the reserve and late counts alongside audible gaps. Check mono, balance, X reset and holding START to unlock.

### Experimental codec and layout checks

- **43 and 44** should play the same eight seconds of channel checks. Seek back and check the left and right channels again.
- **45–47** are ten-second test patterns with alternating audio. Check the moving bars, sound, pause, forward and reverse seeking, and return to the folder. File 47 uses an XVID-tagged MPEG-4 Part 2 stream. Test native Xvid files separately.
- Try the same file in DS and DSi modes. Save the playback report after stopping each clip. Record any audible gaps even if the late count is zero.
- In the music list, press L + X. Set Map ABXY to BAYX and press Y. Reopen MoonShell and verify B performs the original A action. Return to L + X, press X then Y to restore defaults.

### Listening Home and voice notes

1. Use SELECT + Down on two tracks, then SELECT + Up on a third. Open SELECT + Left. Reorder entries, remove one and undo it with Y. Play a track, stop partway through and restart the player. A should reopen the selected queue entry paused at the last stop.
2. Open the album shelf twice. Compare cached counts after changing one file. Cancel a refresh and confirm that the previous index survives.
3. Play sample 01. In the music list open L + Y, then START. Stop at a chapter boundary. Check a named bookmark and make a short voice note. Listen to it again after restarting. Verify that a cancelled recording leaves no new WAV.
4. Try R + SELECT during playback. Check LRC scrolling and all three spectrum styles, then START to blank the screens. Test volume and unlock after a lid cycle.
5. From Gloam run `Moon tests/Play playlist.argv`. Inspect files 43–47 with SELECT + B. The inspector reads headers and cannot guarantee continuous playback.
6. Save a report after files 29 and 46. Compare packet loading, Opus decoding and total stream update peaks separately. Include audible interruptions and the longest observed drift.

### Live queue and library refresh

- While a music track plays, use R + A to skip ahead in the running order, then R + B from the music list to append a track. Let the current song finish. Verify the expected track starts. Reopen Up Next with L + SELECT and check the selected occurrence of any duplicate.
- Move or remove a future track. Pause and save with Y. After restarting, check the order, the paused position and the original files.
- Compare same-title albums by different artists, compilations with one album artist and releases with different years. Check that another scan reuses the cached entries.
- Run mono and stereo Opus separately from WebM. Note audible problems and save a report after each test. Late-update counters do not directly count audible gaps.

### DPG4 motion and control stability

Play **48 Motion 15** and **49 Motion 24** with the same skin, card and volume. Each runs for 24 seconds with stereo MP2. Try one run without touching the controls. Watch the button strip and timer at each second boundary. The grip should advance without clearing the buttons. Check the same controls while paused, after seeking forward and backward, and after returning to the browser.

Compare dropped pictures and peak lag in Playback checks. The 24 fps file is a stress test, especially on an original DS. Record which console and storage device you used. A skipped picture and an audible dropout are different observations.
