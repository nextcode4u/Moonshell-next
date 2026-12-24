# Player guide

## Try the player

Build with [BlocksDS](https://blocksds.skylyrac.net/docs/) 2.1.0 and run `make -C port -j4` in the repository root. Copy `port/moonshell-next.nds` to your card and launch it from a homebrew menu. Leave your current player installed during testing.

| Activity | Controls |
|---|---|
| Browse | Up/Down to move, Left/Right or L/R to page, A to open, B to go back. Drag to scroll. Tap a row to select it and tap again to open. |
| Music | A pauses or resumes, Left/Right seeks about five seconds, Up/Down adjusts volume, L/R changes tracks, X toggles folder playback. |
| DPG video | A pauses or resumes, Left/Right seeks five seconds, Up/Down adjusts movie volume. |
| Pictures and text | A toggles image zoom, D-pad pans, Left/Right turns text pages. |
| Settings | In the browser X toggles hidden files and Y toggles system files. SELECT saves these choices, the two volumes and folder playback to `/moonshell-next/settings.ini`. |
| Exit | B closes media and keeps your selection. START exits the application. The launcher determines where you land. |

Tap the playback bar to seek. The buttons underneath control playback, track changes and volume.

Try PCM WAV, MP2, MP3, Ogg Vorbis, FLAC, DPG with MP2 audio, JPEG, PNG, BMP, still GIF or plain text. Audio supports one or two channels from 8 to 48 kHz. Above 32,768 Hz the output rate is halved. MPEG seeking and duration are approximate.

MP3 artwork uses a small ID3v2.3 or v2.4 picture. Folder covers can use `jacket.bmp`, `cover.jpg` or `cover.png`. To try a skin, open a compatible `.skn` file. Supported skins supply backgrounds, row graphics and file icons. Tap Single or Double in the browser header to switch row sizes. To use them on startup, copy the skin to `/moonshell-next/default.skn`. The player also checks `/fishell2/skins/default.skn` and `/moonshl2/internal/default.skn`.

Game music uses the inherited AY, GBS, HES, KSS, NSF and SAP decoders. L/R changes tracks within a file first. Tracks have a three-minute limit. Only a silent two-track NSF has been exercised in emulation.

### Reading text

The reader recognizes UTF-8 and byte-order marks for UTF-16. Press X to cycle through UTF-8, UTF-16 LE, UTF-16 BE and Latin-1. Changing encoding returns to page one.

For non-ASCII characters, put a matching MoonShell `font12.glf` and `font12.glw` pair in `/moonshell-next/`. The reader also checks the existing Japanese font folders in MoonShell and FishShell. Missing characters appear as question marks.

Press Y in the text reader to save your page. Reopen the same file and press SELECT to return to the saved page. Bookmarks live under `/moonshell-next/bookmarks/` and require the same font layout. The reader supports up to 512 pages per document.

Press A to edit an ASCII text file up to 128 KiB. Type on the touch keyboard and move with the D-pad. L/R jumps to the beginning or end. START writes a new numbered copy in the same folder. B cancels. Edited copies use LF line endings.

### MIDI

For experimental MIDI playback, supply a small SoundFont at `/moonshell-next/bank.sf2`. The limits are 768 KiB on DS and 4 MiB on DSi. The player uses mono output with up to six voices on DS or twelve on DSi. Seeking restores controls and skips notes already in progress.

### Voice recorder

Build with `make -C port RECORDER=1` and open `moonshell-recorder.nds`. Press A to record up to 30 seconds, A to stop, then A to save or B to discard. Clips go in `/Recordings` as numbered mono WAV files. Press START while idle to exit.
