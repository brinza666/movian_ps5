#!/usr/bin/env bash
# Host-only local folder handling and actual silent MPEG-1 generation/playback.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
out=${MOVIAN_LOCAL_MEDIA_BUILD_DIR:-"$root/build/local-media-ui"}
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Use existing local Duktape/miniz source directory}
mkdir -p "$out/captures"
ffmpeg -nostdin -hide_banner -loglevel error -y -f lavfi -i testsrc2=size=640x360:rate=25 \
    -t 12 -an -c:v mpeg1video -g 12 -b:v 1000k -f mpeg "$out/Synthetic-visual-test.mpg"
cc -ffunction-sections -fdata-sections -c app/src/stb_impl.c -o "$out/stb.o"
objects=("$out/stb.o")
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    cc -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$out/$source.o"
    objects+=("$out/$source.o")
done
sources=()
for source in app/src/*.cpp; do
    case "$source" in app/src/ui.cpp|app/src/main.cpp|app/src/pad.cpp|app/src/keyboard.cpp) ;; *) sources+=("$source");; esac
done
c++ -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -DMOVIAN_UI_MEDIA_PLAYBACK_TEST -Iapp/src -I"$vendor" \
    tests/ui_stpp.cpp "${sources[@]}" "${objects[@]}" -l:libcrypto.so.3 -o "$out/media-ui" >"$out/build.log" 2>&1
run=$(mktemp -d "$out/run.XXXXXX")
trap 'rm -rf -- "$run"' EXIT
cd "$run"
MOVIAN_UI_HOME_CAPTURE_DIR="$out/captures" "$out/media-ui" "$root/app/fonts/" --local-media-only "$out/Synthetic-visual-test.mpg" | tee "$out/result.log"
