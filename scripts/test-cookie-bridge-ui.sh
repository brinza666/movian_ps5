#!/usr/bin/env bash
# Synthetic, local-only shared UI test. No network provider, no real cookie data.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
out=${MOVIAN_COOKIE_UI_BUILD_DIR:-"$root/build/cookie-bridge-ui"}
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Set local extracted Duktape/miniz source directory}
flags=()
mode=--cookie-bridge-only
if [[ ${MOVIAN_COOKIE_UI_TEST_UNVERIFIED:-0} == 1 ]]; then
    flags+=(-DMOVIAN_TEST_DESCRIPTOR_UNVERIFIED)
    mode=--cookie-bridge-temporary
fi
if [[ ${MOVIAN_IPTV_UI_TEST:-0} == 1 ]]; then
    mode=--iptv-settings-only
fi
mkdir -p "$out/captures"
cc -ffunction-sections -fdata-sections -c app/src/stb_impl.c -o "$out/stb.o"
objects=("$out/stb.o")
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    cc -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$out/$source.o"
    objects+=("$out/$source.o")
done
sources=()
for source in app/src/*.cpp; do
    case "$source" in app/src/ui.cpp|app/src/player.cpp|app/src/main.cpp|app/src/pad.cpp|app/src/keyboard.cpp) ;; *) sources+=("$source");; esac
done
c++ -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE "${flags[@]}" -Iapp/src -I"$vendor" \
    tests/ui_stpp.cpp "${sources[@]}" "${objects[@]}" -l:libcrypto.so.3 -o "$out/bridge-ui" >"$out/build.log" 2>&1
run=$(mktemp -d "$out/run.XXXXXX")
trap 'rm -rf -- "$run"' EXIT
cd "$run"
mkdir -p download0 app0/assets/plugins
if [[ $mode == --iptv-settings-only ]]; then
    cp -a "$root/app/assets/plugins/local-samples" app0/assets/plugins/
    cp "$root/app/assets/plugins/host.js" app0/assets/plugins/
fi
python3 - <<'PY_FIXTURE'
import json,zipfile
with zipfile.ZipFile("bridge-ui.zip","w") as archive:
    archive.writestr("plugin.json",json.dumps(dict(id="bridge-ui",title="Synthetic UI fixture",version="1",apiversion=2,file="main.js",type="ecmascript")))
    archive.writestr("main.js","true;")
PY_FIXTURE
MOVIAN_UI_HOME_CAPTURE_DIR="$out/captures" "$out/bridge-ui" "$root/app/fonts/" "$mode" | tee "$out/result.log"
