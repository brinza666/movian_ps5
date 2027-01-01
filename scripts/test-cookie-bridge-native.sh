#!/usr/bin/env bash
# Real native host catalog/miniz/Duktape, disposable synthetic package records.
set -euo pipefail
cd "$(dirname "$0")/.."
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Set local extracted Duktape/miniz source directory}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
objects=()
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    "${CC:-cc}" -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$scratch/$source.o"
    objects+=("$scratch/$source.o")
done
"${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -Iapp/src -I"$vendor" \
    tests/plugin_cookie_bridge_native.cpp app/src/plugins.cpp app/src/fs.cpp app/src/plugin_http.cpp \
    app/src/plugin_html.cpp app/src/diagnostics.cpp app/src/plugin_media.cpp app/src/torrent.cpp "${objects[@]}" -o "$scratch/bridge"
(
cd "$scratch"
mkdir -p download0 app0/assets/plugins
python3 - <<'PY_FIXTURE'
import json,zipfile
for ident in ('bridge-a','bridge-b'):
    with zipfile.ZipFile(ident+'.zip','w') as archive:
        archive.writestr('plugin.json',json.dumps(dict(id=ident,title=ident,version="1",apiversion=2,file="main.js",type="ecmascript")))
        archive.writestr('main.js',"true;")
PY_FIXTURE
timeout 15s ./bridge
)
