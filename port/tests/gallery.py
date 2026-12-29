"""Generate disposable preview records and padded scanlines."""
from pathlib import Path
from struct import pack
import zlib

def record(raw):
    compressed=zlib.compress(raw)
    return bytes(64)+pack('<5I',2,1,65536,len(raw),len(compressed))+compressed

a=record(pack('<HH',0x801f,0x83e0))
b=record(pack('<HHHBB',2,0x801f,0x83e0,0,1))
prefix=b'PackedImages01'.ljust(512,b'\0')
Path('sample.ipk').write_bytes(prefix+pack('<III',2,524,524+len(a))+a+b)
Path('bad.ipk').write_bytes(prefix+pack('<II',1,0xffffffff))
w,h=3072,1536
header=pack('<2sI4xIIiiHH24x',b'BM',54+w*h*3,54,40,w,h,1,24)
with open('huge.bmp','wb') as f:
    f.write(header)
    for row in range(h):
        f.write((b'\xff\0\0' if row<h//2 else b'\0\0\xff')*w)

def tile(body):
    packed = zlib.compress(body)
    return pack('<HH', len(packed), len(body)) + packed

def solid(color):
    return tile(pack('<H', color) * 4096)

# A 5 x 4 array of tiles with partial right and bottom edges.
direct = pack('<4I', 300, 220, 5, 4)
direct += b''.join(solid(0x8000 + i) for i in range(20))
custom = pack('<IIIHH', 64, 64, 1, 1, 1) + pack('<64H', *([16]*64))
dc = pack('<3H', 1024, 512, 512)*64
# One horizontal AC coefficient. The other 191 runs are empty.
custom_tile = tile(dc + bytes([1, 40]) + bytes(191))
invalid = tile(dc + bytes([64]) + bytes(191))
pages = [a+direct, b+custom+custom_tile, a+custom+invalid, a+direct[:-1], b+direct]
offset = 516 + 4 * len(pages)
table = bytearray()
for page in pages:
    table.extend(pack('<I', offset))
    offset += len(page)
Path('tiles.ipk').write_bytes(prefix+pack('<I',len(pages))+table+b''.join(pages))

# Missing previews, one padded indexed tile, and a narrow unpadded edge.
def previewless(name, index):
    body = pack('<4I', 67, 64, 2, 1)
    body += tile(pack('<3H', 2, 31, 992) + bytes([index])*4096)
    body += tile(pack('<H', 31744)*3*64)
    Path(name).write_bytes(prefix+pack('<II', 1, 520)+bytes(84)+body)

previewless('fit.ipk', 1)
previewless('bad-index.ipk', 2)

cover = zlib.compress(pack('<H', 31 << 10))
for name, length in [('cover', len(cover)), ('bad-cover', len(cover)+1)]:
    ext = pack('<4s4I', b'EXT0', 1, 1, 2, length) + cover
    Path(name+'.ipk').write_bytes(prefix + pack('<II',1,520+len(ext)) + ext + a)

# Unsupported YUV411 body with and without a thumbnail. No invented tile layout.
unknown = pack('<IIIHH', 64, 64, 1, 1, 2) + pack('<64H', *([16]*64))
broken = bytes(84) + unknown
partial = bytes(4) + a[64:] + pack('<5I', 2, 1, 0, 4, 99999)
parts = [broken, partial, broken, a + unknown] + [broken] * 4 + [a]
offset = 516 + 4 * len(parts)
table = bytearray()
for part in parts:
    table.extend(pack('<I', offset))
    offset += len(part)
Path('recover.ipk').write_bytes(prefix + pack('<I', len(parts)) + table + b''.join(parts))

# Odd dimensions and nonuniform pixels expose off-by-one errors at zoom and tile boundaries.
ramp = pack('<4I', 301, 221, 5, 4)
for ty in range(4):
    for tx in range(5):
        ramp += tile(pack('<4096H', *(((ty*64+y)*307 + tx*64+x) & 32767
                                     for y in range(64) for x in range(64))))
Path('ramp.ipk').write_bytes(prefix + pack('<II', 1, 520) + a + ramp)
