#!/usr/bin/env bash
# Synthetic local mock HTTP only, actual catalog and bundled API-v2 plugin.
set -euo pipefail
cd "$(dirname "$0")/.."
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Use existing local Duktape/miniz source directory}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
objects=()
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    "${CC:-cc}" -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$scratch/$source.o"
    objects+=("$scratch/$source.o")
done
"${CXX:-c++}" -std=c++20 -DMOVIAN_HOST_PREVIEW -Dhttp_request=fixture_unused_request -ffunction-sections -fdata-sections -Iapp/src -c app/src/plugin_http.cpp -o "$scratch/http-helpers.o"
"${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -Iapp/src -I"$vendor" \
    tests/plugin_iptv_native.cpp app/src/plugins.cpp app/src/fs.cpp app/src/plugin_html.cpp app/src/settings.cpp \
    app/src/diagnostics.cpp app/src/plugin_media.cpp app/src/torrent.cpp "$scratch/http-helpers.o" "${objects[@]}" -o "$scratch/fixture"
mkdir -p "$scratch/download0" "$scratch/app0/assets/plugins"
cp -a app/assets/plugins/local-samples "$scratch/app0/assets/plugins/"
cp app/assets/plugins/host.js "$scratch/app0/assets/plugins/"
(cd "$scratch"; timeout 15s ./fixture)
