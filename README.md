# Moonshell-next

An experimental Nintendo DS and DSi media player built with BlocksDS. Based on [FishShell2](https://github.com/ipwndev/fishshell2), a descendant of Moonlight’s MoonShell 2.00 Beta 5.

**Local test build.** The player has a new browser and uses the inherited MPEG and Vorbis decoders. Full MoonShell 2.10 compatibility is still in progress. No original installation is required.

## Try the player

Build with [BlocksDS](https://blocksds.skylyrac.net/docs/) 2.1.0 and run `make -C port -j4` in the repository root. Copy `port/moonshell-next.nds` to your card and launch it from a homebrew menu. Leave your current player installed during testing.

| Activity | Controls |
|---|---|
| Browse | Up/Down to move, Left/Right or L/R to page, A to open, B to go back. Tap a row to select it and tap again to open. |
| Music | A pauses or resumes, Left/Right seeks about five seconds, Up/Down adjusts volume, L/R changes tracks, X toggles folder playback. |
| DPG video | A pauses or resumes, Up/Down adjusts movie volume. |
| Pictures and text | A toggles image zoom, D-pad pans, Left/Right turns text pages. |
| Settings | In the browser X toggles hidden files and Y toggles system files. SELECT saves these choices, the two volumes and folder playback to `/moonshell-next/settings.ini`. |
| Exit | B closes media and keeps your selection. START exits the application. The launcher determines where you land. |

Try PCM WAV, MP2, MP3, Ogg Vorbis, FLAC, DPG with MP2 audio, JPEG, PNG, BMP, still GIF or plain text. Audio supports one or two channels from 8 to 48 kHz. Above 32,768 Hz the output rate is halved. MPEG seeking and duration are approximate.

MP3 artwork uses a small ID3v2.3 or v2.4 picture. Folder covers can use `jacket.bmp`, `cover.jpg` or `cover.png`. To try a skin, open a compatible `.skn` file. Only browser backgrounds are imported. To use them on startup, copy the skin to `/moonshell-next/default.skn`. The player also checks `/fishell2/skins/default.skn` and `/moonshl2/internal/default.skn`.

## Development

- [Roadmap and feature comparison](ROADMAP.md)
- [Local build and testing](TESTING.md)
- [Dependencies and licensing](port/DEPENDENCIES.md)

Develop on `next`. The [main branch](https://github.com/nextcode4u/Moonshell-next/tree/main) preserves the upstream snapshot. Old binaries in the legacy tree are unrelated to this build.
