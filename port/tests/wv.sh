set -eu
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -O1 -g -fsanitize=address -no-pie -fwrapv -Icodecs/wavpack/include tests/wv.c source/wv.c codecs/wavpack/src/*.c -lm -o "$dir/wv"
for ch in 1 2;do
 ffmpeg -nostdin -v error -y -f lavfi -i sine=f=512:r=32000:d=3 -ac "$ch" -c:a wavpack "$dir/a.wv"
 ffmpeg -nostdin -v error -y -i "$dir/a.wv" -af "pan=stereo|c0=c0|c1=c$((ch-1))" -f s16le "$dir/ref"
 "$dir/wv" "$dir/a.wv" "$dir/ref"
done
