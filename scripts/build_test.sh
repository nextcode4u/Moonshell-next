#!/usr/bin/env bash
# Create a local test kit from a committed tree without legacy binaries or media.
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${BLOCKSDS:-/opt/blocksds/core}
if [[ $(cat "$sdk/version.txt") != v2.1.0 ]]; then
    echo "Set BLOCKSDS to the BlocksDS 2.1.0 core directory." >&2
    exit 1
fi
export BLOCKSDS="$sdk"
toolchain=${WONDERFUL_TOOLCHAIN:-/opt/wonderful}
export PATH="$toolchain/toolchain/gcc-arm-none-eabi/bin:$toolchain/bin:$PATH"
if [[ -n ${READER_FONT:-} ]]; then READER_FONT=$(realpath "$READER_FONT"); fi
revision=$(git rev-parse HEAD)
dest=${1:-"$PWD/port/build/test-${revision:0:8}"}
if [[ -e $dest ]]; then
    echo "Output already exists. Choose a new directory." >&2
    exit 1
fi
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
kit=$tmp/kit
mkdir -p "$kit/apps/Moonshell-next" "$kit/licenses" "$tmp/src" "$tmp/maps"
git archive --format=zip --prefix=Moonshell-next/ -o "$kit/player-source.zip" "$revision" \
    README.md PLAYER.md ROADMAP.md TESTING.md HARDWARE.md port source/license.txt \
    scripts/reader_font.py scripts/codepages.py scripts/check_languages.py scripts/compare_reference.py scripts/compare_screens.py scripts/hardware_samples.py scripts/storage_fixture.py \
    source/arm9/source/{extlink_filestruct.h,plugin/{Sound/libmp3,Sound/libgme,Sound/libogg,Video/libmpeg2}}
unzip -q "$kit/player-source.zip" -d "$tmp/src"
(
    cd "$tmp/src/Moonshell-next"
    sh port/tests/run.sh
    python3 scripts/codepages.py "$kit/moonshell-next/unicode"
    python3 -c 'import sys; sys.stdout.buffer.write(bytes(v for i in range(256) for v in (i,255-i)))' > "$kit/moonshell-next/chk16bit.bin"
    if [[ -n ${READER_FONT:-} ]]; then
        python3 scripts/reader_font.py "$READER_FONT" "$kit/moonshell-next/reader.fnt"
    fi
    make -C port -j"${JOBS:-4}"
    make -C port RECORDER=1
    make -C port PROBE=1
    make -C port ALARM=1
    arm-none-eabi-size port/build/*.elf | tee "$tmp/maps/memory.txt"
    cp port/build/*.map port/build/arm7/maxmod.map "$tmp/maps/"
    find port/build -name "*.su" -exec cat {} + | LC_ALL=C sort -k2,2nr > "$tmp/maps/stack-frames.tsv"
    arm-none-eabi-objcopy -O binary port/build/arm7_maxmod.elf "$tmp/source.bin"
    arm-none-eabi-objcopy -O binary "$sdk/sys/arm7/main_core/arm7_maxmod.elf" "$tmp/sdk.bin"
    cmp "$tmp/source.bin" "$tmp/sdk.bin"
    cp port/moonshell-{next,recorder,alarm,probe}.nds "$kit/apps/Moonshell-next/"
    cp port/moonshell-probe.nds "$tmp/maps/"
    cp PLAYER.md TESTING.md ROADMAP.md HARDWARE.md "$kit/"
    cp source/license.txt "$kit/licenses/GPL-3.txt"
    cp port/codecs/vpx/LICENSE "$kit/licenses/libvpx.txt"
    cp port/codecs/vpx/PATENTS "$kit/licenses/libvpx-patents.txt"
    cp port/codecs/h264bsd/LICENSE.md "$kit/licenses/h264bsd.md"
    cp port/codecs/h264bsd/Apache-2.0.txt "$kit/licenses/Apache-2.0.txt"
    cp port/codecs/xvid/COPYING "$kit/licenses/Xvid.txt"
    cp port/codecs/wavpack/license.txt "$kit/licenses/WavPack.txt"
    cp source/arm9/source/plugin/Sound/libmp3/COPYING "$kit/licenses/GPL-2.txt"
    cp source/arm9/source/plugin/Sound/libogg/COPYING "$kit/licenses/Tremor.txt"
    cp source/arm9/source/plugin/Sound/libgme/documents/license.txt "$kit/licenses/LGPL-2.1.txt"
    cp port/codecs/opus/COPYING "$kit/licenses/Opus.txt"
    cp port/tta-LICENSE.txt "$kit/licenses/True-Audio.txt"
    cp port/codecs/wma/UPSTREAM.md "$kit/licenses/WMA.md"
    cp -R port/languages/licenses "$kit/licenses/interface-fonts"
    cp port/third_party/nds-bootloader/bootstub/COPYING "$kit/licenses/bootstub.txt"
    cp port/third_party/nds-bootloader/LICENSE "$kit/licenses/nds-bootloader.txt"
    cp port/arm7/COPYING "$kit/licenses/ARM7.txt"
    cp port/stb/LICENSE "$kit/licenses/stb.txt"
    head -22 port/codecs/xmp/src/player.c > "$kit/licenses/libxmp.txt"
    cp port/codecs/faad/COPYING "$kit/licenses/FAAD2.txt"
    head -28 port/codecs/faad/libfaad/decoder.c > "$kit/licenses/FAAD2-notice.txt"
    head -10 port/codecs/minimp4/minimp4.h > "$kit/licenses/minimp4.txt"
    cp "$sdk/libs/maxmod/COPYING" "$kit/licenses/Maxmod.txt"
    cp "$sdk/libs/libnds/licenses/"* "$kit/licenses/"
    head -43 port/tsf/tsf.h > "$kit/licenses/TinySoundFont.txt"
    head -38 port/tsf/tml.h > "$kit/licenses/TinyMidiLoader.txt"
    tail -55 port/dr_libs/dr_flac.h > "$kit/licenses/dr_flac.txt"
    echo "$revision" > "$kit/commit.txt"
    if [[ ${HARDWARE_SAMPLES:-0} == 1 || ${HARDWARE_SAMPLES:-0} == long ]]; then
        sample_flags=()
        if [[ $HARDWARE_SAMPLES == long ]]; then sample_flags+=(--long); fi
        python3 scripts/hardware_samples.py "${sample_flags[@]}" "$tmp/samples.zip"
        unzip -q "$tmp/samples.zip" -d "$kit"
    fi
    cd "$kit"
    find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
    sha256sum -c SHA256SUMS
    zip -qr "$tmp/Moonshell-next.zip" .
    unzip -tq "$tmp/Moonshell-next.zip"
)
python3 scripts/verify_kit.py "$tmp/Moonshell-next.zip"
mkdir -p "$(dirname "$dest")"
mkdir "$dest"
cp -r "$tmp/maps" "$tmp/Moonshell-next.zip" "$kit" "$dest/"
# Offer the stock filename separately. Extracting the standard kit must
# never overwrite a user's original 2.10 launcher.
cp "$kit/apps/Moonshell-next/moonshell-next.nds" "$dest/moonshl2.nds"
cmp "$dest/moonshl2.nds" "$kit/apps/Moonshell-next/moonshell-next.nds"
echo "Built $dest/Moonshell-next.zip from $revision"
