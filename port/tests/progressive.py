"""Create an original 3072x1536 solid red/blue progressive JPEG, no EXIF preview."""
from pathlib import Path
import sys
from struct import pack


def segment(marker, body):
    return b'\xff' + bytes([marker]) + pack('>H', len(body) + 2) + body


def bits(n):
    size = abs(n).bit_length()
    value = n if n >= 0 else (1 << size) - 1 + n
    return format(size, '04b') + (format(value, f'0{size}b') if size else '')


def entropy(stream):
    stream += '1' * (-len(stream) % 8)
    return int(stream, 2).to_bytes(len(stream) // 8, 'big').replace(b'\xff', b'\xff\0')


w, h = 3072, 1536
out = b'\xff\xd8' + segment(219, bytes([0]) + bytes([1]) * 64)
mode = sys.argv[2] if len(sys.argv) > 2 else 'normal'
colors = ([76,85,255], [29,255,107])
sampling = [17,17,17]
if mode == 'cmyk':
    out += segment(238, b'Adobe' + pack('>HHHB',100,0,0,0))
    colors = ([255,0,0,255], [0,0,255,255])
    sampling.append(17)
elif mode == 'split':
    sampling[0] = 34
n = len(sampling)
out += segment(194, pack('>BHHB', 8, h, w, n) +
               b''.join(bytes([c+1,s,0]) for c,s in enumerate(sampling)))
out += segment(196, bytes([0,0,0,0,12]) + bytes(12) + bytes(range(12)))
if mode == 'split':
    # Reverse component order and reset the predictor at each row.
    for c in reversed(range(n)):
        cols, rows = (w//16,h//16) if c else (w//8,h//8)
        out += segment(221, pack('>H',cols))
        out += segment(218, bytes([1,c+1,0,0,0,0]))
        left, right = (color[c] for color in colors)
        fill = bits(0)*(cols//2-1)
        row = entropy(bits((left-128)*8)+fill+bits((right-left)*8)+fill)
        out += row + b''.join(bytes([255,208+i%8])+row for i in range(rows-1))
    out += segment(221, pack('>H',0))
else:
    out += segment(218, bytes([n])+b''.join(bytes([c+1,0]) for c in range(n))+bytes(3))
    prev = [128]*n
    dc = []
    for row in range(h//8):
        for color in colors:
            dc.extend(bits((a-b)*8) for a,b in zip(color,prev))
            dc.append(bits(0)*n*(w//16-1))
            prev = color
    out += entropy(''.join(dc))
out += segment(196, bytes([16,1]) + bytes(16))
for c in range(n):
    out += segment(218, bytes([1,c+1,0,1,63,0]))
    out += entropy('0'*(w*h//(256 if mode == 'split' and c else 64)))
Path(sys.argv[1]).write_bytes(out + b'\xff\xd9')
