# DS and DSi checks

Physical results are still pending. These checks use a separate folder and leave your normal launcher in place.

## Set up once

1. Back up any previous test files. Copy the test kit’s `apps` and `Moon tests` folders to the card root.
2. Start at low volume. Open **Apps → Moonshell-next → moonshell-next.nds**, then **Moon tests**.
3. On a flashcart, open the NDS file directly. The optional `Channel check.argv` shortcut uses the DSi SD path.

## Check playback

| File | What to check |
|---|---|
| 01 Left and right | Sound should start on the left and switch sides every two seconds. Pause with A, press Right once, resume with A and stop with B. The same file should stay selected. |
| 02 Test pattern | Press A twice. Check that the original view returns without leftover pixels. |
| 03 Stereo | Check the cover and title. Listen for skips. Press Y, move through the list and press B. The track should keep playing. |
| 04 Channel sync | The cyan half should match the active speaker. Check the beginning, after seeking and near the end. Wait for the browser to return. |
| 05 Bookmark | Turn a page, press Y, reopen and press SELECT. Check that the same page returns. |
| 06 Unicode | With a compatible Japanese bitmap font, check the first line for 東京 and café. Without one, expect fallback characters. |

After a playback test, press **B** to stop, **SELECT** for Options, then **START** for Playback checks. Photograph that screen before starting another track. The longest service gap measures how long the player went between audio updates. A late gap is a warning, not proof of an audible dropout.

## Check the console

- During WAV playback, close the lid for five seconds. Reopen, wait a few seconds and try pause and resume. Repeat three times. Compare the sound with a run that did not use the lid.
- On DSi SD, open **Channel check.argv** in Gloam. Confirm the WAV starts directly and note where START returns you.
- In the recorder, use A to start, stop and save. Make two clips, then play both in the player’s `Recordings` folder. Confirm the first survived.
- For a longer check, play your own DPG for 30 minutes. Compare lip sync at the beginning and end. Try your own MIDI with a small SoundFont and a game-music file you know well.

Record the console, launcher, SD or flashcart model, file, elapsed time, what happened and whether it repeats. Do not include personal files or recordings in a public report.

To remove the test materials, remove only the `Moon tests` folder and the test shortcut you copied. Restore your previous app files if needed.
