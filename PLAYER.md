# Player guide

## Install or update

Copy `apps/Moonshell-next` from the test kit to the same place on your SD card. Launch `moonshell-next.nds`. No extra files are required for basic playback.

To update, back up the two NDS files and replace them. To roll back, restore those copies. Keep `/moonshell-next/` for your preferences and bookmarks. The player does not replace your launcher or an existing MoonShell installation.

## Browse

- Move with Up/Down and change pages with Left/Right or L/R. A opens your selection and B goes up a folder.
- Drag to scroll. Tap an item to select it and tap it again to open it.
- X toggles hidden files. Y toggles system files. START exits to the environment provided by your launcher.
- Press SELECT for **Options**. Use Up/Down to choose a setting and A or Left/Right to change it. Press SELECT again to save, or B to cancel.

Options include language, cover art, folder playback and file filters. The language picker covers common controls in English, Spanish, French, German, Italian, Portuguese and Dutch. Some notices and companion screens remain in English.

## Music and video

| Button | Action |
|---|---|
| A / B | Pause or resume / stop |
| Left / Right | Seek about five seconds |
| Up / Down | Adjust volume |
| L / R | Previous or next track |
| X | Toggle folder playback for music |
| Y | Browse audio in this folder while the current track plays |
| SELECT | Cycle the playback timer through 5, 15, 30, 60, 90 minutes and off |

Tap the playback bar to seek. In the track list, `*` marks the playing file. Press A to switch tracks or B to return to the controls. The timer stops playback and returns to the browser. It never powers off the console.

Try WAV, MP2, MP3, Ogg Vorbis, FLAC and DPG with MP2 sound. MPEG seeking and duration are approximate. Mono and stereo sample rates from 8 to 48 kHz are supported. Rates above 32,768 Hz are halved for output.

MP3 titles, artists and small pictures are read from ID3v2.3 or v2.4 tags. Folder pictures can use `jacket.bmp`, `cover.jpg` or `cover.png`.

**MIDI** needs a user-supplied `/moonshell-next/bank.sf2`. Try a small SoundFont up to 768 KiB on DS or 4 MiB on DSi. Seeking skips notes already in progress.

**Game music** uses the inherited AY, GBS, HES, KSS, NSF and SAP decoders. L/R changes tracks within a file first. Each track runs for up to three minutes. MIDI and NSF have only had silent tests.

## Pictures and skins

Open a JPEG, PNG, BMP or still GIF. Press A to switch between fit and original size. Use the D-pad to pan.

Open a compatible `.skn` to try its backgrounds, row graphics and icons. Tap Single or Double in the header to change row size. Press SELECT twice to save. The fallback skin paths are `/moonshell-next/default.skn`, `/fishell2/skins/default.skn` and `/moonshl2/internal/default.skn`.

## Text and bookmarks

Open a TXT, MD or LOG file. Left/Right turns pages. X switches between UTF-8, UTF-16 LE, UTF-16 BE and Latin-1 and returns to page one.

For multilingual filenames and text, supply matching MoonShell `font12.glf` and `font12.glw` files in `/moonshell-next/`. The reader also checks existing Japanese font folders in MoonShell and FishShell. Unsupported characters appear as question marks.

Press Y to bookmark a page. Reopen the same file and press SELECT to load the bookmark. Use the same font layout. The limit is 512 pages per document.

Press A to edit a copy of an ASCII file up to 128 KiB. Type on the touch keyboard and move with the D-pad. L/R jumps to the beginning or end. START writes a numbered copy in the same folder with LF line endings. B cancels.

## Voice recorder

Open `moonshell-recorder.nds`. Press A to record up to 30 seconds, A to stop, then A to save or B to discard. Clips go in `/Recordings` as numbered WAV files. START exits while idle.

## Launcher shortcuts

Pass the media path as the first argument. A Gloam shortcut can contain this line.

```text
"sd:/apps/Moonshell-next/moonshell-next.nds" "sd:/Music/My File.wav"
```

You can also pass the path to an `extlink.dat` file containing an EXT0 record. Standalone startup ignores old records.
