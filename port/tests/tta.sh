set -eu
dir=$1
cc -Wall -O2 -std=c11 -fsanitize=address,undefined -no-pie tests/tta.c source/tta.c -o "$dir/tta"
for format in s16 u8 s32; do
for channels in 1 2; do
  for rate in 8000 32000 44100 48000; do
    ffmpeg -v error -y -f lavfi -i "anoisesrc=d=3.1:r=$rate:seed=321" -af "pan=stereo|c0=c0|c1=-0.5*c0" -ac "$channels" -sample_fmt "$format" -c:a tta "$dir/input.tta"
    ffmpeg -v error -y -i "$dir/input.tta" -af "pan=stereo|c0=c0|c1=c$((channels-1))" -f s16le "$dir/pcm"
    "$dir/tta" "$dir/input.tta" "$dir/pcm"
  done
done
done
echo "PASS TTA lossless decode, stereo, mono, random seeks and bad table"
