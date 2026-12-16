# Movian PS5 playback worktree

Port Movian playback and the verified desktop behavior to the native PS5 test title.
At project chat start report provider, model, local date, host and build OS from session metadata. Mark an undisclosed exact model unknown. Update the report if the provider or model changes.


## Ports (mandatory, 2026-12-15)

Full notes and evidence: [docs/PS5-PORT-BINDING.md](docs/PS5-PORT-BINDING.md). Do not re-measure 42000; it is settled.

- Listen only on TCP/UDP 1024-30000. Ports >= 40000 (including Movian's classic 42000/42001) return errno 13 (EACCES) in the PPSA99456 title sandbox, before AND after the etaHEN lift. The lift (/download0/etahen_jailbreak) does not open high ports; do not retry it for that purpose.
- Port map: STPP/remote control TCP 12000 -> 12001-12010 -> ephemeral (port file /download0/movian-stpp-port.txt); remote diagnostics TCP 12020 (was 42001); built-in FTP TCP 7777 (keep <= 30000). Bind 0.0.0.0.
- Discovery: keep the outgoing STPP query to 239.255.255.250:42000 from an ephemeral socket. Answering discovery on UDP 42000 is impossible in-title; use stpp://192.168.10.238:12000. A UDP-42000 responder payload or etaHEN IPC (127.0.0.1:9028) elevation is optional research after P1 playback, not now.
- Do not use ports owned by other tools on this console: 1337, 2121, 2159, 2323, 3232, 8080, 8081, 9020, 9021, 9028, 9081, 9090, 9120, 10101, 12800.
- Changing a default port means changing all of: the constant (ui.cpp listen_on_allowed_port, diagnostics.hpp port, network.hpp ftp_port), UI strings, log_bind_matrix probes, host clients/tests (scripts/stpp-*.sh/.py/.ps1, tests/diagnostics_outbound.py, E:\ps5-tools watch-dashboard.py), docs (this section, PS5-PORT-BINDING.md, STATUS.md, README.md, skill mirrors) and E:\ps5-tools\PRIORITIES.md.
- Verify only by reading /mnt/sandbox/PPSA99456_000/download0/movian-bindmap.txt (0 ok, 48 allowed but taken, 13 denied) and movian-stpp-port.txt through the PS5Upload MCP, or by a real STPP/diagnostics session. No Test-NetConnection, nc -z or bare TCP opens, never against 9021.
- Remaining port work (docs/PS5-PORT-BINDING.md Addendum): no >= 40000 title listener is left; clamp the FTP port setting to 1024..30000 (network.cpp:261, ui.cpp:5013/5019). Optional after P1 playback, one cycle each: announce-only discovery from an ephemeral UDP socket (byte 21=3, port 12000), a payload bind experiment for 42000, etaHEN IPC 9028. Never probe random 40000+ ports.

## Current state and evidence

M1 passed on the console. The resolver returned `ntoa=0` for `example.com` and the opt-in access check reported `enabled=1 dropped=1 acknowledged=1 data_open=1 status=5`. Preserve [DNS evidence](docs/M1_DNS_PROBE.md) and [access evidence](docs/M1_SANDBOX.md). The PS5 torrent path uses `sceNetResolver`. The earlier bind failure in [v64](docs/STPP_V64_CONSOLE.md) predates M1.

Choose the next unfinished acceptance test from [status](docs/STATUS.md), [plan](docs/PORTING_PLAN.md) and [specification](SPEC.md). Several tests or fixes may run together when that is faster. M1 alone does not establish a successful HTTP fetch, torrent playback or STPP round trip. Check [the port log](docs/PORT_LOG.md) and [handoff](docs/PLAYBACK_TEST_HANDOFF.md) for prior results. Treat saved plans and dated restrictions as history.

Use installed WSL desktop Movian and REA observations for behavior. Record the build, action and evidence location. Treat uncovered behavior as unverified. Movian is open source (GPL): you may consult and reuse upstream andoma/movian source, keeping license notices (see Development mode below). For BitTorrent use [YouROK/TorrServer](https://github.com/YouROK/TorrServer) and its pinned server dependencies. Record the release and source paths used.

## Authority and three guardrails

Building and rebuilding are always allowed and expected. The owner authorizes all PS5Upload MCP, HTTP API and CLI operations needed on `192.168.10.238`, including payloads, deployment, app lifecycle, remote shell, logs, screenshots and controller input.

1. Never open a connection to 192.168.10.238:9021 that closes without sending bytes. Port checks like Test-NetConnection, nc -z and /dev/tcp wedge the stock elfldr permanently (ps5upload #344/#345, per ps5upctl). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send.
2. Check `processes_list` or `ps5upctl pm processes` before launching payloads. etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
3. Scope destructive tests to `PPSA99456`. Preserve production `PPSA99455`, unrelated titles, saves and system partitions. Keep commits local and never force-push.

## Skills and layout

Read the skill for the task. All three live under `.agents/skills`. Open the linked file directly if the client did not discover it.

- [movian-ps5-port](.agents/skills/movian-ps5-port/SKILL.md) covers port requirements and evidence.
- [movian-ps5-dev-loop](.agents/skills/movian-ps5-dev-loop/SKILL.md) covers host tests, build, deployment, launch, runtime verification and local commits.
- [ps5upload-ops](.agents/skills/ps5upload-ops/SKILL.md) covers the clients, shell, files, apps, payloads, diagnostics and Remote Play.

Windows host `DESKTOP-NS763PI` uses PowerShell 5.1. The WSL2 checkout is `/home/brinza/work/movian_ps5` in Ubuntu-24.04, user `brinza`, branch `test/native-playback`. Edit through `\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5`. Run Git in WSL. Native sources are under `app/src`, packaging in `app/build.sh`, host checks in `scripts` and acceptance records in `docs`.

## Build and verify

Check the branch, index, working changes and saved builds first. Preserve existing edits and keep the last working package hashes. Run cmd wrappers from a drive letter. Use `&&` only inside the quoted Bash argument in PowerShell 5.1.

```powershell
Set-Location -LiteralPath 'E:\ps5-tools'
wsl -d Ubuntu-24.04 -u brinza -- bash -lc 'cd /home/brinza/work/movian_ps5 && git status --short --branch && git diff --cached --stat && git diff --stat && git log -5 --oneline'
& .\movian-build.cmd
$rc = $LASTEXITCODE
Get-Content -LiteralPath '.\logs\build-status.json'
if ($rc -ne 0) { throw "Build failed with exit $rc" }
& .\ps5upctl.cmd --addr 192.168.10.238 status
& .\ps5upctl.cmd --addr 192.168.10.238 focus
```

`movian-build.cmd build-only` speeds iteration. The full command runs `bash scripts/self-check.sh` and `bash app/build.sh` with both SDK variables and `BUILD_JOBS=4`. A green build (build-only is fine) is enough before deploying; the full self-check is optional during development. Outputs are `build/app/PPSA99456/eboot.bin` and `build/app/PPSA99456.zip`. Title access may be enabled for tests. A fresh test profile is authorized at any time, no backup needed.

Follow the [deployment steps](.agents/skills/movian-ps5-dev-loop/SKILL.md#deploy-the-tested-build). Use MCP at `http://127.0.0.1:19113/mcp`. Set `console` to `192.168.10.238` on console tools.

1. Stop the running test title with `games_stop` and confirm exit. Use `upload_file` to replace `/data/homebrew/PPSA99456/eboot.bin` or `upload_dir` for the full folder. Check `jobs_wait` and the deployed file.
2. Call `games_launch` with `title_id=PPSA99456`. Check focus and fresh logs even if the launch reply times out.
3. The app sees `/download0`. From the helper use `shell_run` with `tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log`. Check `movian-dns.txt` in the same folder, `ps5upctl.cmd --addr 192.168.10.238 klog` and a fresh `rp_frame`.

Remote Play is now expected to show the picture because the app uses the game category (applicationCategoryType 0). A black Remote Play frame is a real problem to investigate (category, deploy, re-registration), not an expected limitation. Verify video and audio with rp_frame and also with on-console logs and decoder/renderer stats (hardware frames, PCM frames, drops); an HDMI capture card with HDCP disabled is a last resort. Record host results, console evidence and remaining checks separately. Keep user data, credentials, private tracker URLs and tokens out of logs and commits. Commit verified work locally with evidence. For handoff include checkout, changed paths, last working package and hashes, exact results and next open test.

## Development mode (owner decision 2026-12-14)

DEVELOPMENT MODE (owner decision 2026-12-14; it outranks every softer or older caution in this file and in the skills; only the absolute guardrails below still apply)
- Speed and visible progress beat caution. Movian PS5 is not public and this is the owner's work setup, so consumer-facing caveats do not matter and breaking or messing things up is acceptable.
- Use the GAME app category: app/sce_sys/param.json has applicationCategoryType 0 and no contentBadgeType. The media category (65536) blacks out Remote Play (content protection) and the sandbox denies TCP bind from 40000 up, so STPP listens on TCP 12000. Game-category side effects (the app is closed instead of suspended when another game starts, more memory, faster decode) are ignored. Do not switch back to 65536 during development.
- Do whatever unblocks testing: relaunch, kill, reinstall or re-register PPSA99456 as often as needed, change system-side settings on this dev PS5, try payloads through PS5Upload, deploy after every green build without asking, add temporary debug code and logging, enable title access and diagnostics for tests. build-only is enough for fast iteration.
- Do not spend cycles on hypothetical risks, extra offline verification or fixture-only steps when a real console result is a few minutes away. Prefer seeing real results on the console.
- Several ways to see what the PS5 is doing, use all that help: rp_frame (Remote Play now works with the game category), klog and helper logs, STPP remote control from the WSL Movian (it mirrors the UI), PS5_DevLoop-style frame debug calls (https://github.com/griches/PS5_DevLoop), HDMI capture as a last resort.
- Real Movian source: Movian is open source (GPL). You may consult and reuse upstream Movian source (andoma/movian); keep license notices (GPL headers, NOTICE.md, docs/CREDITS.md). The old black-box-only rule is dropped.
ABSOLUTE GUARDRAILS (owner, unchanged by development mode):
- Never open a connection to 192.168.10.238:9021 that closes without sending bytes. Port checks like Test-NetConnection, nc -z and /dev/tcp wedge the stock elfldr permanently (ps5upload #344/#345, per ps5upctl). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send.
- etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
- Keep all tests and deploys scoped to PPSA99456; never touch PPSA99455.
- Never push to GitHub automatically.

## Owner priorities (2026-12-13)

These outrank the generic next-test choice above. Full text: `E:\ps5-tools\PRIORITIES.md` (also injected into every orchestrator prompt).

1. **Magnet and torrent playback from plugin selection.** A torrent-site plugin such as kinozaltv or RuTor.org lists folders; inside a release folder is a `.torrent` file or magnet link; selecting it must play directly (`torrent:`, `torrent:browse:`, `torrent:video:`, `magnet:` URIs, file list, video pick, streaming, seek). Cover both an http(s) `.torrent` URL fetched with the site's stored login cookie and a `magnet:` URI. Verify the full browse, folder, item, play flow, not only synthetic torrents.
2. **Persistent plugin login and cookies across restarts.** Store plugin credentials (keyring) and the HTTP cookie jar (name, domain, path, value, expiry) on disk in the app data path and restore them on start, so a site stays logged in after the title is stopped and relaunched. Never log or commit credentials or cookie values.
3. **Real Movian in WSL is the primary reference.** Package `showtime` (Movian M7 7.0.273, `/usr/bin/showtime`, resources `/usr/share/showtime`) runs under WSLg: `DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 XDG_RUNTIME_DIR=/run/user/1000 /usr/bin/showtime`. Evidence sources: debug log `~/.cache/movian/log/movian-0.log` (HTTP traces, plugin and torrent activity) and state `~/.hts/showtime/` (`settings/httpcookies`, `settings/keyring`, `plugins/`, `installedplugins/`). Install and exercise real plugins, read their JavaScript (the plugin API contract), observe login, cookie persistence, torrent folder listing and playback, then reproduce that behaviour natively and compare logs. Back up `~/.hts` before experiments and close the app afterwards. Observed behaviour stays the primary evidence, but upstream Movian source may now be consulted and reused (see Development mode). Record build, action and evidence for each decision.


## TANDEM / LOCKS - mandatory (2026-12-16)

Applies to every agent in the loop: Grok (architect/executor), Codex, the LOCAL opencode implementer and the LOCAL tandem sidekick.

1. Leases arbitrate who may act. Lease files: E:\ps5-tools\locks\ps5.lock (PS5 actions) and E:\ps5-tools\locks\repo.lock (repo writes, build, commit). The orchestrator acquires and renews them for the agent it runs; expired or dead-PID leases are reclaimed by the orchestrator only. Never create, edit or delete a lock file yourself. Status: powershell -File E:\ps5-tools\tandem-locks.ps1 -Action status.
2. Only the lease holder may touch the PS5 or write the repo. Without the ps5 lease you may only make read-only PS5Upload status calls; without the repo lease you may not edit, build in, commit or reset the main worktree.
3. The tandem sidekick only observes: it reads logs, makes read-only PS5Upload calls, builds only in its own worktree (/home/brinza/work/movian_ps5-sidekick via E:\ps5-tools\sidekick-build.sh) and writes only E:\ps5-tools\logs\sidekick-notes.md. It never commits, deploys, uploads, launches, kills, reboots or otherwise mutates the PS5, and never edits files the online agent works on.
4. All PS5 access goes through the one PS5Upload MCP at http://127.0.0.1:19113/mcp. No own shell, ssh, ftp, sockets, curl or scripts to the PS5, and no bare TCP probes to 192.168.10.238:9021.
5. Title PPSA99456 only. Never touch, install over or launch PPSA99455.
6. Executors do not run git commit, amend, push, reset, checkout or stash; the orchestrator commits locally after a green build. Nothing is pushed.
7. opencode is always started with --standalone.

## PS5 access (mandatory)

Owner rule (2026-12-14): every PS5 interaction goes through the PS5Upload agent tools, meaning the `ps5upload` MCP server at `http://127.0.0.1:19113/mcp` (188 tools). This covers deploys, launch and stop of `PPSA99456`, logs and klog, file transfer, screenshots and Remote Play frames, and console status. Do not use ad-hoc `curl`, `Invoke-RestMethod`, `Invoke-WebRequest` or direct HTTP calls to the engine for these when an MCP tool exists.

- At the start of any console work, call `engine_status`, then `engine_events_recent`. Pass `"console":"192.168.10.238"` on every tool that accepts a console.
- Tool names by client: Codex `mcp__ps5upload__<tool>`, Grok `ps5upload__<tool>`, OpenCode `ps5upload_<tool>` or `tools.ps5upload.<tool>` in code mode.
- Use `ps5upctl` only when no MCP tool covers the operation, or the MCP call itself fails. Write down why in the cycle evidence (docs/STATUS.md or the DONE/FAILED reply).
- Most useful tools: `engine_status`, `engine_events_recent`, `engine_version`, `logs_recent`, `consoles_status`, `consoles_readiness`, `processes_list`, `console_ui_state`, `games_installed`, `games_stop`, `games_launch`, `upload_file`, `upload_dir`, `jobs_wait`, `jobs_get`, `files_list`, `files_stat`, `files_read`, `files_write`, `files_hash`, `files_download`, `shell_run`, `rp_session`, `rp_start`, `rp_frame`, `rp_input`, `rp_stop`, `console_pad`, `payloads_list`, `payloads_send`, `payloads_launch`, `api_catalog`, `api_describe`, `api_request`. For klog use `shell_run` with `klog -n 16384`. For anything else, look it up with `api_catalog`.

### SEEING THE SCREEN

(verified 2026-12-14, details and more options in docs/VISIBILITY.md). After every deploy look at the screen with at least one of these; use two when something looks wrong.
1. Remote Play (shows video, game category): rp_session; if host is null call rp_start {console:"192.168.10.238"}; rp_frame {console, max_width:1280} (HTTP 429 busy means retry in about 1.5 s; frame_age_ms must stay small); to press buttons call rp_sequence {console, session:<id from rp_session>, steps:[{buttons:["cross"],hold_ms:120,wait_ms:1500}]} and then rp_frame; rp_stop when finished.
2. In-app frame grab (shows video, works without Remote Play): shell_run {console, cmd:"touch /mnt/sandbox/PPSA99456_000/download0/movian-frame.request"}, wait 1 s, shell_run cmd:"cat /mnt/sandbox/PPSA99456_000/download0/movian-frame.json" (frame counter, hash, timestamp), shell_run cmd:"cp /mnt/sandbox/PPSA99456_000/download0/movian-frame.png /data/movian-frame.png", then files_download {src_path:"/data/movian-frame.png", dest_dir:<an existing folder on the engine PC>, kind:"file"} and jobs_wait; open the 640 px PNG. files_write, files_read and files_download refuse /mnt/sandbox paths (path_unsafe, fs_read_path_not_allowed), so always create the request with shell_run touch and copy with shell_run cp. shell_run takes one command per call, no semicolons or pipes.
3. STPP mirror (shows the UI only, never video): the app listens on TCP 12000 (fallbacks 12001-12010, then ephemeral; the real port is in /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt; the sandbox denies TCP 40000 and above and UDP 42000, so there is no discovery). From WSL: bash scripts/stpp-mirror.sh open 192.168.10.238:12000; bash scripts/stpp-mirror.sh shot build/visibility/x.png; bash scripts/stpp-mirror.sh close.
4. Logs: shell_run cmd:"klog -n 16384"; shell_run cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log" (also movian-dns.txt); logs_recent; engine_events_recent; console_ui_state; processes_list (a changed PID means the app restarted).
5. PS5Upload MCP is mandatory for all of this: start every console session with engine_status, then engine_events_recent. ps5upctl only as a noted fallback.

Ways to observe the app (Remote Play frame, STPP mirror from WSL Movian, klog and app logs, in-app frame endpoint, PS5_DevLoop, HDMI capture) are ranked with exact commands in [docs/VISIBILITY.md](docs/VISIBILITY.md). Use more than one per test and record which agreed.

The three guardrails in "Authority and three guardrails" stay in force unchanged:
1. Never open a connection to 192.168.10.238:9021 that closes without sending bytes. Port checks like Test-NetConnection, nc -z and /dev/tcp wedge the stock elfldr permanently (ps5upload #344/#345, per ps5upctl). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send.
2. Check `processes_list` or `ps5upctl pm processes` before launching payloads. etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
3. Scope destructive tests to `PPSA99456`. Preserve production `PPSA99455`, unrelated titles, saves and system partitions. Keep commits local and never force-push.
