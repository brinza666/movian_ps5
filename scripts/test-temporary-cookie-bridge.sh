#!/usr/bin/env bash
# No network. Real installed synthetic API-v2 plugin routes, mocked HTTP only.
set -euo pipefail
cd "$(dirname "$0")/.."
vendor=${MOVIAN_HOST_PLUGIN_HEADERS:?Set local extracted Duktape/miniz source directory}
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -pthread -DMOVIAN_HOST_PREVIEW -Iapp/src tests/plugin_temporary_session.cpp -o "$scratch/core"
"$scratch/core"
objects=()
for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
    "${CC:-cc}" -ffunction-sections -fdata-sections -I"$vendor" -c "$vendor/$source.c" -o "$scratch/$source.o"
    objects+=("$scratch/$source.o")
done
# Keep actual URL/redirect helpers, rename only the inert host transport.
"${CXX:-c++}" -std=c++20 -DMOVIAN_HOST_PREVIEW -Dhttp_request=fixture_unused_request -ffunction-sections -fdata-sections -Iapp/src -c app/src/plugin_http.cpp -o "$scratch/http-helpers.o"
"${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_DUKTAPE -Iapp/src -I"$vendor" \
    tests/plugin_temporary_session_native.cpp app/src/plugins.cpp app/src/fs.cpp app/src/plugin_html.cpp app/src/settings.cpp \
    app/src/diagnostics.cpp app/src/plugin_media.cpp app/src/torrent.cpp "$scratch/http-helpers.o" "${objects[@]}" -o "$scratch/fixture"
mkdir -p "$scratch/download0" "$scratch/app0/assets/plugins"
cp app/assets/plugins/host.js "$scratch/app0/assets/plugins/"
(
cd "$scratch"
python3 - <<'PY'
import json,zipfile
routes={
    'first':'https://temp.invalid/first','next':'https://temp.invalid/next','explicit':'https://temp.invalid/explicit',
    'legacy':'https://temp.invalid/legacy','cross':'https://other.invalid/cross','port':'https://temp.invalid:443/port',
    'plain':'http://temp.invalid/plain','other-plugin':'https://temp.invalid/other-plugin','redirect':'https://temp.invalid/redirect',
    'legacy-write':'https://other.invalid/legacy-write'
}
for ident,name in [('bridge-a','bridge-a.zip'),('bridge-b','bridge-b.zip'),('KinoZal.TV','kino-qa.zip')]:
    source="var page=require('movian/page');var http=require('movian/http');var service=require('movian/service');service.create('Synthetic',"+json.dumps(ident+":first")+",'video',true);\n"
    for route,url in routes.items():
        headers={'Cookie':'explicit=only'} if route=='explicit' else {}
        assertion="if(!r.headers_lc['set-cookie'])throw new Error('missing legacy cookie header');" if route=='legacy-write' else "if(r.headers_lc['set-cookie']||r.headers_lc['set-cookie2'])throw new Error('unexpected cookie header');"
        source+= "new page.Route("+json.dumps(ident+':'+route)+",function(p){var r=http.request("+json.dumps(url)+",{headers:"+json.dumps(headers)+"});"+assertion+"p.type='directory';p.appendItem('fixture:done','directory',{title:String(r)});});\n"
    if ident=='KinoZal.TV':
        source+="new page.Route('KinoZal.TV:nfilms:',function(p){Date=function(){throw new Error('Date forbidden');};var r=http.request('https://temp.invalid/browse.php?s=&d=2021&w=3');p.type='directory';p.appendItem('fixture:done','directory',{title:String(r)});});\n"
    with zipfile.ZipFile(name,'w') as archive:
        archive.writestr('plugin.json',json.dumps(dict(id=ident,title=ident,version="0.1.3.10" if ident=='KinoZal.TV' else "1",apiversion=2,file="main.js",type="ecmascript")))
        archive.writestr('main.js',source)
PY
timeout 15s ./fixture
)
