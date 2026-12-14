# Visibility: every way to observe the PS5 app

Owner rule (2026-12-14): more independent ways to see what PPSA99456 does means more chances to improve it. Use several per test and record which ones agreed. All console access goes through the PS5Upload MCP (see "PS5 access (mandatory)" in AGENTS.md). Guardrails stay: never open a connection to port 9021 that closes without sending bytes, no etaHEN while kstuff runs (rule under review), only PPSA99456.

Status verified on the console 2026-12-14 06:40 CET (build of 06:38, game category 0). Ranked by trust and cost.

## 1. PS5Upload Remote Play (works, shows video)
Real composited picture including the HEVC test video (checked: /workspace/movian-rp-playback.jpg).
```
rp_session                                  # host null = nothing streaming; one slot per console
rp_start {console:"192.168.10.238"}         # then rp_session shows session id (e.g. 18)
rp_frame {console, max_width:1280}          # image + frame_id + frame_age_ms; HTTP 429 "busy" = retry after ~1.5 s
rp_sequence {console, session:18, steps:[{buttons:["cross"],hold_ms:120,wait_ms:1500}]}   # session is required; pictures only come back if asked, so call rp_frame after
rp_stop {console}                           # release the slot (12-30 s)
```
Navigating the app: Plugins tile = cross on Home; down + r3 opens a plugin row; cross opens folders and plays a video; circle goes back.
Saving a frame from MCP output: the image content item is base64 JPEG in result.content[].data.

## 2. In-app frame grab (works, shows video)
The app writes its own CPU framebuffer (software decoder output is composited into it, so video shows). Independent of Remote Play and of the app category.
- Request: create /download0/movian-frame.request (any content; existence is checked about every 8 frames, then it is deleted).
- Result: /download0/movian-frame.png (640 px wide, uncompressed PNG about 690 KB) and /download0/movian-frame.json written last: {ok, frame (flip counter), grab (count), hash (FNV-1a of the full 1920x1080 frame), width, height, png_width, png_height, png_bytes, uptime_ms, unix}. Same hash twice means an unchanged picture.
- Code: service_frame_request() in app/src/screen.cpp.
```
shell_run {console, cmd:"touch /mnt/sandbox/PPSA99456_000/download0/movian-frame.request"}
shell_run {console, cmd:"cat /mnt/sandbox/PPSA99456_000/download0/movian-frame.json"}
shell_run {console, cmd:"cp /mnt/sandbox/PPSA99456_000/download0/movian-frame.png /data/movian-frame.png"}
files_download {console, src_path:"/data/movian-frame.png", dest_dir:"C:\\Users\\local.dulin.adm\\agent-tools\\frames", kind:"file"}   # folder must exist; then jobs_wait
```
Why the copy: files_write, files_read and files_download refuse /mnt/sandbox paths (path_unsafe / fs_read_path_not_allowed), but shell_run can read and copy them. From the engine PC, copy the PNG to the box with CopyToBox.
shell_run takes one command per call and no ; or | operators.

## 3. STPP mirror from WSL Movian (works, semantic only, no video)
The PS5 app listens on TCP 12000 (see port map). WSL Movian (M7 7.0.273) connected directly and rendered the PS5's page state with its own skin, so it follows navigation (Home tiles, Plugins, Video fixtures list) but does not show the PS5's own look or any video. During playback the mirror still showed the folder list (/workspace/stpp-mirror-playback.png).
```
cat /download0/movian-stpp-port.txt on the console           # actual port (shell_run cat /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt)
bash scripts/stpp-mirror.sh open 192.168.10.238:12000        # starts showtime under WSLg if needed
bash scripts/stpp-mirror.sh shot build/visibility/mirror.png
bash scripts/stpp-mirror.sh close
```
Check the link: ss -tnp dst 192.168.10.238 in WSL shows showtime ESTAB to :12000. Copy the PNG to the box: cp to /mnt/c/Users/local.dulin.adm/agent-tools/ then CopyToBox.
Discovery: unavailable (UDP 42000 bind is denied), so open the URL directly: stpp://192.168.10.238:12000. Bridge fallback (scripts/stpp-bridge-wsl.py and stpp-bridge-relay.ps1) is no longer needed and was never run.

## Sandbox bind map (2026-12-14, from the first full probe; the app now rewrites a small cheap subset to /download0/movian-bindmap.txt once per launch: tcp 0, 8080, 12000, 12001, 12010, 30000, 40000, 42000 and udp 0, 42000)
- TCP bind allowed: ephemeral (0), 1024 to 30000 in every port tried (2000-7000, 8080-8090, 9000, 9001, 9022, 9090, 9100, 10000, 12000, 15000, 19000, 19001, 19100, 20000, 30000). 8080 and 8084 are already in use (errno 48), which also means allowed.
- TCP bind denied (errno 13): 40000 and above in every port tried (40000, 41000, 42000, 42001, 42002, 42010, 42011, 42100, 42111, 42424, 45000, 48644, 50000, 50001, 55000, 60000, 61000, 65000). The cutoff is somewhere between 30000 and 40000 (not narrowed).
- UDP bind: ephemeral allowed; 42000, 42001, 42010 and 50000 denied.
- Listener order in app/src/ui.cpp listen_on_allowed_port(): TCP 12000, 12001-12010, then ephemeral. 42000 and the other 42xxx/50000 ports are no longer tried (denied anyway); 8081 is avoided because PS5LM uses it. Verified 2026-12-14 07:03: the port file says 12000 and WSL Movian is ESTAB to 192.168.10.238:12000 (/workspace/stpp-mirror-12000.png).
Probing is bind() inside the app only; nothing connects out.

## 4. Logs: klog, logs_recent, app log files
```
logs_recent {limit:50}                                                    # engine log
shell_run {console, cmd:"klog -n 16384"}                                  # kernel/app stderr
shell_run {console, cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log"}
shell_run {console, cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt"}
console_ui_state {console}                                                # focus, running title
processes_list {console}                                                  # PID changes mean a restart
```

## 5. PS5Upload FPS sampler (untried)
api_request GET /api/ps5/hw/fps {query:{addr:"192.168.10.238"}} starts the sampler (state "starting" first); /api/ps5/hw/fps/capture/start and /stop record samples.

## 6. PS5_DevLoop (viable, not deployed)
https://github.com/griches/PS5_DevLoop (GPL-3.0). Resident payload on TCP 9112 plus tools/ps5loop.py. Tested by its author on firmware 13.60 only. Gives a virtual DualSense, "grab" (the title's own frame, needs a hook; our in-app frame grab is a simpler version of it) and "shot" (system screenshot via a held Create button). No logs, no video, no hot reload. Builds with our SDK: /home/brinza/work/PS5_DevLoop/build/ps5loop.elf.
- Send it with PS5Upload payloads_send. "ps5loop.py load" opens a plain connection to the loader port, so do not use it.
- It disconnects the real controller while it holds the pad.

## 7. Remote Play Unlock (not needed now)
Remote Play already shows the app on category 0. Kept for reference: https://github.com/earthonion/remoteplay_unlock patches SceRemotePlay in memory (firmware 3.20, 9.60, 10.01, 12.00, 12.40, 12.70, 13.60). Send with payloads_send.

## 8. HDMI capture (last resort)
Capture card plus OBS with HDCP disabled on the PS5. Shows the real output including hardware-decoded video. Needs the user at the machine.
