set -eu
dir=$1
cc -no-pie -fsanitize=address -fwrapv -fno-strict-aliasing -O2 -Icodecs/wma -include codecs/wma/platform.h codecs/wma/*.c tests/wma.c -o "$dir/wma"
for v in 1 2; do
  for ch in 1 2; do
    rate=22050; kb=32
    if [ "$ch" = 2 ]; then rate=44100; kb=128; fi
    ffmpeg -v error -y -f lavfi -i "sine=f=600:d=7:r=$rate" -ac "$ch" -c:a wmav$v -b:a "${kb}k" "$dir/w.wma"
    "$dir/wma" "$dir/w.wma" "$rate" "$ch"
    if [ "$ch" = 1 ]; then
      python3 tests/wma_group.py "$dir/w.wma" "$dir/group.wma"
      "$dir/wma" "$dir/group.wma" "$rate" "$ch"
    fi
  done
done
echo "PASS WMA v1/v2 ASF playback, channel count, frequency, seeking and truncated headers"
