"""Make a disposable 1,000-entry library for melonDS. Requires mtools and dosfstools."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile
import wave


def run(*args):
    subprocess.run(args, stdout=subprocess.DEVNULL, check=True)


def library(card, directory):
    run("mmd", "-i", card, "::/Library")
    files = []
    for i in range(999, 0, -1):
        path = directory / f"Volume {i} - Long file title.txt"
        path.write_text(f"Volume {i}\n", encoding="ascii")
        files.append(path)
    for i in range(0, len(files), 200):
        run("mcopy", "-i", card, *files[i:i+200], "::/Library/")
    sound = directory / "01.wav"
    with wave.open(str(sound), "wb") as writer:
        writer.setparams((2, 2, 32000, 0, "NONE", ""))
        writer.writeframes(bytes(32000 * 4 * 24))
    run("mcopy", "-i", card, sound, "::/Library/01.wav")
    return sound


def extents(card):
    text = subprocess.check_output(["mshowfat", "-i", card, "::/Library/01.wav"], text=True)
    return [(int(a), int(b or a)) for a, b in re.findall(r"<(\d+)(?:-(\d+))?>", text)]


def fragment(image, card, sound):
    # Only permute the chain of the generated WAV on a newly created image.
    # The first cluster stays put, so no directory entry needs rewriting.
    boot = image.read(512)
    sector = int.from_bytes(boot[11:13], "little")
    cluster = boot[13] * sector
    reserved = int.from_bytes(boot[14:16], "little")
    copies = boot[16]
    root = int.from_bytes(boot[17:19], "little") * 32
    width = 2 if root else 4
    fat = int.from_bytes(boot[22:24] if root else boot[36:40], "little") * sector
    start = sector * reserved + copies * fat + root
    runs = extents(card)
    if len(runs) != 1 or sector != 512 or copies != 2 or root % sector:
        raise ValueError("Unexpected geometry or initial allocation")
    first, last = runs[0]
    order = [*range(first, last+1, 2), *range(first+1, last+1, 2)]
    data = sound.read_bytes()
    if len(order) != (len(data)+cluster-1)//cluster:
        raise ValueError("Unexpected cluster count")
    end = 0xffff if width == 2 else 0x0fffffff
    for i, current in enumerate(order):
        image.seek(start+(current-2)*cluster)
        image.write(data[i*cluster:(i+1)*cluster].ljust(cluster, b"\0"))
        nxt = order[i+1] if i+1 < len(order) else end
        for copy in range(copies):
            image.seek(sector*reserved+fat*copy+current*width)
            image.write(nxt.to_bytes(width, "little"))
    image.flush()
    if len(extents(card)) != len(order):
        raise ValueError("Fragmentation check failed")
    verify = sound.with_name("copy.wav")
    run("mcopy", "-i", card, "::/Library/01.wav", verify)
    if verify.read_bytes() != data:
        raise ValueError("WAV readback failed")
    return len(order)


def create(card, dsi):
    with card.open("x+b") as image, tempfile.TemporaryDirectory() as tmp:
        image.truncate((4096 if dsi else 128)*1024**2)
        run("mkfs.fat", "-F32" if dsi else "-F16", "-s64" if dsi else "-s4", card)
        sound = library(card, Path(tmp))
        return fragment(image, card, sound)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--dsi", action="store_true")
    args = parser.parse_args()
    print("Verified WAV extents", create(args.image.resolve(), args.dsi))
