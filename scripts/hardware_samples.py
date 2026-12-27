"""Create disposable signal tests. No ROMs, recordings or device data required."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED


def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", *map(str, args)], check=True)


def samples(root, long_test=False):
    root.mkdir()
    wav = root / "01 Left and right.wav"
    # A quiet calibration pulse pans between the speakers every two seconds.
    signal = ("aevalsrc=0.10*sin(2*PI*440*t)*lt(mod(t\\,4)\\,2)"
              "|0.10*sin(2*PI*440*t)*gte(mod(t\\,4)\\,2):s=32000:d=24")
    ffmpeg("-f", "lavfi", "-i", signal, "-c:a", "pcm_s16le", wav)
    art = root / "02 Test pattern.png"
    ffmpeg("-f", "lavfi", "-i", "testsrc2=s=320x160", "-frames:v", 1,
           "-threads", 1, art)
    ffmpeg("-i", wav, "-i", art, "-map", "0:a", "-map", "1:v",
           "-c:a", "aac", "-b:a", "96k", "-c:v", "copy", "-disposition:v",
           "attached_pic", "-metadata", "title=Channel check", "-metadata",
           "artist=Moonshell-next", root / "03 Stereo.m4a")
    with TemporaryDirectory() as tmp:
        audio = Path(tmp) / "test.mp2"
        video = Path(tmp) / "test.m1v"
        ffmpeg("-i", wav, "-c:a", "mp2", "-b:a", "96k", audio)
        # MPEG-1 uses a standard frame rate. The DPG header specifies 10 fps.
        pattern = ("color=c=0x122134:s=256x192:r=25:d=9.6,"
                   "drawbox=x=0:y=0:w=128:h=192:color=cyan:t=fill:enable='lt(mod(n,40),20)',"
                   "drawbox=x=128:y=0:w=128:h=192:color=cyan:t=fill:enable='gte(mod(n,40),20)'")
        ffmpeg("-f", "lavfi", "-i", pattern, "-an", "-c:v", "mpeg1video",
               "-bf", 0, "-g", 10, "-f", "mpeg1video", video)
        a, v = audio.read_bytes(), video.read_bytes()
        assert v.count(b"\0\0\1\0") == 240
        header = struct.pack("<4s8I", b"DPG0", 240, 10 * 256, 32000, 0,
                             36, len(a), 36 + len(a), len(v))
        (root / "04 Channel sync.dpg").write_bytes(header + a + v)
        ffmpeg("-i", wav, "-c:a", "tta", root / "08 Lossless.tta")
        ogg = Path(tmp) / "test.ogg"
        ffmpeg("-i", wav, "-c:a", "libvorbis", "-q:a", 2, ogg)
        vorbis = ogg.read_bytes()
        header = struct.pack("<4s8I", b"DPG0", 240, 10 * 256, 32000, 2,
                             36, len(vorbis), 36 + len(vorbis), len(v))
        (root / "09 Vorbis sync.dpg").write_bytes(header + vorbis + v)
        ffmpeg("-i", wav, "-ar", 22050, "-ac", 1, "-c:a", "wmav1", "-b:a", "32k",
               root / "10 Mono.wma")
        ffmpeg("-i", wav, "-ar", 44100, "-ac", 2, "-c:a", "wmav2", "-b:a", "128k",
               root / "11 Stereo.wma")
        # Embedded preview and bounded PCM segment share the same timeline.
        preview = b"THM0" + (struct.pack("<H", 0x83e0) * 128 +
                              struct.pack("<H", 0xfc00) * 128) * 192
        pcm = wav.read_bytes()
        offset = 48 + len(preview)
        header = struct.pack("<4s11I", b"DPG4", 240, 10 * 256, 32000, 0,
                             offset, len(pcm), offset + len(pcm), len(v), 0, 0, 3)
        (root / "12 Preview and PCM.dpg").write_bytes(header + preview + pcm + v)
        if long_test:
            # 36 s spans exactly 1000 stereo MP2 frames and nine pulse cycles.
            # Repeat elementary streams, keeping the DPG clock continuous.
            ffmpeg("-y", "-f", "lavfi", "-i", signal.replace("d=24", "d=36"),
                   "-c:a", "mp2", "-b:a", "96k", audio)
            ffmpeg("-y", "-f", "lavfi", "-i", pattern.replace("d=9.6", "d=14.4"),
                   "-an", "-c:v", "mpeg1video", "-bf", 0, "-g", 10, "-f", "mpeg1video", video)
            a, v = audio.read_bytes(), video.read_bytes()
            if len(a) != 432000 or v.count(b"\0\0\1\0") != 360:
                raise ValueError("Unexpected FFmpeg frame count")
            with (root / "07 Long sync.dpg").open("xb") as output:
                output.write(struct.pack("<4s8I", b"DPG0", 18000, 2560, 32000, 0,
                                         36, len(a)*50, 36+len(a)*50, len(v)*50))
                for stream in (a, v):
                    for _ in range(50):
                        output.write(stream)
    ffmpeg("-f", "lavfi", "-i", "testsrc2=s=3072x1536", "-frames:v", 1,
           "-pix_fmt", "yuvj420p", "-threads", 1, root / "13 Large photo.jpg")
    ffmpeg("-f", "lavfi", "-i", "sine=f=600:d=7:r=22050",
           "-f", "lavfi", "-i", "anullsrc=r=22050:cl=mono:d=7",
           "-map", "0:a", "-map", "1:a", "-c:a", "wmav2", "-b:a", "32k",
           root / "14 Two streams.asf")
    lines = [f"Line {n:03} / bookmark test" for n in range(1, 90)]
    (root / "05 Bookmark.txt").write_text("\n".join(lines), encoding="ascii")
    (root / "06 Unicode.txt").write_text("東京 / café\n" + "\n".join(lines),
                                         encoding="utf-16")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--long", action="store_true", help="include a 30-minute DPG")
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        root = Path(tmp) / "Moon tests"
        samples(root, args.long)
        with ZipFile(args.output, "x", ZIP_DEFLATED) as target:
            numbers = set()
            for sample in sorted(root.iterdir()):
                number = sample.name.split(" ", 1)[0]
                if number in numbers:
                    raise ValueError(f"Duplicate hardware sample number {number}")
                numbers.add(number)
                target.write(sample, f"{root.name}/{sample.name}")
            target.writestr("apps/Moonshell-next/Channel check.argv",
                            '"sd:/apps/Moonshell-next/moonshell-next.nds" '
                            '"sd:/Moon tests/01 Left and right.wav"\n')
