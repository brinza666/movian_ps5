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
- Never bare-connect to port 9021 (`nc`, `/dev/tcp`, `Test-NetConnection`, `port-check`). Send payloads through PS5Upload; use `ps5upctl elfldr health` for loader health.
- Never start `etaHEN_2.5B.bin` while `kstuff.elf` is running.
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

See "Development mode" in AGENTS.md: speed first, game app category (applicationCategoryType 0), do whatever unblocks testing, upstream Movian source may be consulted and reused with license notices. Only the four absolute guardrails stay: no raw TCP to 192.168.10.238:9021, no etaHEN_2.5B.bin while kstuff.elf runs, tests and deploys scoped to PPSA99456 (never PPSA99455), never push to GitHub automatically.
