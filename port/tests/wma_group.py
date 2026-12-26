"""Repack the mono test stream into fixed ASF packets with grouped payloads."""
from pathlib import Path
from struct import unpack_from, pack
import sys
b=bytearray(Path(sys.argv[1]).read_bytes())
data=unpack_from('<Q',b,16)[0]
prop=b.index(bytes.fromhex('a1dcab8c'),30,data)
size=unpack_from('<I',b,prop+92)[0]
packets=unpack_from('<Q',b,data+40)[0]
for i in range(packets):
    start=data+50+i*size
    packet=b[start:start+size]
    assert packet[:3]==b'\x82\0\0'
    flags=packet[3]
    if not flags&1:
        continue
    assert packet[4]==0x5d
    header=5+[0,1,2,4][flags>>3&3]
    n=packet[header+6]&63
    pos=header+7
    group=bytearray()
    for j in range(n):
        assert packet[pos+6]==8
        width=unpack_from('<H',packet,pos+15)[0]
        assert 0<width<256
        group.append(width)
        group+=packet[pos+17:pos+17+width]
        pos+=17+width
    # One compressed payload with consecutive subpayloads and a 46 ms delta.
    body=packet[header:header+6]+bytes([1,i])+pack('<I',i*700)+bytes([1,46])+group
    pad=size-7-len(body)
    b[start:start+size]=packet[:3]+bytes([16,0x5d])+pack('<H',pad)+body+bytes(pad)
Path(sys.argv[2]).write_bytes(b)
