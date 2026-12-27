"""Compare complete classic folder rows against an independent SKN/TGF reader."""
from pathlib import Path
from struct import unpack_from
import subprocess
import sys
import zlib


def assets(path):
    data = Path(path).read_bytes()
    table = {}
    for i in range(unpack_from('<I', data, 44)[0]):
        name, _, size, pos = unpack_from('<4I', data, 52 + 16*i)
        name += 52
        key = data[name+1:name+1+data[name]]
        if key.startswith((b'FL_BG_Bottom', b'FL_Single_', b'FL_Double_')):
            table[key.decode()] = zlib.decompress(data[pos:pos+size])
    return table


def blend(buf, layer, x, y):
    width, height = unpack_from('<HH', layer)
    pos = 4
    for row in range(height):
        left = width
        while left:
            alpha, count = layer[pos:pos+2]
            pos += 2
            assert 0 < count <= left
            start = (row+y)*256 + x + width-left
            left -= count
            if alpha == 31:
                continue
            for i in range(start, start+count):
                fg, = unpack_from('<H', layer, pos)
                pos += 2
                buf[i] = 32768 + sum(min(31, ((fg >> s) & 31) +
                                     ((buf[i] >> s) & 31)*alpha//32) << s for s in (0,5,10))


for path in sys.argv[2:]:
    pack = assets(path)
    screen = unpack_from('<49152H', pack['FL_BG_Bottom.b15'], 8)
    actual = subprocess.check_output([sys.argv[1], path])
    for style, height, rows in [('Single', 18, 9), ('Double', 34, 5)]:
        for state in ('Clear', 'Select'):
            buf = list(screen[-256*height*rows:])
            for r in range(rows):
                blend(buf, pack[f'FL_{style}_ItemBG_{state}.tgf'], 0, r*height)
                blend(buf, pack[f'FL_{style}_Icon_Folder.tgf'], 4, r*height+1)
            assert tuple(buf) == unpack_from(f'<{len(buf)}H', actual), (path, style, state)
            actual = actual[len(buf)*2:]
    assert not actual
print('PASS complete folder row pixels in both sizes and states for', len(sys.argv)-2, 'skins')
