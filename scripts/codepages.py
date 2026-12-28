"""Build fresh MoonShell reader tables with Python's standard library codecs."""
import argparse
from pathlib import Path
from struct import pack_into


def table(number):
    # Stable uses 933 for its alternate Japanese profile.
    codec = 'cp' + str(932 if number == 933 else number)
    wide = number in (932, 933, 936, 949, 950)
    base = 256 if wide else 0
    data = bytearray(base + (131072 if wide else 512))
    for key in range(65536 if wide else 256):
        if key >= 256 and (key < 0x8000 or data[key >> 8]):
            continue
        try:
            s = key.to_bytes(1 if key < 256 else 2, 'big').decode(codec)
        except UnicodeDecodeError:
            continue
        if len(s) == 1 and ord(s) <= 0xffff:
            if wide and key < 256:
                data[key] = 1
            pack_into('<H', data, base + 2 * key, ord(s))
    return data


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    folder = parser.parse_args().directory
    folder.mkdir(parents=True, exist_ok=False)
    for number in (1252, 437, 850, 932, 933, 936, 949, 950):
        (folder / f'cp{number}.tbl').write_bytes(table(number))
