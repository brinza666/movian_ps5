---
name: movian-ps5-port
description: Port Movian to PS5 as a native ShadowMountPlus title, tested as PPSA99456 with production PPSA99455 preserved, following VLC for PS5. Use when building, deploying, or extending Movian on this workstation; when the user mentions movian_ps5, PPSA99455, PPSA99456, movian-go on PS5, or the VLC-style rewrite.
---

# Movian PS5 port

## Load first

1. `AGENTS.md` - authority and the three guardrails
2. `docs/STATUS.md` - do not contradict this table
3. `docs/NEW_SESSION.md` - workstation facts, first commands
4. `docs/ARCHITECTURE.md` - native title, not Go, not 9021
5. `docs/PORTING_PLAN.md` - current phase and done-when
6. `docs/M7_CAPABILITIES.md` - official M7 (live WSL 7.0.273 + Android 7.0.288)

Related skills: [movian-ps5-dev-loop](../movian-ps5-dev-loop/SKILL.md) for build, deploy and verify; [ps5upload-ops](../ps5upload-ops/SKILL.md) for PS5Upload MCP, shell, payloads and logs.

Checkout: `/home/brinza/work/movian_ps5` in WSL Ubuntu-24.04 (user `brinza`), branch `test/native-playback`. Windows view: `\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5`.
Remote: https://github.com/brinza666/movian_ps5 (do not push unless asked)
Console: `192.168.10.238`

## Verified state (Milestone 1, 2026-12-12)

- DNS: `sceNetResolver` resolved `example.com` on the console (`ntoa=0`). Evidence: `docs/M1_DNS_PROBE.md`.
- Sandbox access: the opt-in lift reported `enabled=1 dropped=1 acknowledged=1 data_open=1 status=5`. Evidence: `docs/M1_SANDBOX.md`.
- Not yet shown: a successful HTTP fetch, torrent playback or an STPP round trip. Pick the next unfinished acceptance test from `docs/STATUS.md`.
- The older "no sandbox lift" and v60-v64 notes in `docs/STATUS.md` and `docs/STPP_V64_CONSOLE.md` are history, not restrictions.

## Non-negotiable

- Ship a **folder title**. Test builds go to `build/app/PPSA99456` and deploy to `/data/homebrew/PPSA99456`. Production `PPSA99455` is preserved.
- Build in **WSL Ubuntu 24.04** with `bash app/build.sh` (or `E:\ps5-tools\movian-build.cmd` from Windows). Building and rebuilding are always allowed.
- Use public **ps5-payload-sdk**, never Sony's proprietary SDK.
- Do not mark FFmpeg / torrent / plugins **done** unless the live `app/` binary does it.
- Do not `go build` movian-go for the console. Read it as a spec.
- Bare connects to 192.168.10.238:9021 that close without sending bytes (nc -z, /dev/tcp, Test-NetConnection, port-check, MOVIAN_DOCTOR_PROBE_9021=1) wedge the stock elfldr (ps5upload #344/#345). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send. Use ps5upctl elfldr health for loader health.
- etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
- Keep destructive tests on `PPSA99456`; never touch `PPSA99455`.
- `main` must not return (CRT SIGSEGV). `movian::screen::run` loops.
- Title access stays default-off; the sandbox lift is an opt-in request supplied separately on the console.

## Build / deploy

Follow [movian-ps5-dev-loop](../movian-ps5-dev-loop/SKILL.md). In short:

```powershell
Set-Location -LiteralPath 'E:\ps5-tools'
& .\movian-build.cmd
& .\ps5upctl.cmd --addr 192.168.10.238 status
```

Deploy with PS5Upload MCP (`http://127.0.0.1:19113/mcp`): `games_stop`, `upload_file`/`upload_dir`, `jobs_wait`, `games_launch` with `title_id=PPSA99456`. Read runtime logs with `shell_run` from `/mnt/sandbox/PPSA99456_000/download0/` (`movian-ps5.log`, `movian-dns.txt`) plus `ps5upctl klog`.
Success in klog: `createApp PPSA99456`, `EXEC /app0/eboot.bin`.

## Code map

| Path | Role |
| --- | --- |
| `app/src/main.cpp` | entry |
| `app/src/ui.cpp` | four places |
| `app/src/screen.cpp` | VideoOut compositor and runtime probes |
| `app/src/pad.cpp` | DualSense |
| `app/sce_sys/param.json` | identity; Media category 65536 |
| `archive/` | frozen failures - harvest files, do not build the tree |
| `plugins/repo.json` | alternate Movian plugin feed |

## References (read, don't vendor wholesale)

- https://github.com/ZiZc3/VLC - `ps5/build-title.sh`, `src/platform_ps5.c`, `ps5/modules/ps5vdec.c`
- https://github.com/czz/movian-go - `USER_GUIDE.md`, `PLUGINS.md`, `internal/backend/bittorrent`
- https://github.com/YouROK/TorrServer - BitTorrent reference
- `archive/splicer/src/hwdec.c`, `avdec.c`, `bt.c` - local decode/bt sketches

## Next slice

Work one acceptance test at a time, starting from the first unfinished item in `docs/STATUS.md` and `docs/PORTING_PLAN.md` (next after M1: HTTP fetch, then torrent playback, then STPP round trip).
Keep the title launching after every change. Update `docs/STATUS.md` in the same commit as a behaviour change.

## Development mode (owner decision 2026-12-14)

See "Development mode" in AGENTS.md: speed first, game app category (applicationCategoryType 0), do whatever unblocks testing, upstream Movian source may be consulted and reused with license notices. Only the four absolute guardrails stay: no bare connects to 192.168.10.238:9021 that close without bytes (real payload sends are fine), etaHEN only in the documented order (docs/DEPLOY.md "etaHEN with kstuff-ng"), tests and deploys scoped to PPSA99456 (never PPSA99455), never push to GitHub automatically.

### SEEING THE SCREEN

(verified 2026-12-14, details and more options in docs/VISIBILITY.md). After every deploy look at the screen with at least one of these; use two when something looks wrong.
1. Remote Play (shows video, game category): rp_session; if host is null call rp_start {console:"192.168.10.238"}; rp_frame {console, max_width:1280} (HTTP 429 busy means retry in about 1.5 s; frame_age_ms must stay small); to press buttons call rp_sequence {console, session:<id from rp_session>, steps:[{buttons:["cross"],hold_ms:120,wait_ms:1500}]} and then rp_frame; rp_stop when finished.
2. In-app frame grab (shows video, works without Remote Play): shell_run {console, cmd:"touch /mnt/sandbox/PPSA99456_000/download0/movian-frame.request"}, wait 1 s, shell_run cmd:"cat /mnt/sandbox/PPSA99456_000/download0/movian-frame.json" (frame counter, hash, timestamp), shell_run cmd:"cp /mnt/sandbox/PPSA99456_000/download0/movian-frame.png /data/movian-frame.png", then files_download {src_path:"/data/movian-frame.png", dest_dir:<an existing folder on the engine PC>, kind:"file"} and jobs_wait; open the 640 px PNG. files_write, files_read and files_download refuse /mnt/sandbox paths (path_unsafe, fs_read_path_not_allowed), so always create the request with shell_run touch and copy with shell_run cp. shell_run takes one command per call, no semicolons or pipes.
3. STPP mirror (shows the UI only, never video): the app listens on TCP 12000 (fallbacks 12001-12010, then ephemeral; the real port is in /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt; the sandbox denies TCP 40000 and above and UDP 42000, so there is no discovery). From WSL: bash scripts/stpp-mirror.sh open 192.168.10.238:12000; bash scripts/stpp-mirror.sh shot build/visibility/x.png; bash scripts/stpp-mirror.sh close.
4. Logs: shell_run cmd:"klog -n 16384"; shell_run cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log" (also movian-dns.txt); logs_recent; engine_events_recent; console_ui_state; processes_list (a changed PID means the app restarted).
5. PS5Upload MCP is mandatory for all of this: start every console session with engine_status, then engine_events_recent. ps5upctl only as a noted fallback.
