"""Convert the pinned Fusion Pixel 8px archive into an optional reader fallback."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
from zipfile import ZipFile

DIGEST = "f4eb1511153c43019883bd4402457e52ba8ef2062a1445ad9d7cf8ab0e6c5dd3"


def build(path):
    if sha256(path.read_bytes()).hexdigest() != DIGEST:
        raise ValueError("Expected the Fusion Pixel 8px monospaced 2026.11.10 BDF archive")
    glyphs = {}
    with ZipFile(path) as archive:
        for region in ('ja', 'zh_hant', 'zh_hans', 'ko', 'latin'):
            data = archive.read(f'fusion-pixel-8px-monospaced-{region}.bdf').decode()
            for char in data.split('STARTCHAR ')[1:]:
                code = int(re.search(r'\nENCODING (\d+)', char)[1])
                if code > 65535 or code in glyphs:
                    continue
                w, h, x, y = map(int, re.search(r'\nBBX (\d+) (\d+) (-?\d+) (-?\d+)', char).groups())
                if w > 8 or h > 8 or (not w and code not in (32, 160, 12288)):
                    continue
                width = int(re.search(r'\nDWIDTH (\d+)', char)[1])
                if not 1 <= width <= 8:
                    continue
                rows = bytearray(8)
                for i, line in enumerate(char.split('BITMAP\n')[1].split('ENDCHAR')[0].split()):
                    row = 7 - h - y + i
                    if 0 <= row < 8:
                        bits = int(f'{int(line, 16):08b}'[::-1], 2)
                        rows[row] = (bits << max(x, 0)) >> max(-x, 0) & 255
                glyphs[code] = (width, rows)
    widths = bytearray(65536)
    pixels = bytearray()
    for code, (width, rows) in sorted(glyphs.items()):
        widths[code] = width
        pixels.extend(rows)
    return b'MSFONT01' + widths + pixels


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = build(args.archive)
    with args.output.open('xb') as out:
        out.write(data)
    print((len(data) - 65544) // 8, "reader glyphs")
