"""Compare configuration and inventory only. Never execute or extract the ZIP."""
import argparse
import hashlib
import re
from pathlib import Path
from zipfile import ZipFile

BASE = Path(__file__).resolve().parents[1] / "filesys" / "fishell2"


def settings(data):
    result = {}
    section = ""
    for line in data.decode("utf-8-sig", errors="replace").splitlines():
        line = line.strip()
        if line.startswith("[") and "]" in line:
            section = line[1:line.index("]")]
        elif re.match(r"^\w+\s*=", line):
            key, value = line.split("=", 1)
            result[f"{section}.{key.strip()}"] = value.strip()
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    path = parser.parse_args().archive
    print("SHA-256", hashlib.sha256(path.read_bytes()).hexdigest())
    with ZipFile(path) as archive:
        root = "moonshl2/"
        names = {s[len(root):] for s in archive.namelist() if s.startswith(root)}
        reference = settings(archive.read(root + "moonshl2.ini"))
        local = settings((BASE / "fishell2.ini").read_bytes())
        print("Reference-only settings", *sorted(reference.keys() - local.keys()))
        print("Fork-only settings", *sorted(local.keys() - reference.keys()))
        for key in sorted(reference.keys() & local.keys()):
            if reference[key] != local[key]:
                print(key, "fork", local[key], "reference", reference[key])
        for label, files in [("Reference", names),
                             ("Fork", {p.relative_to(BASE).as_posix()
                                       for p in BASE.rglob("*") if p.is_file()})]:
            print(label, "message files", sum(bool(re.fullmatch(
                r"language/messages\.\d+", name)) for name in files))
            for name in sorted(files):
                if re.fullmatch(r"(launch|extlink)/[^/]+\.nds", name, re.I):
                    print(label, name)


if __name__ == "__main__":
    main()
