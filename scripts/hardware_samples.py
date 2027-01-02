"""Create disposable signal tests. No ROMs, recordings or device data required."""
import argparse
import re
from pathlib import Path
import struct
import subprocess
import sys
import zlib
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED


def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", *map(str, args)], check=True)


def picture_book(previews=True, recovery=False):
    """Two 512 by 384 pages with checkerboard previews and native tile data."""
    pack = struct.pack

    def tile(data):
        payload = zlib.compress(data)
        return pack('<HH', len(payload), len(data)) + payload

    pages = []
    for variant in range(2):
        colors = (0x801f, 0xfc00) if not variant else (0x9084, 0xef7b)
        name = f"Page {variant + 1}".encode('utf-16le') + bytes(4)
        page = bytearray(pack('<I', len(name)) + name)
        if not previews:
            page += bytes(4 * 20)
        for width in ((48, 64, 192, 256) if previews else ()):
            height = width * 3 // 4
            raw = b''.join(pack('<H', colors[(x*8//width + y*6//height) % 2])
                           for y in range(height) for x in range(width))
            payload = zlib.compress(raw)
            page += pack('<5I', width, height, width * 128, len(raw), len(payload)) + payload
        page += pack('<IIIHH', 512, 384, 8, 6, variant)
        if variant:
            page += pack('<64H', *([16] * 64))
        for row in range(6):
            for col in range(8):
                bit = (row + col) % 2
                if variant:
                    # Gray DC values and one horizontal AC detail per block.
                    dc = 512 + (220 if bit else 32) * 4
                    raw = pack('<3H', dc, 512, 512) * 64 + bytes([1, 16, 0, 0]) * 64
                else:
                    raw = pack('<H', colors[bit]) * 4096
                page += tile(raw)
        pages.append(page)
    if recovery:
        # A bounded malformed record before each independently readable page.
        bad = pack('<I', 0xffffffff)
        pages = [bad, pages[0], bad, pages[1]]
    offset = 516 + len(pages) * 4
    index = bytearray()
    for page in pages:
        index += pack('<I', offset)
        offset += len(page)
    return (b'PackedImages01'.ljust(512, b'\0') + pack('<I', len(pages)) + index
            + b''.join(pages))


def chroma_book():
    """A 320x256 CustomJPEG 411 page without embedded previews."""
    pack = struct.pack
    body = bytearray(pack('<IIIHH', 320, 256, 5, 4, 2))
    body += pack('<64H', 1, *([16] * 63))
    for row in range(4):
        for col in range(5):
            # Shared chroma varies horizontally. Each 16x16 unit contains
            # four 8x8 luma levels, with signed DC coefficients.
            dc = pack('<6h', -2048, -768, 768, 2048, (col-2)*800, (2-col)*800)
            runs = bytes([1, 6 * (row + 1), 0, 0, 0, 0, 0])
            raw = dc * 16 + runs * 16
            compressed = zlib.compress(raw)
            body += pack('<HH', len(compressed), len(raw)) + compressed
    name = 'Chroma'.encode('utf-16le') + bytes(4)
    return (b'PackedImages01'.ljust(512, b'\0') + pack('<III', 1, 520, len(name))
            + name + bytes(80) + body)


def fv_sample():
    """Eight one-second color steps, skip pictures and silent stereo blocks."""
    def plane(value):
        return "0000011111000000" + format(value & 4095, "012b")

    def pack(bits):
        bits += "0" * (-len(bits) % 16)
        return b"".join(struct.pack("<H", int(bits[i:i+16], 2))
                        for i in range(0, len(bits), 16))

    skip = pack("1" * 577) + bytes(288)
    out = bytearray()
    index = bytearray()
    for frame in range(80):
        if frame % 10 == 0:
            index.extend(struct.pack("<II", frame, 28 + 8*8 + len(out)))
            block = plane(0) + plane(4 + frame // 3) + plane(30 - frame // 3)
            video = pack("0000000" + block * 576)
        else:
            video = skip
        blocks = (frame+1)*47605//2560 - frame*47605//2560
        out.extend(struct.pack("<I", len(video) | (blocks << 17)))
        out.extend(video)
        out.extend(bytes(264 * blocks))
    return struct.pack("<4sHHIIHHII", b"FVDS", 256, 144, 10, 1, 47605, 2, 80, 8) + index + out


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
        # DPG4 reads its presentation rate from the wrapper. Use a known
        # MPEG-1 rate and index actual sequence starts for forward/reverse seeks.
        for number, fps in [(48, 15), (49, 24)]:
            motion = Path(tmp) / f"motion-{fps}.m1v"
            ffmpeg("-f", "lavfi", "-i", "testsrc2=s=256x192:r=24", "-frames:v", 24 * fps,
                   "-an", "-threads", 1, "-c:v", "mpeg1video", "-bf", 0, "-g", fps,
                   "-b:v", "320k", "-f", "mpeg1video", motion)
            stream = motion.read_bytes()
            starts = [m.start() for m in re.finditer(b"\x00\x00\x01\xb3", stream)]
            if not starts or starts[0] != 0 or stream.count(b"\0\0\1\0") != 24 * fps:
                raise ValueError("Unexpected DPG4 picture or sequence header")
            table = b"".join(struct.pack("<II", stream[:pos].count(b"\0\0\1\0"), pos)
                             for pos in starts)
            header = struct.pack("<4s11I", b"DPG4", 24 * fps, fps * 256, 32000, 0,
                                 offset, len(a), offset + len(a), len(stream),
                                 offset + len(a) + len(stream), len(table), 3)
            (root / f"{number} Motion {fps}.dpg").write_bytes(header + preview + a + stream + table)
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
    fixture = Path(__file__).resolve().parents[1] / 'port/tests/progressive.py'
    subprocess.run([sys.executable, fixture, root / '15 Progressive.jpg'], check=True)
    (root / '16 Picture book.ipk').write_bytes(picture_book())
    subprocess.run([sys.executable, fixture, root / '17 Split scans.jpg', 'split'], check=True)
    subprocess.run([sys.executable, fixture, root / '18 CMYK.jpg', 'cmyk'], check=True)
    (root / '19 No previews.ipk').write_bytes(picture_book(previews=False))
    with TemporaryDirectory() as folder:
        original = Path(folder) / 'fixed.wma'
        ffmpeg('-f', 'lavfi', '-i', 'sine=f=600:d=30:r=22050',
               '-c:a', 'wmav2', '-b:a', '32k', original)
        subprocess.run([sys.executable, fixture.with_name('wma_variable.py'), original], check=True)
        (root / '20 Variable packets.asf').write_bytes(original.with_suffix('.variable.asf').read_bytes())
    with (root / '21 Long document.txt').open('w', encoding='ascii') as long_text:
        for i in range(14000):
            long_text.write(f'Line {i + 1:05} / bookmark test\n')
    # A diagnostic signal with a large cover reproduces the browser test
    # without including any files from a personal library.
    with TemporaryDirectory() as folder:
        cover = Path(folder) / "cover.jpg"
        ffmpeg("-f", "lavfi", "-i", "testsrc2=s=640x640", "-frames:v", 1,
               "-threads", 1, cover)
        ffmpeg("-i", wav, "-i", cover, "-map", "0:a", "-map", "1:v", "-ar", "48000",
               "-c:a", "libmp3lame", "-b:a", "128k", "-c:v", "copy", "-id3v2_version", "3",
               "-metadata", "title=Stereo check", "-metadata", "artist=Moonshell-next",
               root / "22 Stereo.mp3")
    ffmpeg("-i", wav, "-ar", "44100", "-c:a", "libmp3lame", "-q:a", "4",
           "-metadata", "title=Variable rate", root / "23 Variable.mp3")
    (root / "24 Music.m3u8").write_text(
        "#EXTM3U\n23 Variable.mp3\n22 Stereo.mp3\nmissing.mp3\n23 Variable.mp3\n",
        encoding="utf-8-sig")
    (root / "25 Page recovery.ipk").write_bytes(picture_book(recovery=True))
    (root / "26 Big5.txt").write_bytes("Big5 / 漢字\r\n繁體中文".encode("cp950"))
    (root / "27 Mixed scripts.txt").write_text(
        "Café\n日本語\n繁體中文\n简体中文\n한국어\n", encoding="utf-8")
    (root / "28 Chroma.ipk").write_bytes(chroma_book())
    ffmpeg("-i", wav, "-c:a", "libopus", "-b:a", "64k", root / "29 Channels.opus")
    # Identical start phase and an integral number of periods per half.
    # Use a low, constant level so any silence at the join is easy to hear.
    formats = (("pcm_s16le", "wav"), ("libmp3lame", "mp3"), ("flac", "flac"), ("libopus", "opus"))
    for i, (codec, suffix) in enumerate(formats):
        for j, label in enumerate(("First", "Second")):
            ffmpeg("-f", "lavfi", "-i", "aevalsrc=0.04*sin(2*PI*440*t):s=44100:d=4",
                   "-ac", "2", "-c:a", codec, root / f"{30+i*2+j} {label}.{suffix}")
    (root / "38 Color steps.fv").write_bytes(fv_sample())
    ffmpeg("-f", "lavfi", "-i", "testsrc2=s=160x120:r=10:d=8", "-i", wav, "-t", "8",
           "-c:v", "mjpeg", "-threads", "1", "-c:a", "pcm_s16le", root / "39 Motion.avi")
    ffmpeg("-i", wav, "-t", "4", "-c:a", "pcm_s16be", root / "40 Channels.aiff")
    (root / "41 Chapters.cue").write_text(
        'FILE "01 Left and right.wav" WAVE\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\n'
        '  TRACK 02 AUDIO\n    INDEX 01 00:12:00\n', encoding="ascii")
    (root / "42 Channels.pls").write_text(
        "[playlist]\nFile1=40 Channels.aiff\nFile2=01 Left and right.wav\nNumberOfEntries=2\nVersion=2\n",
        encoding="ascii")
    for name, encoder in [("43 Lossless.m4a", "alac"), ("44 Lossless.wv", "wavpack")]:
        ffmpeg("-i", wav, "-t", "8", "-c:a", encoder, "-metadata", "artist=Meter test", root / name)
    for name, width, height, video, sound in [
        ("45 Baseline.mp4", 160, 112, ["-c:v", "libx264", "-profile:v", "baseline", "-bf", "0", "-refs", "1"], "aac"),
        ("46 VP8.webm", 160, 112, ["-c:v", "libvpx", "-auto-alt-ref", "0", "-b:v", "112k"], "libopus"),
        ("47 Xvid.avi", 256, 144, ["-c:v", "mpeg4", "-vtag", "XVID", "-bf", "0", "-q:v", "7"], "libmp3lame"),
    ]:
        ffmpeg("-f", "lavfi", "-i", f"testsrc2=s={width}x{height}:r=10:d=10", "-i", wav,
               "-t", "10", *video, "-threads", "1", "-g", "10", "-c:a", sound, "-b:a", "64k", root / name)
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
            pattern = bytes(byte for i in range(256) for byte in (i, 255-i))
            target.writestr("Moon tests/chk16bit.bin", pattern)
            numbers = set()
            for sample in sorted(root.iterdir()):
                number = sample.name.split(" ", 1)[0]
                if number in numbers:
                    raise ValueError(f"Duplicate hardware sample number {number}")
                numbers.add(number)
                target.write(sample, f"{root.name}/{sample.name}")
            # Keep the WAV and its optional timed display under one sample number.
            markers = "".join(f"[00:{s:02d}.00]{'Left' if s % 4 == 0 else 'Right'} {s}s\n"
                              for s in range(0, 24, 2))
            target.writestr(f"{root.name}/01 Left and right.lrc", markers)
            target.writestr(f"{root.name}/38 Color steps.srt",
                            "1\n00:00:00,000 --> 00:00:04,000\nFirst half\n\n"
                            "2\n00:00:04,000 --> 00:00:08,000\nSecond half\n")
            target.writestr("Moon tests/Play playlist.argv",
                            '"sd:/apps/Moonshell-next/moonshell-next.nds" --play "sd:/Moon tests/24 Music.m3u8"\n')
            target.writestr("Moon tests/01 Left and right.chapters.txt",
                            "00:00:00 First pair\n00:00:08 Second pair\n00:00:16 Third pair\n")
            target.writestr("apps/Moonshell-next/Channel check.argv",
                            '"sd:/apps/Moonshell-next/moonshell-next.nds" '
                            '"sd:/Moon tests/01 Left and right.wav"\n')
