"""Give the generated ASF packets alternating explicit 16/32-bit lengths."""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import sys

source = Path(sys.argv[1])
b = bytearray(source.read_bytes())
data = unpack_from('<Q', b, 16)[0]
prop = b.index(bytes.fromhex('a1dcab8c'), 30, data)
size = unpack_from('<I', b, prop + 92)[0]
count = unpack_from('<Q', b, data + 40)[0]
out = b[:data + 50]
for i in range(count):
    at = data + 50 + i * size
    packet = b[at:at + size]
    assert packet[:3] == b'\x82\0\0' and packet[3] < 32
    packet[3] |= 96 if i % 2 else 64
    packet[5:5] = pack('<I', size + 4) if i % 2 else pack('<H', size + 2)
    out.extend(packet)
pack_into('<II', out, prop + 92, size + 2, size + 4)
pack_into('<Q', out, prop + 40, len(out))
pack_into('<Q', out, data + 16, len(out) - data)
source.with_suffix('.variable.asf').write_bytes(out)
for length in (0, size + 1, size + 5):
    pack_into('<H', out, data + 55, length)
    source.with_suffix(f'.invalid-{length}.asf').write_bytes(out)
