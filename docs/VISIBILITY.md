# Visibility: every way to observe the PS5 app

Owner rule (2026-12-14): more independent ways to see what PPSA99456 does means more chances to improve it. Use several per test and record which ones agreed. All console access goes through the PS5Upload MCP (see "PS5 access (mandatory)" in AGENTS.md). Guardrails stay: never touch port 9021, no etaHEN while kstuff runs, only PPSA99456.

Ranked by cost and trust. Status is as of 2026-12-14 06:30 CET.

## 1. PS5Upload Remote Play: rp_session, rp_start, rp_frame, rp_wait
Shows the real composited picture. Black while the app is a media app (category 65536); expected to work once the title is registered with category 0 (param.json already says 0, but the title must be re-registered or remounted, and this is not yet confirmed).
```
engine_status, then rp_session {console}      # is anything streaming? one slot per console
rp_start {console}                            # only if rp_session shows host null
rp_frame {console}                            # image + frame_id + frame_age_ms
rp_wait {console, until:"change"}             # picture after the next change
rp_stop {console}                             # release the slot when done
```
A growing frame_age_ms means the stream stalled. A frame_id that moves with a black picture is the media-app blackout. If still black on category 0, try item 7.

## 2. STPP mirror from WSL Movian (semantic mirror)
The WSL Movian (M7 7.0.273) renders the remote app's UI locally from its property tree (docs/STPP_V60_NATIVE.md). It shows pages, rows, settings, playback state and logs. It does not show decoded video pixels. Tested on the host harness (screenshot /workspace/stpp-mirror-host.png); NOT yet tested against the PS5.
Direct mode needs the app to listen on 42000 (log line "[movian-stpp] listen=1"). Today the log shows "listen=0 ... STPP bind: 13".
```
bash scripts/stpp-mirror.sh open 192.168.10.238:42000
bash scripts/stpp-mirror.sh shot build/visibility/mirror.png     # WSLg window via scripts/wslg-shot.ps1
bash scripts/stpp-mirror.sh close
```
Bridge fallback (no bind needed; the app dials out, remote_control=1 required):
1. WSL: python3 scripts/stpp-bridge-wsl.py 48644 42000 600 &   (needs showtime running)
2. Windows: powershell -NoProfile -File scripts\stpp-bridge-relay.ps1 -Listen 192.168.10.115 -Port 42111
3. PS5Upload files_write the exact bytes "PPSA99456\n192.168.10.115\n42111\n" to /mnt/sandbox/PPSA99456_000/download0/movian-stpp-bridge.request (the app polls about every 5 s and deletes it).
Bridge scripts are untested as written; tests/stpp_outbound.py is the proven variant.

## 3. Logs: klog, logs_recent, app log files
```
logs_recent {limit:50}                                                    # engine log
shell_run {console, cmd:"klog -n 16384"}                                  # kernel/app stderr
shell_run {console, cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log"}
shell_run {console, cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt"}
shell_run {console, cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/remote-diagnostics.log"}
console_ui_state {console}                                                # focus, running title
processes_list {console}                                                  # PID changes mean a restart
```
shell_run takes one command and no shell operators like ; or |. Run one call per command.

## 4. PS5Upload FPS sampler (untried)
api_request GET /api/ps5/hw/fps {query:{addr:"192.168.10.238"}} starts the sampler (state "starting" first); /api/ps5/hw/fps/capture/start and /stop record samples. Useful to prove frames are being flipped regardless of what Remote Play shows.

## 5. In-app frame endpoint (TODO, design)
Goal: a picture and counters from the app itself, independent of Remote Play and the media category.
- Poll a request file in /download0 (exact bytes, e.g. "PPSA99456\n"), like the existing movian-pixels.request and movian-stpp-test.request fixtures.
- On a request, from the UI thread after draw: write /download0/shots/frame-<n>.png (downscaled, e.g. 480x270, from screen::pixels(), 0xAABBGGRR) and /download0/shots/frame-<n>.json with frame counter, FNV-1a hash of the full frame (same hash as screen.cpp's seek test), time, current page url, playback position and decoder counters.
- Delete the request file when done. Keep at most 8 shots.
- Read with files_read or files_download. Then also expose the same numbers as STPP properties (e.g. debug/frame) so the WSL mirror can subscribe.
- Existing pieces: screen::write_ppm, screen::pixels() (host preview only), the /app0/movian-pixels.request hook that dumps /download0/movian-pixels.ppm at the first flip.
Video frames from the hardware decoder do not pass through the CPU framebuffer, so a decoder-side frame hash (see avdec::with_picture) is a separate field.

## 6. PS5_DevLoop (viable, not deployed)
https://github.com/griches/PS5_DevLoop (GPL-3.0). Resident payload on TCP 9112 plus tools/ps5loop.py. Tested by its author on firmware 13.60 only. Gives a virtual DualSense, "grab" (the title's own frame, about 1 s, needs a small hook in the title) and "shot" (system screenshot via a held Create button, about 3 s). No logs, no video, no hot reload. Builds with our SDK: /home/brinza/work/PS5_DevLoop/build/ps5loop.elf.
- Send it with PS5Upload payloads_send. Do NOT use "ps5loop.py load": it connects to port 9021.
- Integration: separate payload plus the item 5 hook (its grab contract is: the title unlink()s a request file, then writes a picture into a folder). Add a titles.json entry for PPSA99456.
- It disconnects the real controller while it holds the pad. Say so in the cycle notes.

## 7. Remote Play Unlock (if item 1 stays black on category 0)
https://github.com/earthonion/remoteplay_unlock patches SceRemotePlay in memory; supports firmware 3.20, 9.60, 10.01, 12.00, 12.40, 12.70 and 13.60. It refuses unknown firmware. Our firmware is not confirmed (hw_info kernel_fw_version is 0). Send with PS5Upload payloads_send; never nc to 9021.

## 8. HDMI capture (last resort)
Capture card plus OBS with HDCP disabled on the PS5. Shows the real output including decoded video. Needs the user at the machine.
