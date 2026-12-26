# Interface tiles

The first eight language IDs retain their original order. Arabic, Russian, Japanese, fixed Japanese, Simplified Chinese, Korean and Traditional Chinese follow. Their UTF-8 source is in extra.txt. The Japanese variants currently use the same fixed-width control font. These are new translations for Next controls, independent of the Stable message files.

Normal builds use port/source/label_tiles.inc. To rebuild after editing the text, run the following with Pillow and RAQM support.

```sh
python3 port/tools/label_tiles.py /path/to/fusion-pixel-font-8px-monospaced-bdf-v2026.11.10.zip /path/to/DejaVuSans.ttf
```

The CJK tiles use [Fusion Pixel Font](https://github.com/TakWolf/fusion-pixel-font/releases/tag/2026.11.10). Russian glyphs and joined Arabic runs use DejaVu Sans. See licenses for their original notices. Controls stay in the same positions for each language. Arabic text is shaped per label. Mixed-direction screen layout and the companion programs still need review.
