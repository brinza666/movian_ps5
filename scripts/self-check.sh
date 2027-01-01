#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"
scratch=$(mktemp -d)
peer_pid=
cleanup() {
    if [[ -n $peer_pid ]]; then wait "$peer_pid" || true; fi
    rm -rf -- "$scratch"
}
trap cleanup EXIT

jobs=${CHECK_JOBS:-${BUILD_JOBS:-4}}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo "CHECK_JOBS must be positive" >&2; exit 2; }
bash -n app/build.sh
python3 tests/stpp_protocol.py
python3 tests/ps5_title_control.py
python3 -B tests/deploy_check.py
python3 -B tests/private_plugin_build.py
node=${MOVIAN_NODE:-node}
command -v "$node" >/dev/null || { echo "Node.js required for plugin checks. Set MOVIAN_NODE." >&2; exit 2; }
"$node" --check app/assets/plugins/host.js
"$node" tests/plugin_rows.js
"$node" tests/plugin_http_callbacks.js
"$node" tests/plugin_kinozal_recent.js
"$node" tests/plugin_iptv.js
"$node" tests/plugin_kvstore.js
"$node" tests/plugin_page_model.js
"$node" tests/plugin_integer_setting.js
if [[ -n ${MOVIAN_HOST_PLUGIN_HEADERS:-} ]]; then
    bash scripts/test-plugin-integer-setting.sh
    bash scripts/test-cookie-bridge-native.sh
    bash scripts/test-temporary-cookie-bridge.sh
    bash scripts/test-iptv-plugin.sh
    bash scripts/test-cookie-bridge-ui.sh
fi

echo "[self-check] Building host fixtures with $jobs jobs"
fixture_make=(make --no-print-directory -f scripts/self-check.mk out="$scratch")
# Start the long, isolated peer timeouts while the rest of the fixtures
# compile. The second make reuses the completed binary in this fresh directory.
if (( jobs > 1 )); then
    "${fixture_make[@]}" -j "$jobs" "$scratch/multi-peer"
    peer_jobs=$(( jobs > 5 ? 5 : jobs - 1 ))
    CHECK_JOBS=$peer_jobs python3 tests/torrent_multi_peer.py "$scratch/multi-peer" > "$scratch/peers.log" 2>&1 &
    peer_pid=$!
    "${fixture_make[@]}" -j "$(( jobs - peer_jobs ))" all
else
    "${fixture_make[@]}" -j 1 all
fi
(mkdir -p "$scratch/plugin-work" && cd "$scratch/plugin-work" && ../plugin-uninstall)
(mkdir -p "$scratch/cookie-work" && cd "$scratch/cookie-work" && ../cookie-bridge)
(mkdir -p "$scratch/profile-work" && cd "$scratch/profile-work" && ../profile-reset)
"$scratch/stpp-server"
timeout 15s python3 tests/listener_ports.py "$scratch/listener-ports"
(mkdir -p "$scratch/discovery-work" && cd "$scratch/discovery-work" && timeout 10s ../network-discovery)
starter=${PS5_STARTER:-$HOME/work/ps5-homebrew-starter}
if [[ -f $starter/kit/tests/test_elevation.cpp ]]; then
    python3 tests/title_access_client.py "$starter" "$scratch" "${CXX:-c++}"
fi
"$scratch/input-file"
"$scratch/plugin-http-native"
"$scratch/plugin-media"
"$scratch/network-posix"
(mkdir -p "$scratch/diagnostics-work/download0" && cd "$scratch/diagnostics-work" && ../diagnostics)
"$scratch/settings-clock"
"$scratch/audio-pacing"
(mkdir -p "$scratch/seek-settings-work" && cd "$scratch/seek-settings-work" && ../settings-seek)
(mkdir -p "$scratch/video-settings-work" && cd "$scratch/video-settings-work" && ../settings-video)
(mkdir -p "$scratch/fs-sort-work" && cd "$scratch/fs-sort-work" && ../fs-sort)
(mkdir -p "$scratch/settings-work" && cd "$scratch/settings-work" && ../torrent-settings)
(cd "$scratch" && ./piece-cache)
if [[ -n $peer_pid ]]; then
    peer_rc=0
    wait "$peer_pid" || peer_rc=$?
    peer_pid=
    cat "$scratch/peers.log"
    (( peer_rc == 0 )) || exit "$peer_rc"
else
    python3 tests/torrent_multi_peer.py "$scratch/multi-peer"
fi
if [[ -n ${MOVIAN_HOST_PLUGIN_HEADERS:-} ]]; then
    "${CXX:-c++}" -std=c++20 -ffunction-sections -fdata-sections -Wl,--gc-sections \
        -DMOVIAN_HAVE_DUKTAPE -DMOVIAN_HOST_PREVIEW -Iapp/src -I"$MOVIAN_HOST_PLUGIN_HEADERS" \
        app/src/plugins.cpp app/src/diagnostics.cpp tests/kinozal_login.cpp -o "$scratch/kinozal-login"
    (cd "$scratch" && ./kinozal-login)
fi
if [[ -n ${MOVIAN_HOST_FFMPEG_DIR:-} && -n ${MOVIAN_MATROSKA_FIXTURE:-} ]]; then
    ffmpeg=$MOVIAN_HOST_FFMPEG_DIR
    "${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
        -DMOVIAN_HAVE_FFMPEG -Iapp/src -I.deps/ffmpeg-ps5/include tests/torrent_matroska.cpp \
        app/src/torrent_stream.cpp app/src/diagnostics.cpp "$ffmpeg/libavformat/libavformat.a" \
        "$ffmpeg/libavcodec/libavcodec.a" "$ffmpeg/libavutil/libavutil.a" -lm -o "$scratch/matroska"
    timeout 25s "$scratch/matroska" "$MOVIAN_MATROSKA_FIXTURE"
fi
# Optional real SMB2/FTP service fixtures, with disposable accounts and data.
if [[ -n ${MOVIAN_HOST_NETWORK_FFMPEG_DIR:-} && -n ${MOVIAN_HOST_SMB2_DIR:-} ]]; then
    package_flags=() package_objects=()
    if [[ -n ${MOVIAN_HOST_PLUGIN_HEADERS:-} ]]; then
        package_flags=(-DMOVIAN_HAVE_DUKTAPE -I"$MOVIAN_HOST_PLUGIN_HEADERS")
        for source in duktape miniz miniz_zip miniz_tinfl miniz_tdef; do
            "${CC:-cc}" -ffunction-sections -fdata-sections -I"$MOVIAN_HOST_PLUGIN_HEADERS" \
                -c "$MOVIAN_HOST_PLUGIN_HEADERS/$source.c" -o "$scratch/$source.o"
            package_objects+=("$scratch/$source.o")
        done
    fi
    "${CXX:-c++}" -std=c++20 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections \
        -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_FFMPEG -DMOVIAN_HAVE_SMB2 "${package_flags[@]}" \
        -Iapp/src -I.deps/ffmpeg-ps5/include -I.deps/smb2-ps5/include tests/network.cpp \
        app/src/network.cpp app/src/network_ftp_server.cpp app/src/fs.cpp app/src/diagnostics.cpp \
        app/src/torrent.cpp app/src/plugins.cpp "${package_objects[@]}" \
        "$MOVIAN_HOST_NETWORK_FFMPEG_DIR/libavformat/libavformat.a" \
        "$MOVIAN_HOST_NETWORK_FFMPEG_DIR/libavcodec/libavcodec.a" \
        "$MOVIAN_HOST_NETWORK_FFMPEG_DIR/libavutil/libavutil.a" \
        "$MOVIAN_HOST_SMB2_DIR/lib/libsmb2.a" -lm -o "$scratch/network"
    "${MOVIAN_NETWORK_TEST_PYTHON:-python3}" tests/network_services.py "$scratch/network"
    if [[ -n ${MOVIAN_HOST_PLUGIN_HEADERS:-} ]]; then
        bash scripts/test-ui-stpp.sh
    fi
fi
