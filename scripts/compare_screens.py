"""Compare same-size DS captures without rescaling or ignoring color differences."""
import argparse
from pathlib import Path

from PIL import Image, ImageChops


def screen(path, origin):
    with Image.open(path) as source:
        if origin is None:
            if source.size != (256, 192):
                raise ValueError(f"{path} needs a 256x192 capture or --origin X Y")
            origin = (0, 0)
        x, y = origin
        if x < 0 or y < 0 or x + 256 > source.width or y + 192 > source.height:
            raise ValueError(f"screen at {x},{y} extends beyond {path}")
        return source.crop((x, y, x + 256, y + 192)).convert("RGB")


def compare(reference, player):
    delta = ImageChops.difference(reference, player)
    r, g, b = delta.split()
    mask = ImageChops.lighter(ImageChops.lighter(r, g), b)
    return 256 * 192 - mask.histogram()[0], mask.getbbox()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("player", type=Path)
    parser.add_argument("--origin", type=int, nargs=2, metavar=("X", "Y"),
                        help="top-left pixel of the same DS screen in both captures")
    args = parser.parse_args()
    try:
        count, box = compare(screen(args.reference, args.origin), screen(args.player, args.origin))
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    print(f"{49152-count}/49152 matching pixels")
    if count:
        print(f"{count} differences within {box} (right and bottom excluded)")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
