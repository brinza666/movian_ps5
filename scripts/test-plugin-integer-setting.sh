#!/usr/bin/env bash
# Real host Duktape/miniz; no network or private plugin files.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Set MOVIAN_HOST_PLUGIN_HEADERS to extracted local Duktape/miniz sources}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
objects=()
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    "${CC:-cc}" -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$scratch/$source.o"
    objects+=("$scratch/$source.o")
done
"${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -Iapp/src -I"$vendor" \
    tests/plugin_integer_setting.cpp app/src/plugins.cpp app/src/fs.cpp app/src/plugin_http.cpp \
    app/src/plugin_html.cpp app/src/diagnostics.cpp app/src/plugin_media.cpp app/src/torrent.cpp "${objects[@]}" -o "$scratch/integer-setting"
(
cd "$scratch"
mkdir -p app0/assets/plugins download0
cp "$root/app/assets/plugins/host.js" app0/assets/plugins/host.js
python3 - <<'PY_FIXTURE'
import json,zipfile
script="""var observed;
var s=new (require('movian/settings').globalSettings)('fixture','Fixture');
s.createInt('buffer','Buffer',20,10,35,10,'s',function(v){observed=v;});
s.createInt('fixed','Fixed',10,10,10,1,'',function(v){if(v!==10)throw Error('wrong');});
require('movian/service').create('Fixture','fixture','video',true);
new (require('movian/page').Route)('fixture',function(p){
  p.appendItem('value:'+String(observed),'directory',{title:typeof observed});
});"""
for ident in ('integer-a','integer-b'):
    with zipfile.ZipFile(ident+'.zip','w') as archive:
        archive.writestr('plugin.json',json.dumps(dict(id=ident,title=ident,version='1',apiversion=2,file='main.js',type='ecmascript')))
        archive.writestr('main.js',script)
PY_FIXTURE
timeout 20s ./integer-setting
)
