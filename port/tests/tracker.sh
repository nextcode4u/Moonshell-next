#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
base=$PWD
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
xmp=codecs/xmp
cc -std=gnu11 -fsanitize=address,undefined -no-pie -g -DMOONSHELL_NEXT -DLIBXMP_STATIC -DLIBXMP_CORE_PLAYER \
    -I"$xmp/include/libxmp-lite" tests/tracker.c source/tracker.c source/plugins.c \
    $(find "$xmp/src" -name '*.c' ! -name md5.c) -lm -o "$dir/check"
cd "$dir"
python3 "$base/tests/modules.py"
"$dir/check"
