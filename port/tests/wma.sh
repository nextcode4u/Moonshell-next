set -eu
dir=$1
cc -no-pie -fsanitize=address -fwrapv -fno-strict-aliasing -O2 -Icodecs/wma -include codecs/wma/platform.h codecs/wma/*.c tests/wma.c -o "$dir/wma"
for v in 1 2; do
  for ch in 1 2; do
    rate=22050; kb=32
    if [ "$ch" = 2 ]; then rate=44100; kb=128; fi
    ffmpeg -v error -y -f lavfi -i "sine=f=600:d=7:r=$rate" -ac "$ch" -c:a wmav$v -b:a "${kb}k" "$dir/w.wma"
    "$dir/wma" "$dir/w.wma" "$rate" "$ch"
    python3 tests/wma_variable.py "$dir/w.wma"
    "$dir/wma" "$dir/w.variable.asf" "$rate" "$ch"
    for bad in "$dir"/w.invalid-*.asf; do "$dir/wma" "$bad" "$rate" 0; done
    if [ "$ch" = 1 ]; then
      python3 tests/wma_group.py "$dir/w.wma" "$dir/group.wma"
      "$dir/wma" "$dir/group.wma" "$rate" "$ch"
    fi
  done
done
echo "PASS WMA v1/v2 ASF playback, channel count, frequency, seeking and truncated headers"
# The first matching audio stream is the 600 Hz reference. Other packets
# must not appear in it, including when the first stream is video.
ffmpeg -v error -y -f lavfi -i "sine=f=600:d=7:r=22050" -f lavfi -i "sine=f=220:d=7:r=22050" \
    -map 0:a -map 1:a -c:a wmav2 -b:a 32k "$dir/two.asf"
"$dir/wma" "$dir/two.asf" 22050 1
ffmpeg -v error -y -f lavfi -i "testsrc2=s=160x120:r=10:d=7" -f lavfi -i "sine=f=600:d=7:r=22050" \
    -map 0:v -map 1:a -c:v msmpeg4 -c:a wmav2 -b:a 32k "$dir/movie.asf"
"$dir/wma" "$dir/movie.asf" 22050 1
echo "PASS interleaved ASF audio and video and first audio track selection"
python3 - "$dir" <<'PY'
from pathlib import Path
from struct import pack
import sys
folder=Path(sys.argv[1])
b=(folder/'two.asf').read_bytes()
stream=bytes.fromhex('9107dcb7')
first=b.index(stream,30)
second=b.index(stream,first+78)
for field,value in ((72,b[first+72:first+74]), (64,pack('<I',0xffffffff)), (73,b'\x80')):
    at=second+field
    (folder/f'bad-{field}.asf').write_bytes(b[:at]+value+b[at+len(value):])
PY
for file in "$dir"/bad-*.asf; do
    "$dir/wma" "$file" 0 0
done
