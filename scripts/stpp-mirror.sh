#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# STPP screen mirror: WSL Movian (M7 7.0.273) renders the PS5 Movian's UI from its property tree.
# See docs/VISIBILITY.md section 2. Never touches port 9021.
#
#   scripts/stpp-mirror.sh open  [HOST[:PORT]]   start showtime if needed, open stpp://HOST:PORT (default 192.168.10.238:12000)
#   scripts/stpp-mirror.sh shot  [OUT.png]       screenshot the Movian window (default build/visibility/stpp-mirror-<ts>.png)
#   scripts/stpp-mirror.sh close                 stop the WSL showtime this script started
#   scripts/stpp-mirror.sh status                viewer HTTP port
#
# Direct mode needs the PS5 app listening on TCP 12000 (see /download0/movian-stpp-port.txt). The local viewer HTTP port 42000 is stock Movian and unrelated. Under the media category the bind fails
# (errno 13), so use the outbound bridge instead: see docs/VISIBILITY.md "STPP bridge fallback".
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
env_show=(DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 XDG_RUNTIME_DIR=/run/user/1000)
viewer_port() { ss -ltnp 2>/dev/null | awk '/"showtime"/ && /0.0.0.0:/ {n=split($4,a,":"); if (a[n]!=2121) {print a[n]; exit}}'; }
cmd=${1:-status}; shift || true
case $cmd in
  open)
    target=${1:-192.168.10.238:12000}
    [[ $target == *:* ]] || target=$target:12000
    if [[ -z $(viewer_port) ]]; then
      mkdir -p "$root/build/visibility"
      env "${env_show[@]}" nohup /usr/bin/showtime >"$root/build/visibility/showtime.log" 2>&1 &
      echo $! >"$root/build/visibility/showtime.pid"
      for _ in $(seq 1 30); do [[ -n $(viewer_port) ]] && break; sleep 1; done
    fi
    port=$(viewer_port); [[ -n $port ]] || { echo "showtime did not start" >&2; exit 1; }
    curl -s -m 5 -o /dev/null "http://127.0.0.1:$port/api/open?url=stpp://$target"
    echo "viewer :$port -> stpp://$target"; sleep 3 ;;
  shot)
    mkdir -p "$root/build/visibility"
    out=${1:-$root/build/visibility/stpp-mirror-$(date +%Y%m%d-%H%M%S).png}
    win_tmp=$(powershell.exe -NoProfile -Command 'Write-Output $env:TEMP' | tr -d '\r')
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w "$root/scripts/wslg-shot.ps1")" -Out "$win_tmp\\stpp-mirror.png" | tr -d '\r'
    cp "$(wslpath -u "$win_tmp")/stpp-mirror.png" "$out"; echo "$out" ;;
  status)
    port=$(viewer_port); [[ -n $port ]] || { echo "viewer not running"; exit 1; }
    echo "viewer :$port" ;;
  close)
    if [[ -f $root/build/visibility/showtime.pid ]]; then kill "$(cat "$root/build/visibility/showtime.pid")" 2>/dev/null || true; rm -f "$root/build/visibility/showtime.pid"; fi ;;
  *) echo "usage: $0 open|shot|close|status" >&2; exit 2 ;;
esac
