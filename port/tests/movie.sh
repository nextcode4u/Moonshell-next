set -eu
dir=$1
# Reuse the fixed-point configuration of the handheld Opus build.
cc -std=gnu11 -O1 -fwrapv -DOPUS_BUILD -DVAR_ARRAYS -DFIXED_POINT=1 -DDISABLE_FLOAT_API -DENABLE_HARDENING \
   -Icodecs/opus/include -Icodecs/opus/celt -Icodecs/opus/silk -Icodecs/vpx \
   codecs/opus/{src,celt,silk}/*.c $(find codecs/vpx -name '*.c' | sort) \
   -fsanitize=address -no-pie tests/avi.c source/avi.c source/mkv.c -lm -o "$dir/avi"
ffmpeg -v error -y -f lavfi -i testsrc2=s=160x112:r=10:d=10 -f lavfi -i sine=f=406:r=24000:d=10 -c:v libvpx -g 10 -auto-alt-ref 0 -b:v 112k -threads 1 -c:a libopus -b:a 40k "$dir/webm1.webm"
"$dir/avi" "$dir/webm1.webm"
ffmpeg -v error -y -f lavfi -i testsrc2=s=256x144:r=10:d=5 -f lavfi -i sine=f=406:r=32000:d=5 -c:v mpeg4 -vtag XVID -bf 0 -g 10 -q:v 7 -threads 1 -c:a libmp3lame -b:a 64k "$dir/xvid.avi"
ffmpeg -v error -y -i "$dir/xvid.avi" -map 0:a -c copy -f data "$dir/reference.mp3"
(cd "$dir" && ./avi xvid.avi)

ffmpeg -v error -y -f lavfi -i testsrc2=s=96x64:r=60:d=2 -f lavfi -i anullsrc=r=16000:cl=mono:d=2 -c:v mjpeg -threads 1 -c:a pcm_s16le "$dir/fast60.avi"
ffmpeg -v error -y -i "$dir/fast60.avi" -c copy "$dir/fast60.mkv"
"$dir/avi" "$dir/fast60.avi"
"$dir/avi" "$dir/fast60.mkv"

ffmpeg -v error -y -f lavfi -i testsrc2=s=96x64:r=75:d=1 -f lavfi -i anullsrc=r=16000:cl=mono:d=1 -c:v mjpeg -threads 1 -c:a pcm_s16le "$dir/overlimit.avi"
ffmpeg -v error -y -i "$dir/overlimit.avi" -c copy "$dir/overlimit.mkv"
"$dir/avi" "$dir/overlimit.avi"
"$dir/avi" "$dir/overlimit.mkv"
ffmpeg -v error -y -f lavfi -i testsrc2=s=160x112:r=30:d=10 -f lavfi -i sine=f=406:r=24000:d=10 -c:v libvpx -g 10 -auto-alt-ref 0 -b:v 112k -threads 1 -c:a libopus -b:a 40k "$dir/fast30.webm"
"$dir/avi" "$dir/fast30.webm"
cc -std=c11 -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests/jpeg_frame.c -o "$dir/jpeg-frame"
for size in 96x64 160x120 256x192 155x111; do
    ffmpeg -v error -y -f lavfi -i "testsrc=size=$size" -frames:v 1 -threads 1 -pix_fmt yuvj420p "$dir/frame-$size.jpg"
done
ffmpeg -v error -y -f lavfi -i testsrc=size=128x96 -frames:v 1 -threads 1 -pix_fmt yuvj444p "$dir/frame-444.jpg"
"$dir/jpeg-frame" "$dir"/frame-*.jpg
