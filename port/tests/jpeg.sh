set -eu
dir=$1
cc -O1 -std=c11 -fwrapv -fsanitize=address,undefined -no-pie tests/jpeg.c -lm -o "$dir/jpeg"
for fixture in '3072x1536 yuvj420p 384 192' '1026x514 yuvj422p 257 129' '641x333 yuvj444p 321 167' '4112x128 yuvj420p 257 8'; do
    set -- $fixture
    ffmpeg -v error -y -f lavfi -i "color=red:size=$1,format=rgb24,drawbox=x=trunc(iw/2):y=0:w=iw:h=ih:color=blue:t=fill" \
        -frames:v 1 -pix_fmt "$2" -threads 1 "$dir/photo.jpg"
    "$dir/jpeg" "$dir/photo.jpg" "$3" "$4"
done
python3 tests/progressive.py "$dir/progressive.jpg"
"$dir/jpeg" "$dir/progressive.jpg" 384 192
for mode in split cmyk; do
    file="$dir/$mode-progressive.jpg"
    python3 tests/progressive.py "$file" "$mode"
    ffmpeg -v error -xerror -i "$file" -f null -
    "$dir/jpeg" "$file" 384 192
done
ffmpeg -v error -y -f lavfi -i "color=red:size=640x640,drawbox=x=320:y=0:w=320:h=640:color=blue:t=fill" \
    -frames:v 1 -pix_fmt yuvj420p -threads 1 "$dir/album.jpg"
"$dir/jpeg" "$dir/album.jpg" 320 320
