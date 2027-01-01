#!/usr/bin/env bash
# Read-only host check. Console health belongs to PS5Upload MCP.
set -euo pipefail

failed=0
check() {
    if "$@" >/dev/null 2>&1; then
        printf 'OK    %s\n' "$*"
    else
        printf 'FAIL  %s\n' "$*" >&2
        failed=1
    fi
}
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
check test -x "${PS5_PAYLOAD_SDK:-$HOME/.ps5-starter/ps5-payload-sdk}/bin/prospero-lld"
check test -f "${PS5_STARTER:-$HOME/work/ps5-homebrew-starter}/kit/tools/build.sh"
for lib in avformat avcodec avutil swresample swscale; do
    check test -f "$root/.deps/ffmpeg-ps5/lib/lib$lib.a"
done
if [[ -x ${MOVIAN_TOOLS_DIR:-$HOME/ps5-tools}/movian-build.sh ]]; then
    check command -v podman
    check podman image exists movian-ps5-sdk:ubuntu24.04
    check test -x "${MOVIAN_NODE:-$HOME/.local/share/mise/installs/node/latest/bin/node}"
    check command -v flock
else
    for cmd in clang-18 make ninja rsync flock python3 "${MOVIAN_NODE:-node}"; do check command -v "$cmd"; done
    if [[ ${USE_CCACHE:-1} != 0 ]]; then check command -v ccache; fi
fi
echo "For console status use PS5Upload MCP engine_status, engine_events_recent and consoles_status with the explicit target."
exit "$failed"
