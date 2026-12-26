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
