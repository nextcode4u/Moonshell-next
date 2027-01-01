"""Check test-kit contents, provenance files and checksums without extraction."""
import argparse
from hashlib import sha256
from io import BytesIO
from pathlib import Path, PurePosixPath
from struct import unpack_from
from zipfile import ZipFile
from codepages import table

PROGRAMS = {"moonshell-next.nds", "moonshell-alarm.nds", "moonshell-probe.nds",
            "moonshell-recorder.nds"}
NOTICES = {"Xvid.txt", "libvpx.txt", "libvpx-patents.txt", "h264bsd.md", "Apache-2.0.txt", "WavPack.txt", "GPL-3.txt", "GPL-2.txt", "LGPL-2.1.txt", "ARM7.txt", "Maxmod.txt",
           "bootstub.txt", "nds-bootloader.txt", "Tremor.txt", "TinySoundFont.txt",
           "TinyMidiLoader.txt", "stb.txt", "libxmp.txt", "FAAD2.txt", "FAAD2-notice.txt",
           "WMA.md", "Opus.txt", "dr_flac.txt", "True-Audio.txt", "LICENSE.FatFs", "minimp4.txt",
           "interface-fonts/OFL.txt", "interface-fonts/DejaVu.txt"}


def inventory(z):
    names = set()
    folded = set()
    for entry in z.infolist():
        if entry.is_dir():
            continue
        name = entry.filename
        path = PurePosixPath(name)
        if (path.is_absolute() or ".." in path.parts or ":" in name or "\\" in name
                or name != str(path) or name.casefold() in folded):
            raise ValueError(f"Invalid or duplicate path {name}")
        names.add(name)
        folded.add(name.casefold())
    return names


def check_player(data):
    """DS and DSi entry points must both be present in the one-file update."""
    if len(data) < 0x200 or data[0x12] != 2:
        raise ValueError("Expected a DS and DSi enhanced player")
    for name, header in (("ARM9", 0x20), ("ARM7", 0x30), ("ARM9i", 0x1c0), ("ARM7i", 0x1d0)):
        start, _, _, size = unpack_from("<4I", data, header)
        if start < 0x200 or not size or start + size > len(data):
            raise ValueError(f"Missing or truncated {name} section")


def verify(path):
    with ZipFile(path) as kit:
        names = inventory(kit)
        required = {"licenses/" + n for n in NOTICES}
        for number in (1252, 437, 850, 932, 933, 936, 949, 950):
            name = f"moonshell-next/unicode/cp{number}.tbl"
            if name not in names or kit.read(name) != table(number):
                raise ValueError(f"Missing or mismatched character map {name}")
            required.add(name)
        pattern = "moonshell-next/chk16bit.bin"
        if pattern not in names or kit.read(pattern) != bytes(v for i in range(256) for v in (i, 255-i)):
            raise ValueError("Incorrect storage check fixture")
        required.add(pattern)
        font = "moonshell-next/reader.fnt"
        if font in names:
            expected_font = "c7b35e4e9141400ed65d638b8a07c5e06ab921d1094ff7281a1eeb4f087291d2"
            if sha256(kit.read(font)).hexdigest() != expected_font:
                raise ValueError("Unexpected fallback font")
            required.add(font)
        required.update({"PLAYER.md", "TESTING.md", "ROADMAP.md", "HARDWARE.md",
                         "commit.txt", "player-source.zip", "SHA256SUMS"})
        if required - names:
            raise ValueError(f"Missing files {sorted(required - names)}")
        if any(not kit.getinfo(n).file_size for n in required):
            raise ValueError("Empty notice or metadata")
        programs = {n for n in names if n.lower().endswith(".nds")}
        if programs != {"apps/Moonshell-next/" + n for n in PROGRAMS}:
            raise ValueError("Unexpected program list")
        check_player(kit.read("apps/Moonshell-next/moonshell-next.nds"))
        for name in names - required - programs:
            if not name.startswith(("licenses/", "Moon tests/")) and name != "apps/Moonshell-next/Channel check.argv":
                raise ValueError(f"Unexpected extra {name}")
        expected = names - {"SHA256SUMS"}
        for line in kit.read("SHA256SUMS").decode().splitlines():
            digest, name = line.split("  ", 1)
            name = name.removeprefix("./")
            if name not in expected or sha256(kit.read(name)).hexdigest() != digest:
                raise ValueError(f"Invalid checksum {name}")
            expected.remove(name)
        if expected:
            raise ValueError(f"Missing checksums for {sorted(expected)}")
        with ZipFile(BytesIO(kit.read("player-source.zip"))) as source:
            files = inventory(source)
            for suffix in ("scripts/codepages.py", "port/Makefile", "port/source/main.c", "port/source/loader.s",
                           "port/tools/build_homebrew_loader.py", "port/third_party/nds-bootloader/source/boot.c",
                           "port/source/label_tiles.inc", "port/tests/run.sh"):
                if "Moonshell-next/" + suffix not in files:
                    raise ValueError(f"Missing player source {suffix}")
            for name in files:
                if name.lower().endswith((".elf", ".nds", ".o", ".skn", ".sf2", ".rom", ".img")):
                    raise ValueError(f"Unexpected source artifact {name}")
    print(f"Verified {len(programs)} programs, {len(NOTICES)} required notices and {len(names)-1} checksums")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kit", type=Path)
    verify(parser.parse_args().kit)
