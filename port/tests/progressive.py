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
out += segment(194, pack('>BHHB', 8, h, w, 3) + bytes([1,17,0,2,17,0,3,17,0]))
out += segment(196, bytes([0,0,0,0,12]) + bytes(12) + bytes(range(12)))
out += segment(218, bytes([3,1,0,2,0,3,0,0,0,0]))
prev = [128]*3
dc = []
for row in range(h//8):
    for color in ([76,85,255], [29,255,107]):
        dc.extend(bits((a-b)*8) for a,b in zip(color,prev))
        dc.append(bits(0)*3*(w//16-1))
        prev = color
out += entropy(''.join(dc))
out += segment(196, bytes([16,1]) + bytes(16))
for c in range(3):
    out += segment(218, bytes([1,c+1,0,1,63,0]))
    out += entropy('0'*(w*h//64))
Path(sys.argv[1]).write_bytes(out + b'\xff\xd9')
