"""Silent stream fixtures. No game or soundtrack data."""
from pathlib import Path
import gzip
import struct

def chunk(tag, data):
    return struct.pack("<I", len(data)) + tag + data

info = struct.pack("<HHHBBBB", 32768, 32768, 32768, 0, 0, 1, 0)
Path("A.nsfe").write_bytes(b"NSFE" + chunk(b"INFO", info) + chunk(b"DATA", b"\x60"*16) + chunk(b"NEND", b""))
vgm = bytearray(b"Vgm " + bytes(60) + b"\x62"*600 + b"\x66")
struct.pack_into("<III",vgm,4,len(vgm)-4,0x110,3579545)
Path("B.vgm").write_bytes(vgm)
Path("C.vgz").write_bytes(gzip.compress(vgm))
Path("D.gym").write_bytes(b"GYMX" + bytes(424+600))
