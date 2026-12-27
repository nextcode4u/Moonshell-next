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
        if key.startswith((b'FL_BG_Bottom', b'FL_Single_', b'FL_Double_', b'MP3Cnt_', b'mp_',
                           b'TV_Bookmark_', b'Launch_Item_')):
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
    wall = [32768 | ((v & 0x739c) >> 2) for v in screen]
    for selected in (False, True):
        buf = wall.copy()
        for x, name in enumerate(('p1_prev', 'p2_play' if selected else 'p2_pause',
                                  'p3_next', 'p2_stop')):
            blend(buf, pack[f'MP3Cnt_{name}.tgf'], x*64, 56)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'music', selected)
        actual = actual[98304:]
        state = 'on' if selected else 'off'
        bar = pack[f'mp_seekbar_{state}.b15'][8:]
        buf = list(unpack_from('<49152H', bar + pack['mp_bg.b15'][8:]))
        for name, x, y in [('seekbargrip', 242 if selected else 0, 0), ('prev',8,48),
                           ('play' if selected else 'pause',72,48), ('next',136,48),
                           ('stop',80,112), ('volbar_'+state,208,56)]:
            blend(buf, pack[f'mp_{name}.tgf'], x, y)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'movie', selected)
        actual = actual[98304:]
        buf = wall.copy()
        for i in range(4):
            state = 'Cursor' if selected else 'Clear'
            blend(buf, pack[f'TV_Bookmark_{state}.tgf'], 0, 16+i*44)
            blend(buf, pack[f'TV_Bookmark_Slot{i}Icon.tgf'], 0, 16+i*44)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'bookmark', selected)
        actual = actual[98304:]
        buf = wall.copy()
        for i in range(4):
            state = 'SelectBG' if selected else 'ClearBG'
            blend(buf, pack[f'Launch_Item_{state}.tgf'], 12, 24+i*34)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'apps', selected)
        actual = actual[98304:]
    assert not actual
print('PASS folder, music, movie, bookmark and launcher pixels for', len(sys.argv)-2, 'skins')
