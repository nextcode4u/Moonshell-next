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
                           b'TV_Bookmark_', b'Launch_Item_', b'FLCLK_', b'LongTap_',
                           b'SB_', b'iv_OverlayBG.b15', b'iv_prgbar_', b'Setup_BG_', b'MemoEdit_', b'Custom_', b'SysMenu_', b'SCN_', b'SCD_', b'SCE_', b'FL_BG_Top', b'cmps_', b'ErrorDialogBG')):
            table[key.decode()] = zlib.decompress(data[pos:pos+size])
    return table


def blend(buf, layer, x, y, first=0, stop=None):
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
                if row < first or (stop is not None and row >= stop):
                    continue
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
                blend(buf, pack[f'FL_{style}_Icon_Folder.tgf'], 2, r*height+1)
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
    buf = [32768 | ((v & 0x739c) >> 2) for v in unpack_from('<49152H', pack['FL_BG_Top.b15'], 8)]
    blend(buf, pack['ErrorDialogBG.tgf'], 2, 110)
    assert tuple(buf) == unpack_from('<49152H', actual), (path, 'error panel')
    actual = actual[98304:]
    for pressed in (-1, 0, 1):
        buf = wall.copy()
        for x, button, state in [(4, 'Ok', 1), (132, 'Cancel', -1)]:
            for y in range(144, 184):
                at = y * 256 + x
                buf[at:at+120] = [0xc210] * 120
                if 144 < y < 183:
                    buf[at+1:at+119] = [0xa526 if pressed == state else 0x94a5] * 118
            blend(buf, pack[f'cmps_{button}.tgf'], x+5, 156)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'confirm', pressed)
        actual = actual[98304:]
    preview = pack.get('TV_Bookmark_PreviewBG.b15', pack.get('TV_PageBG.b15', pack['FL_BG_Top.b15']))
    expected = tuple(32768 | ((v & 0x739c) >> 2) for v in unpack_from('<49152H', preview, 8))
    assert expected == unpack_from('<49152H', actual), (path, 'bookmark preview')
    actual = actual[98304:]
    top = [32768 | ((v & 0x739c) >> 2)
           for v in unpack_from('<49152H', pack['FL_BG_Top.b15'], 8)]
    buf = top.copy()
    blend(buf, pack['FLCLK_BG.tgf'], 172, 88)
    for text, x, y in [('2026/12/28', 179, 93), ('23:59', 196, 105)]:
        for c in text:
            glyph = '0123456789:/APM'.index(c)
            pad = {':': 2, '/': 1}.get(c, 0)
            blend(buf, pack['FLCLK_digits.tgf'], x-pad, y-10*glyph, 10*glyph, 10*glyph+10)
            x += 7 - 2*pad
    assert tuple(buf) == unpack_from('<49152H', actual), (path, 'file clock')
    assert tuple(top) == unpack_from('<49152H', actual,98304), (path, 'clock restore')
    actual = actual[196608:]
    buf = wall.copy()
    for i in range(8):
        blend(buf, pack[f'LongTap_f{i}.tgf'], i*32, 128)
    for i in range(12):
        x, y = 4+i//6*128, 22+i%6*16
        for j in range(y,y+12):
            buf[j*256+x:j*256+x+12] = [0x94a5]*12
        blend(buf, pack['cmps_RadioOn.tgf' if i==3 else 'cmps_RadioOff.tgf'], x, y)
    assert tuple(buf) == unpack_from('<49152H',actual), (path,'long press and radios')
    actual = actual[98304:]
    for icon in ('repeat', 'allrep', 'shuffle', None):
        buf = wall.copy()
        if icon:
            blend(buf, pack[f'MP3Cnt_p4_{icon}.tgf'], 96, 96)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'order', icon)
        actual = actual[98304:]
    for period in ('AM', 'PM'):
        buf = top.copy()
        blend(buf, pack['FLCLK_BG.tgf'], 172, 88)
        for text, x, y in [('2026/12/28', 179, 93), ('12:05'+period, 189, 105)]:
            for c in text:
                glyph = '0123456789:/APM'.index(c)
                pad = {':': 2, '/': 1}.get(c, 0)
                blend(buf, pack['FLCLK_digits.tgf'], x-pad, y-10*glyph, 10*glyph, 10*glyph+10)
                x += 7 - 2*pad
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'browser', period)
        actual = actual[98304:]
        for style, bg in zip(('SCN', 'SCD', 'SCE'),
                             (unpack_from('<49152H', pack['SCN_BG.b15'], 8), top, wall)):
            buf = list(bg)
            buf[80*256:112*256] = unpack_from('<8192H', pack[style+'_BG.b15'], 8+80*512)
            strip = pack[style+'_Font24.tgf']
            width, = unpack_from('<H', strip)
            for i, c in enumerate('12:05'+period):
                first = '0123456789:/APM'.index(c)*24
                blend(buf, strip, (256-7*width)//2+i*width, 84-first, first, first+24)
            assert tuple(buf) == unpack_from('<49152H', actual), (path, style, period)
            actual = actual[98304:]
    for style, h in [('Single',18), ('Double',34)]:
        buf = [p | 32768 for p in screen]
        for y in range(-8,192,h):
            state = 'Select' if y == h-8 else 'Clear'
            blend(buf, pack[f'FL_{style}_ItemBG_{state}.tgf'], 0, y, max(0,-y), 192-y)
            blend(buf, pack[f'FL_{style}_Icon_Folder.tgf'], 2, y+1, max(0,-y-1), 191-y)
        assert tuple(buf) == unpack_from('<49152H',actual), (path,style,'clipped')
        actual = actual[98304:]
    buf = [p | 32768 for p in unpack_from('<49152H', pack['FL_BG_Top.b15'], 8)]
    blend(buf, pack['FLCLK_BG.tgf'], 172, 8)
    for text, x, y in [('2026/12/28',179,13), ('PM10:52:07',181,25)]:
        for c in text:
            glyph = '0123456789:/APM'.index(c)
            pad = {':': 2, '/': 1}.get(c, 0)
            blend(buf, pack['FLCLK_digits.tgf'], x-pad, y-10*glyph, 10*glyph, 10*glyph+10)
            x += 7 - 2*pad
    assert tuple(buf) == unpack_from('<49152H',actual), (path,'classic clock')
    actual = actual[98304:]
    buf = [p | 32768 for p in screen]
    blend(buf, pack['SysMenu_BG.tgf'], 0, 0)
    blend(buf, pack['SysMenu_SelectBar.tgf'], 48, 84)
    assert tuple(buf) == unpack_from('<49152H',actual), (path,'system menu')
    actual = actual[98304:]
    for panel in ('Setup_BG_Top', 'Setup_BG_Bottom', 'Custom_TopMsg', 'Custom_BG', 'MemoEdit_BGBottom', 'MemoEdit_BGTop'):
        buf = [p | 32768 for p in unpack_from('<49152H', pack[panel+'.b15'], 8)]
        assert tuple(buf) == unpack_from('<49152H', actual), (path, panel)
        actual = actual[98304:]
    blend(buf, pack['MemoEdit_FileInfoBG.tgf'], 0, 160)
    assert tuple(buf) == unpack_from('<49152H',actual), (path, 'memo status panel')
    actual = actual[98304:]
    on, off = [unpack_from('<4096H', pack['iv_prgbar_'+state+'.b15'], 8) for state in ('on', 'off')]
    for x in range(0, 301, 75):
        expected = tuple((on if i % 256 < x else off)[i] for i in range(4096))
        assert expected == unpack_from('<4096H', actual), (path, 'wallpaper progress', x)
        actual = actual[8192:]
    overlay = [0 if (v & 32767) == 0x03e0 else v | 32768
               for v in unpack_from('<49152H', pack['iv_OverlayBG.b15'], 8)]
    assert tuple(overlay) == unpack_from('<49152H', actual), (path, 'image overlay')
    actual = actual[98304:]
    for step in range(4):
        buf = [p | 32768 for p in screen]
        for y in range(192):
            for x in range(242, 256):
                idx = y*256+x
                buf[idx] = 32768 + sum((7 + (v >> 1) + (v >> 2)) << shift
                                       for shift in (0,5,10) for v in [(buf[idx] >> shift) & 31])
        blend(buf, pack['SB_UpBtn_Normal.tgf'], 242, 0)
        blend(buf, pack['SB_DownBtn_Normal.tgf'], 242, 178)
        top = 14 + step*72*164//408
        height = 192*164//408
        state = 'Press' if step == 3 else 'Normal'
        blend(buf, pack[f'SB_GripTop_{state}.tgf'], 242, top)
        for y in range(top+4, top+height-4):
            blend(buf, pack[f'SB_GripBG_{state}.tgf'], 242, y)
        blend(buf, pack[f'SB_GripBottom_{state}.tgf'], 242, top+height-4)
        assert tuple(buf) == unpack_from('<49152H', actual), (path, 'scrollbar', step)
        actual = actual[98304:]
    assert not actual
print('PASS folder, music, movie, bookmark, launcher, clock, long-press, error, confirmation, radio, full-height list, setup, settings, memo, image overlay and system menu pixels for', len(sys.argv)-2, 'skins')
