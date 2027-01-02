#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
lib=codecs/faad
cc -std=gnu11 -g -fsanitize=address -no-pie -fwrapv -DFIXED_POINT -DLC_ONLY_DECODER -DDISABLE_SBR \
    -DHAVE_STDINT_H=1 -DHAVE_INTTYPES_H=1 -DHAVE_STRING_H=1 -DHAVE_STRINGS_H=1 -DHAVE_SYS_TYPES_H=1 \
    '-DPACKAGE_VERSION="2.11.4"' -I"$lib/include" -I"$lib/libfaad" source/aac.c source/media_info.c source/wave.c source/alac.c source/avc.c codecs/h264bsd/*.c tests/aac.c "$lib"/libfaad/*.c -lm -o "$dir/check"
cd "$dir"
ffmpeg -v error -f lavfi -i 'anullsrc=r=32000:cl=stereo:d=3' -c:a aac raw.m4a
ffmpeg -v error -f lavfi -i 'color=blue:size=24x24:d=1' -frames:v 1 -threads 1 test.png
ffmpeg -v error -i raw.m4a -i test.png -map 0:a -map 1:v -c copy -disposition:v attached_pic \
    -metadata title='Test title' -metadata artist='Audio test' -metadata album_artist='Various' -metadata date=1997 tag.m4a
ffmpeg -v error -f lavfi -i 'anullsrc=r=44100:cl=mono:d=3' -c:a aac -movflags +faststart mono.mp4
head -c 32 tag.m4a > reject.m4a
ffmpeg -v error -f lavfi -i testsrc2=size=160x120:rate=10:duration=3 -i raw.m4a -c:a copy -c:v mjpeg -threads 1 motion.mp4
"$dir/check" tag.m4a mono.mp4 reject.m4a motion.mp4

for ch in 1 2; do
    ffmpeg -v error -y -f lavfi -i 'aevalsrc=0.13*sin(2*PI*521*t)|0.09*sin(2*PI*387*t):s=32000:d=3' -ac "$ch" -sample_fmt s16p -c:a alac lossless.m4a
    ffmpeg -v error -y -i lossless.m4a -af "pan=stereo|c0=c0|c1=c$((ch-1))" -f s16le raw.pcm
    "$dir/check" lossless.m4a
done

ffmpeg -v error -y -f lavfi -i testsrc2=size=160x112:rate=10:duration=3 -i raw.m4a -c:a copy -c:v libx264 -profile:v baseline -bf 0 -refs 1 -g 10 -threads 1 baseline.mp4
"$dir/check" baseline.mp4

for profile in main high;do
    ffmpeg -v error -y -f lavfi -i testsrc2=size=160x112:rate=10:duration=3 -i raw.m4a -c:a copy -c:v libx264 -profile:v "$profile" -threads 1 "$profile.mp4"
    "$dir/check" "$profile.mp4"
done

ffmpeg -v error -y -f lavfi -i testsrc2=size=160x112:rate=30:duration=3 -i raw.m4a -c:a copy -c:v libx264 -profile:v baseline -bf 0 -refs 1 -g 10 -threads 1 fast30.mp4
"$dir/check" fast30.mp4
