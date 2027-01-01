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
