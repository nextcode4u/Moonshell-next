"""Generate one silent pattern in each tracker format. No samples or notes."""
from pathlib import Path
from struct import pack_into as put

mod = bytearray(1084 + 1024)
mod[950] = 1
mod[1080:1084] = b'M.K.'
Path('blank.mod').write_bytes(mod)

xm = bytearray(345)
put('<17s20sB20sHI8H', xm, 0, b'Extended Module: ', b'Silent', 26, b'Test',
    0x0104, 276, 1, 0, 4, 1, 0, 1, 6, 125)
put('<IBHH', xm, 336, 9, 0, 64, 0)
Path('blank.xm').write_bytes(xm)

s3m = bytearray(192)
put('<BB2x6H4s6B', s3m, 28, 26, 16, 2, 0, 1, 0, 0x1320, 1, b'SCRM', 64, 6, 125, 176, 0, 0)
s3m[64:96] = bytes([0, 1, 8, 9] + [255]*28)
put('<BBH', s3m, 96, 0, 255, 7)
put('<H', s3m, 112, 66)
Path('blank.s3m').write_bytes(s3m)

it = bytearray(208)
put('<4s', it, 0, b'IMPM')
put('<8H6B', it, 32, 2, 0, 0, 1, 0x214, 0x214, 1, 0, 128, 48, 6, 125, 128, 0)
it[64:128] = bytes([32]*4 + [255]*60)
it[128:192] = bytes([64]*64)
it[193] = 255
Path('blank.it').write_bytes(it)
