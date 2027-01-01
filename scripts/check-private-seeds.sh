#!/usr/bin/env bash
# Optional real Duktape/miniz regression using already available local vendor sources.
set -euo pipefail
cd "$(dirname "$0")/.."
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Set MOVIAN_HOST_PLUGIN_HEADERS to extracted Duktape/miniz sources}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
objects=()
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    "${CC:-cc}" -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$scratch/$source.o"
    objects+=("$scratch/$source.o")
done
"${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -Iapp/src -I"$vendor" \
    tests/private_plugin_catalog.cpp app/src/plugins.cpp app/src/fs.cpp "${objects[@]}" -o "$scratch/catalog"
(cd "$scratch" && python3 - <<'PY_FIXTURE'
from pathlib import Path
import json
import zipfile
seed = Path("app0/assets/plugins/preinstalled")
installed = Path("download0/plugins-v23")
seed.mkdir(parents=True)
installed.mkdir(parents=True)
def archive(path, ident, version, script, icon=""):
    with zipfile.ZipFile(path, "w") as z:
        z.writestr("plugin.json", json.dumps(dict(id=ident, title="Fixture "+ident, version=version,
                   apiversion=2, file="main.js", type="ecmascript", icon=icon)))
        z.writestr("main.js", script)
(seed / "index.txt").write_text("first\nfirst\nshadow\nbroken\nmismatch\n../escape\n")
archive(seed / "first.zip", "first", "1", "while (true) {}", "https://example.invalid/icon.png")
archive(seed / "shadow.zip", "shadow", "1", "throw Error('must never execute on catalog');")
archive(seed / "broken.zip", "broken", "1", "function (")
archive(seed / "mismatch.zip", "different", "1", "true;")
archive(installed / "shadow.zip", "shadow", "2", "true;")
bundled = Path("app0/assets/plugins/local-samples")
bundled.mkdir()
(bundled/"plugin.json").write_text(json.dumps(dict(id="movian-ps5-samples",title="Local samples",
  version="1",apiversion=2,file="plugin.js")))
PY_FIXTURE
timeout 20s ./catalog
)
