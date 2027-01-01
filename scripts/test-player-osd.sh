#!/usr/bin/env bash
# Host-only local MPEG-1 video, no audio or external media.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
out=${MOVIAN_PLAYER_OSD_BUILD_DIR:-"$root/build/player-osd"}
mkdir -p "$out/captures"
ffmpeg -nostdin -hide_banner -loglevel error -y -f lavfi -i testsrc2=size=640x360:rate=25 \
    -t 12 -an -c:v mpeg1video -g 12 -b:v 1000k -f mpeg "$out/Synthetic-visual-test.mpg"
cc -ffunction-sections -fdata-sections -c app/src/stb_impl.c -o "$out/stb.o"
c++ -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -Iapp/src tests/player_osd.cpp app/src/avdec.cpp app/src/audio.cpp \
    app/src/settings.cpp app/src/screen.cpp app/src/font.cpp app/src/image.cpp app/src/diagnostics.cpp \
    app/src/plugin_media.cpp app/src/plugin_http.cpp "$out/stb.o" -o "$out/player-osd"
run=$(mktemp -d "$out/run.XXXXXX")
trap 'rm -rf -- "$run"' EXIT
cd "$run"
"$out/player-osd" "$root/app/fonts/" "$out/Synthetic-visual-test.mpg" "$out/captures"
