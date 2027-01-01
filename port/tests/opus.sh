set -eu
out=$1
cc -std=c11 -O2 -fwrapv -DOPUS_BUILD -DVAR_ARRAYS -DFIXED_POINT=1 -DDISABLE_FLOAT_API -DENABLE_HARDENING \
   -Icodecs/opus/include -Icodecs/opus/celt -Icodecs/opus/silk tests/opus.c source/opus_stream.c \
   codecs/opus/{src,celt,silk}/*.c -lm -o "$out/opus-test"
# Cross multiple Ogg pages in the comment header, as with embedded artwork.
python3 -c "print(';FFMETADATA1\ncomment=' + 'a'*150000)" > "$out/opus-tags"
for c in 1 2; do
    ffmpeg -nostdin -loglevel error -f lavfi -i sine=frequency=731:duration=5 -f ffmetadata -i "$out/opus-tags" -map_metadata 1 -ac "$c" -c:a libopus "$out/$c.opus"
done
"$out/opus-test" "$out/1.opus" "$out/2.opus"
