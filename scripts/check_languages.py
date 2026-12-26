"""Check message and font coverage without extracting the legacy package."""
import argparse
from pathlib import Path
import re
from zipfile import ZipFile


def messages(blob):
    values = {}
    for line in blob.decode("utf-8-sig").splitlines():
        key, sep, value = line.strip().partition("=")
        if sep and re.fullmatch(r"[A-Za-z0-9_]+", key) and value.strip():
            values[key] = value.strip()
    return values


def audit(files, read):
    packs = {path[-3:]: messages(read(path)) for path in sorted(files)
             if re.fullmatch(r"language/messages\.[0-9]{3}", path)}
    if "000" not in packs:
        raise ValueError("English message file is missing")
    base = packs["000"]
    for number, values in packs.items():
        missing = base.keys() - values.keys()
        font = values.get("TextFontFolderName", "")
        if font not in ("tfonteng", "tfontjpn", "tfontchn", "tfontkor"):
            raise ValueError(f"Unexpected font for {number}")
        widths = read(font + "/font12.glw")
        offsets = read(font + "/font12.glf")[:65536]
        if len(widths) != 65536 or len(offsets) != 65536:
            raise ValueError(f"Truncated font for {number}")
        chars = set("".join(values.values()))
        absent = sorted(ord(c) for c in chars if c.isprintable() and
                        (ord(c) >= 65536 or not widths[ord(c)] or not offsets[ord(c)]))
        print(number, len(values), "keys,", len(missing), "missing,", len(absent),
              "unmapped characters", font)
        if missing:
            print(" ", *sorted(missing))
        if absent:
            print(" ", *(f"U+{c:04X}" for c in absent))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1] / "filesys" / "fishell2"
    if root.is_dir():
        print("FishShell")
        audit((p.relative_to(root).as_posix() for p in (root / "language").glob("messages.*")),
              lambda name: (root / name).read_bytes())
    with ZipFile(args.archive) as archive:
        print("MoonShell")
        prefix = "moonshl2/"
        audit((n[len(prefix):] for n in archive.namelist() if n.startswith(prefix)),
              lambda name: archive.read(prefix + name))
