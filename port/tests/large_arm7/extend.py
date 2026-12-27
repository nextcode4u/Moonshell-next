"""Extend only this test program's ARM7 load section, preserving all other offsets."""
import os
from pathlib import Path
import struct
import subprocess

sdk = Path(os.environ.get("BLOCKSDS", "/opt/blocksds/core"))
rom = bytearray(Path("large-arm7.nds").read_bytes())
at, entry, dest, length = struct.unpack_from("<4I", rom, 48)
if dest != 0x02380000 or length > 131072 or at + length > len(rom):
    raise ValueError("Unexpected ARM7 layout")
payload = rom[at:at+length].ljust(131072, b"\0")
payload.extend(bytes((i * 17 + 53) & 255 for i in range(65536)))
rom.extend(bytes(-len(rom) % 512))
struct.pack_into("<4I", rom, 48, len(rom), entry, dest, len(payload))
rom.extend(payload)
rom[20] = max(0, (len(rom) - 1).bit_length() - 17)
struct.pack_into("<I", rom, 128, len(rom))
if rom[18] & 2:
    struct.pack_into("<I", rom, 0x210, len(rom))
output = Path("arm7-tail.nds")
output.write_bytes(rom)
subprocess.run([sdk / "tools/ndstool/ndstool", "-fh", output], check=True)
