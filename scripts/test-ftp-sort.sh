#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Optional Linux integration test: requires system FFmpeg dev libraries and
# unprivileged user/network namespaces. Never listen on the host network.
set -euo pipefail
cd "$(dirname "$0")/.."
for cmd in unshare ip sysctl pkg-config timeout; do command -v "$cmd" >/dev/null; done
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
read -r -a flags <<< "$(pkg-config --cflags libavformat libavutil)"
read -r -a libs <<< "$(pkg-config --libs libavformat libavutil)"
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -pthread -DMOVIAN_HOST_PREVIEW -DMOVIAN_HAVE_FFMPEG \
    -Iapp/src "${flags[@]}" tests/network_article_sort.cpp app/src/network.cpp \
    app/src/network_ftp_server.cpp app/src/fs.cpp app/src/diagnostics.cpp "${libs[@]}" -o "$scratch/network-sort"
mkdir "$scratch/work"
unshare -Urn bash -ec 'ip link set lo up
    sysctl -qw net.ipv4.ip_local_port_range="20000 30000"
    cd "$1"; timeout 25s "$2"' _ "$scratch/work" "$scratch/network-sort"
