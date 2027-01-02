#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
base=$PWD
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="reports"' tests/report.c source/report.c -o "$dir/report"
(cd "$dir" && ./report)
cc -std=c11 -Wall -Wextra -fsanitize=undefined tests/schedule.c -o "$dir/schedule"
TZ=UTC "$dir/schedule"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/tone.c alarm/tone.c source/wave.c -o "$dir/tone"
"$dir/tone"
cc -std=c11 -O1 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/fv.c source/fv.c source/fv_decode.c -o "$dir/fv"
"$dir/fv"
cc -std=c11 -O1 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/subtitle.c source/subtitle.c -o "$dir/subtitle"
(cd "$dir" && ./subtitle)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/join.c source/wave.c -o "$dir/join"
(cd "$dir" && ./join)
cc -std=c11 -DHOST_CHECK -Wall -fsanitize=address,undefined -no-pie tests/alignment.c probe/alignment.c -o "$dir/alignment"
"$dir/alignment"
cc -std=c11 -D_DEFAULT_SOURCE -Wall -fsanitize=address,undefined -no-pie tests/verify.c probe/verify.c -o "$dir/verify"
mkdir -p "$dir/sd/A folder"
truncate -s 131073 "$dir/sd/A folder/large file"
touch "$dir/sd/empty"
"$dir/verify" "$dir/sd"
cc -std=c11 -Wall -Wextra -fsanitize=undefined tests/segment.c -o "$dir/segment"
"$dir/segment"
cc -std=c11 -Wall -Wextra -fsanitize=undefined tests/order.c -o "$dir/order"
"$dir/order"
cc -std=c11 -Wall -Wextra -fsanitize=undefined tests/music_keys.c -o "$dir/music_keys"
"$dir/music_keys"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/spectrum.c source/spectrum.c -lm -o "$dir/spectrum"
"$dir/spectrum"
cc -std=c11 -Wall -Wextra -no-pie -fsanitize=undefined,address tests/music_fx.c -o "$dir/fx"
"$dir/fx"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/music_scan.c source/music_scan.c source/hidden.c -o "$dir/music_scan"
"$dir/music_scan"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/captions.c source/captions.c -o "$dir/captions"
(cd "$dir" && ./captions)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="recent"' tests/history.c source/history.c -o "$dir/history"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="session"' tests/music_resume.c source/music_resume.c -o "$dir/resume"
(cd "$dir" && ./resume)
(cd "$dir" && ./history)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/playlist.c source/playlist.c -o "$dir/playlist"
"$dir/playlist"
cc -std=c11 -Wall -fsanitize=address,undefined -no-pie tests/hidden.c source/hidden.c -o "$dir/hidden"
"$dir/hidden"
cc -std=c11 -Wall -fsanitize=address,undefined -no-pie tests/filters.c -o "$dir/filters"
"$dir/filters"
cc -std=c11 -Wall -fsanitize=address,undefined -no-pie tests/listing.c source/listing.c -o "$dir/listing"
"$dir/listing"
cc -O1 -Wall -std=c11 -fsanitize=address,undefined -no-pie -DHOST_CHECK tests/gallery.c source/gallery.c source/ipk.c -lm -o "$dir/gallery"
(cd "$dir" && python3 "$base/tests/gallery.py" && ./gallery)
cc -std=c11 -O1 -Wall -fsanitize=address,undefined -no-pie tests/thumb.c source/thumb.c source/photo.c source/gallery.c source/ipk.c -lm -o "$dir/thumb"
(cd "$dir" && ./thumb)
cc -Wall -std=c11 -fsanitize=address,undefined -no-pie tests/edit_text.c source/edit_text.c source/reader.c -o "$dir/edit"
"$dir/edit"
cc -Wall -std=c11 -fsanitize=address,undefined -no-pie tests/capture.c source/capture.c -o "$dir/capture"
"$dir/capture"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/id3.c source/art.c -o "$dir/id3"
"$dir/id3"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/comments.c source/art.c source/comments.c -lm -o "$dir/tags"
(cd "$dir" && python3 "$base/tests/comments.py" && ./tags tags.flac tags.ogg tags.opus)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/mp3_index.c source/mp3_index.c -o "$dir/mp3"
"$dir/mp3"
sh tests/jpeg.sh "$dir"
bash tests/opus.sh "$dir"
cc -std=c11 -O1 -fsanitize=address,undefined -no-pie tests/flac_seek.c -lm -o "$dir/flac-seek"
ffmpeg -nostdin -v error -y -f lavfi -i "sine=f=431:r=24000:d=8" -c:a flac "$dir/seek.flac"
"$dir/flac-seek" "$dir/seek.flac"
cc -std=c11 -Wall -Wextra -O1 -fsanitize=address,undefined -no-pie tests/flac_pair.c source/flac_pair.c -lm -o "$dir/flac-pair"
ffmpeg -nostdin -v error -y -f lavfi -i 'aevalsrc=0.05*sin(2*PI*577*t)|0.05*sin(2*PI*711*t):s=24000:d=2' -c:a flac "$dir/two.flac"
ffmpeg -nostdin -v error -y -f lavfi -i "sine=f=721:r=32000:d=1" -c:a flac "$dir/rate.flac"
"$dir/flac-pair" "$dir/seek.flac" "$dir/two.flac" "$dir/rate.flac"
sh tests/wv.sh
sh tests/tta.sh "$dir"
cc -std=c11 -DHOST_CHECK -fsanitize=undefined tests/handoff.c source/handoff.c -o "$dir/handoff"
"$dir/handoff"
cc -std=c11 -D_DEFAULT_SOURCE -DHOST_CHECK -DCLASSIC_ROOT=\"classic\" -DNEXT_ROOT=\"next\" -DAPP_ROOT=\"apps\" -fsanitize=address,undefined -no-pie tests/accessories.c source/accessories.c source/launch.c -o "$dir/handlers"
(cd "$dir" && ./handlers)
sh tests/wma.sh "$dir"
sh tests/tracker.sh
cc -std=c11 -O1 -fsanitize=undefined,address -no-pie tests/alac.c source/alac.c -o "$dir/alac"
"$dir/alac"
sh tests/aac.sh
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/stable_ini.c source/plugins.c -o "$dir/stable_ini"
"$dir/stable_ini" ${STABLE_INI:+"$STABLE_INI"}
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/plugins.c source/plugins.c -o "$dir/plugins"
"$dir/plugins"
cc -std=c11 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
  '-DROOT="data"' tests/host.c source/art.c source/wave.c source/skin.c source/splash.c source/settings.c -lm -o "$dir/check"
cc -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -fsanitize=address,undefined -no-pie tests/memo.c source/memo.c -o "$dir/memo-test"
(cd "$dir" && ./memo-test)
cc -O1 -Wall -std=c11 -D_DEFAULT_SOURCE -fsanitize=address,undefined -no-pie '-DROOT="walls"' tests/wallpaper.c source/wallpaper.c source/photo.c -o "$dir/wall-test"
(cd "$dir" && ./wall-test)
cc -O1 -Wall -std=c11 -fsanitize=address,undefined -no-pie tests/option_rows.c source/option_rows.c source/labels.c -o "$dir/rows-test"
"$dir/rows-test"
cc -O1 -Wall -std=c11 -fsanitize=address,undefined -no-pie tests/classic.c source/option_rows.c source/classic.c source/reader.c source/labels.c source/skin.c -lm -o "$dir/classic-ui-test"
"$dir/classic-ui-test" "$@"
cc -std=c11 -O2 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/planar.c -o "$dir/planar"
"$dir/planar"
video=../source/arm9/source/plugin/Video/libmpeg2
cc -std=gnu11 -O2 -Itests/dpg -I"$video" -DMOONSHELL_NEXT -ffunction-sections -Wl,--gc-sections \
    -fwrapv -fno-strict-aliasing -fsanitize=address -no-pie "$video/idct.c" tests/dpg_flat.c -o "$dir/dpg-flat"
"$dir/dpg-flat"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/index.c source/dpg_index.c -o "$dir/index"
"$dir/index"
cc -std=c11 -Wall -Wextra -fsanitize=undefined -no-pie tests/clock.c -o "$dir/clock"
"$dir/clock"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/photo.c source/photo.c -o "$dir/photo"
"$dir/photo"
python3 ../scripts/codepages.py "$dir/tables"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie -DCODEPAGES=\"$dir/tables\" tests/codepages.c source/reader.c source/edit_text.c -o "$dir/table-test"
"$dir/table-test"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie -DCODEPAGES=\"$dir\" tests/reader.c source/reader.c source/edit_text.c -o "$dir/reader"
python3 - "$dir" <<'PYMAP'
from pathlib import Path
import sys
root=Path(sys.argv[1])
b=bytearray(131328)
(root/'cp950.tbl').write_bytes(b)
b[256+0x82a0*2:258+0x82a0*2]=b'\x42\x30'
(root/'cp932.tbl').write_bytes(b)
(root/'cp936.tbl').write_bytes(b'bad')
(root/'cp1252.tbl').write_bytes(bytes(256)+b'\xac\x20'+bytes(254))
b = bytearray(65536)
b[233] = b[0x661f] = 24
(root/'font12.glf').write_bytes(b+bytes(24)+bytes([1])+bytes(23)+bytes([2])+bytes(23))
(root/'font12.glw').write_bytes(bytes([8])*65536)
PYMAP
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DFONT_ROOT="."' tests/font.c source/reader.c -o "$dir/font"
(cd "$dir" && ./font cp932.tbl)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DFONT_ROOT="."' tests/compact_font.c source/reader.c -o "$dir/compact"
(mkdir "$dir/isolated" && cd "$dir/isolated" && ../compact)
"$dir/reader"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="marks"' tests/bookmark.c source/bookmark.c source/reader.c -o "$dir/marks-test"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="classic-marks"' tests/legacy_marks.c source/bookmark.c source/reader.c -o "$dir/legacy-marks"
(cd "$dir" && ./legacy-marks)
cc -std=c11 -fsanitize=address,undefined -no-pie '-DBANK_PATH="bank.sf2"' tests/midi.c source/midi.c source/plugins.c -lm -o "$dir/midi-test"
cc -std=c11 -O1 -fsanitize=address,undefined -no-pie tests/game_stream.c source/game_stream.c -lm -o "$dir/game-stream"
(cd "$dir" && python3 "$base/tests/game_stream.py" && ./game-stream A.nsfe B.vgm C.vgz D.gym)
gme=../source/arm9/source/plugin/Sound/libgme
c++ -std=c++11 -I"$gme" -I"$gme/format_Gb" -fsanitize=address -no-pie tests/gb.cpp "$gme/format_Gb/Gb_Apu.cpp" "$gme/format_Gb/Gb_Oscs.cpp" "$gme/Blip_Buffer.cpp" -o "$dir/gb"
"$dir/gb"
echo "PASS Game Boy wave table reset"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/launch.c source/launch.c -o "$dir/launch"
(cd "$dir" && ./launch)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/stable.c source/stable.c source/launch.c -o "$dir/stable"
"$dir/stable"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/stock_queue.c source/stock_queue.c source/launch.c -o "$dir/stock-queue"
"$dir/stock-queue"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/groups.c source/groups.c source/listing.c -o "$dir/groups"
"$dir/groups"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie -DROOT=\".\" tests/catalog.c source/catalog.c source/art.c source/comments.c source/listing.c -lm -o "$dir/catalog"
(cd "$dir" && ./catalog)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie -DROOT=\".\" tests/pocket.c source/pocket.c source/mix.c -o "$dir/pocket"
(cd "$dir" && ./pocket)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/mix.c source/mix.c source/playlist.c -o "$dir/mix"
(cd "$dir" && ./mix)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/pcm.c source/wave.c -o "$dir/pcm"
"$dir/pcm"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/chapters.c source/chapters.c -o "$dir/chapters"
(cd "$dir" && ./chapters)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie -DNOTES=\"notes\" tests/voice.c source/voice.c -o "$dir/voicetest"
(cd "$dir" && ./voicetest)
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie '-DROOT="."' tests/marks.c source/marks.c -o "$dir/marktest"
(cd "$dir" && ./marktest)
cc -std=c11 -Wall -Wextra -fsanitize=undefined -no-pie tests/car.c -o "$dir/car"
"$dir/car"
cc -std=c11 -Wall -Wextra -fsanitize=undefined -no-pie tests/sleep_timer.c -o "$dir/timer"
"$dir/timer"
cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -no-pie tests/labels.c source/labels.c -o "$dir/labels"
"$dir/labels"
cc -std=c11 -Wall -Wextra -fsanitize=undefined -no-pie tests/performance.c -o "$dir/timing"
"$dir/timing"
cc -std=c11 -Wall -Wextra tests/issues.c source/labels.c -o "$dir/issues"
"$dir/issues"
bash tests/movie.sh "$dir"
for option in silent mono stereo;do
    case "$option" in
       silent) audio="-an";;
       mono) audio="-f lavfi -i sine=frequency=501:sample_rate=16000:duration=8 -ac 1 -c:a pcm_s16le";;
       stereo) audio="-f lavfi -i sine=frequency=501:sample_rate=22050:duration=8 -ac 2 -c:a pcm_s16le";;
    esac
    ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=160x120:rate=10:duration=8 $audio -c:v mjpeg -threads 1 "$dir/$option.avi"
    "$dir/avi" "$dir/$option.avi"
done
ffmpeg -v error -i "$dir/stereo.avi" -c copy "$dir/simple.mkv"
"$dir/avi" "$dir/simple.mkv"
head -c 512 "$dir/simple.mkv" >"$dir/bad.mkv"
"$dir/avi" "$dir/bad.mkv"
cd "$dir"
python3 "$base/tests/silent.py"
"$dir/midi-test"
"$dir/marks-test"
python3 - <<'PY'
from struct import pack
from pathlib import Path
import zlib
key=zlib.compress(pack("<H",0x8001)*49152)
key+=bytes(len(key)%2)
header=pack("<10I",2,2,0,40,49152,len(key)//2,1,40+len(key),3,2)
for filename,skip in (("test.ani",2),("bad.ani",3)):
    Path(filename).write_bytes(header+key+pack("<2H",skip,0xffee))
# Two literal pixels, then overlapping back-references in groups of 32.
def palette_frame(a,b):
    data=bytearray(pack('<IHHI',2,a,b,(49152<<8)|0xf0))
    tokens=[0x0100]+[0xf001]*2730+[0x7001]
    for start in range(0,len(tokens),32):
        data.extend(pack('<I',0xffffffff if start else 0x7fffffff))
        for v in tokens[start:start+32]:
            data.extend(pack('<H',v))
    return data
a,b=palette_frame(0x801f,0x83e0),palette_frame(0xfc00,0x801f)
head=pack('<10I',0,2,0,40,len(a),0,1,40+len(a),len(b),0)
Path('palette.ani').write_bytes(head+a+b)
Path('short.ani').write_bytes((head+a+b)[:-1])
for name,offset,v in [('color',16,2),('distance',18,0x0fff),('overrun',len(a)-2,0xf001)]:
    bad=a.copy()
    bad[offset:offset+2]=pack('<H',v)
    Path(name+'.ani').write_bytes(head+bad+b)
names = [b'FL_BG_Top.b15', b'FL_BG_Bottom.b15',
         b'FL_Single_ItemBG_Select.tgf', b'FL_Single_ItemBG_Clear.tgf',
         b'FL_Single_Icon_Text.tgf',b'colortbl.ini']
directory = bytearray(16 * len(names))
data = bytearray()
for name in names:
    directory.extend(bytes([len(name)]) + name + b'\0')
for i, name in enumerate(names):
    raw = pack('<HHI',256,192,0) + pack('<H',0xff80+i)*49152
    if i in (2,3):
        raw = pack('<HH',256,18) + bytes([31,128,31,128])*18
    elif i == 4:
        raw = pack('<HH',16,16) + bytes([0,0]) # invalid zero-length run
    elif i == 5:
        raw = (b'\xef\xbb\xbf[FileList]\r\nFileNameText=ff0000\r\nSelectText=ffff00\r\n'
               b'[Launch]\n FileNameText = 00ffff \nEmptyText=ffff00\n'
               b'[TextView]\nMainText=ffff80\nBookmarkMenu_TitleText=00ffff\n'
               b'BookmarkMenu_Exists=ffff00\nBookmarkMenu_Empty=0000ff\n'
               b'[Other]\nSelectText=000000\nFileNameText=000000')
    packed = zlib.compress(raw)
    directory[16*i:16*i+16] = pack('<IIII',directory.index(name)-1,len(raw),len(packed),
                                    52+len(directory)+len(data))
    data.extend(packed)
for engine, version in [('MoonShell2',5), ('FishShell2',4)]:
    header = f'Skin files package for {engine} type.{version}'.encode()
    Path(engine+'.skn').write_bytes(pack('<B43sII',42,header,len(names),len(directory))+directory+data)
PY
if [ -f "$base/../filesys/fishell2/skins/default.skn" ]; then
    set -- "$base/../filesys/fishell2/skins/default.skn" "$@"
fi
"$dir/check" MoonShell2.skn FishShell2.skn "$@"
if [ "${CHECK_ROW_PIXELS:-0}" = 1 ]; then
    cc -std=c11 -O1 -fsanitize=address,undefined -no-pie "$base/tests/skin_rows.c" \
        "$base/source/skin.c" -lm -o "$dir/rows"
    python3 "$base/tests/skin_rows.py" "$dir/rows" "$@"
fi
