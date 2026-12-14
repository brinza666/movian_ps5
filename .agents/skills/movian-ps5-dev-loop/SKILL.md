---
name: movian-ps5-dev-loop
description: Use when building, rebuilding, deploying or verifying a Movian PPSA99456 acceptance test from the Windows host and WSL2 checkout, or preparing its local evidence commit.
---

# Movian PS5 development loop

Building and rebuilding are always allowed and expected. The owner authorizes the PS5Upload steps below on `192.168.10.238`.
Use [ps5upload-ops](../ps5upload-ops/SKILL.md) for client setup, tool arguments, diagnostics and Remote Play.

## Three guardrails

1. Bare connects to 192.168.10.238:9021 that close without sending bytes (nc -z, /dev/tcp, Test-NetConnection, port-check, MOVIAN_DOCTOR_PROBE_9021=1) wedge the stock elfldr (ps5upload #344/#345). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send. Use ps5upctl elfldr health for loader health.
2. Check `processes_list` or `ps5upctl pm processes` first. etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
3. Keep destructive tests on `PPSA99456`. Preserve `PPSA99455`, unrelated titles, saves and system partitions. Keep commits local. Never force-push.

## Start with one acceptance test

Use the current `AGENTS.md`, `SPEC.md`, `docs/STATUS.md` and `docs/PORTING_PLAN.md`. M1 DNS and opt-in access have console evidence in `docs/M1_DNS_PROBE.md` and `docs/M1_SANDBOX.md`.
Check the checkout, index, working changes and saved artifacts. Keep other edits intact. Historical plans do not determine project permissions.

```powershell
Set-Location -LiteralPath 'E:\ps5-tools'
wsl -d Ubuntu-24.04 -u brinza -- bash -lc 'cd /home/brinza/work/movian_ps5 && git status --short --branch && git diff --cached --stat && git diff --stat && git log -5 --oneline'
wsl -d Ubuntu-24.04 -u brinza -- bash -lc 'cd /home/brinza/work/movian_ps5 && sha256sum build/app/PPSA99456/eboot.bin build/app/PPSA99456.zip'
```

PowerShell 5.1 accepts `&&` and `||` inside the quoted Bash argument. Use `if` and `$LASTEXITCODE` on the Windows side. The checkout is `\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5`. Keep cmd.exe on a local drive. A mapped drive made with `pushd` can break WSL path translation.
If WSL reports `Wsl/Service/E_ACCESSDENIED`, verify the shell has WSL access. That error occurs before compilation. A noninteractive Codex session with human approval cannot accept an elevation prompt.

## Build and check

Use `E:\ps5-tools\movian-build.cmd build-only` for a quick compile. Run the full self-check and build for deployment.

```powershell
Set-Location -LiteralPath 'E:\ps5-tools'
& .\movian-build.cmd
$rc = $LASTEXITCODE
$status = Get-Content -Raw -LiteralPath '.\logs\build-status.json' | ConvertFrom-Json
$status
if ($rc -ne 0 -or $status.state -ne 'PASS' -or $status.mode -ne 'self-check+build' -or $status.exit_code -ne 0) {
    Get-Content -Tail 40 -LiteralPath '.\logs\movian-build.log'
    throw "Full build failed or status is stale (exit $rc)"
}
```

Equivalent Bash in Ubuntu-24.04, user `brinza`, for direct builds or diagnosing a wrapper failure

```bash
cd /home/brinza/work/movian_ps5 &&
export PS5_PAYLOAD_SDK=/home/brinza/.ps5-starter/ps5-payload-sdk \
       PS5_STARTER=/home/brinza/work/ps5-homebrew-starter BUILD_JOBS=4 &&
bash scripts/self-check.sh &&
bash app/build.sh &&
sha256sum build/app/PPSA99456/eboot.bin build/app/PPSA99456.zip
```

Keep four jobs. Higher parallelism previously triggered a zlib rename race. The wrapper builds locally. It leaves `build/app/PPSA99456/eboot.bin` and `build/app/PPSA99456.zip`. Keep console opt-in requests separate from packaged files.

## Deploy the tested build

For an existing, registered test title with unchanged assets, stage the binary on the engine PC. Check the copy before replacing anything.

```powershell
$src = '\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5\build\app\PPSA99456\eboot.bin'
$dst = 'E:\ps5-tools\logs\movian-test-eboot.bin'
Copy-Item -LiteralPath $src -Destination $dst -ErrorAction Stop
if ((Get-FileHash -LiteralPath $src).Hash -ne (Get-FileHash -LiteralPath $dst).Hash) { throw 'Copy mismatch' }
(Get-Item -LiteralPath $dst).Length
Get-FileHash -LiteralPath $dst
& 'E:\ps5-tools\ps5upctl.cmd' --addr 192.168.10.238 focus
```

1. Check `consoles_status`, `processes_list` and focus. If the test title is running, call `games_stop` with `{"console":"192.168.10.238","title_id":"PPSA99456"}`. Confirm it has exited. A launch can replace another foreground title.
2. For the staged file call `upload_file` with the following JSON.

```json
{"console":"192.168.10.238","src":"E:\\ps5-tools\\logs\\movian-test-eboot.bin","dest":"/data/homebrew/PPSA99456/eboot.bin"}
```

3. For changed assets or a full install, use `upload_dir` instead. Set `console` to `192.168.10.238`, `src_dir` to the absolute Windows path of the built `PPSA99456` directory and `dest_root` to `/data/homebrew/PPSA99456`.
4. Call `jobs_wait` with the returned `job_id` until finished. Check success, then compare `files_stat` of the deployed eboot with the local length. Size alone cannot distinguish same-size builds. Record a hash or runtime build identifier when available.
5. If the mount needs refreshing, use `api_request` with `{"method":"POST","path":"/api/ps5/smp/rescan","query":{"addr":"192.168.10.238"}}`. The installed folder is the upload target. A sandbox can be absent while the title is stopped.
6. Call `games_launch` with `{"console":"192.168.10.238","title_id":"PPSA99456"}`. Recheck `focus` and logs even after a timeout or HTTP 502. A previous launch succeeded despite a transport error.

## Verify the selected behavior

Use `shell_run` with `console=192.168.10.238` and one `cmd` per call. `/download0` is visible inside the app. Helper paths for the running title are

```text
tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log
cat /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt
tail -n 20 /mnt/sandbox/PPSA99456_000/download0/plugin-http.log
stat /mnt/sandbox/PPSA99456_000/download0/settings.txt
```

Match timestamps and the new process to this launch. Redact private URLs, settings, credentials and tokens from shared evidence.
M1 recorded `ntoa=0` for `example.com` and `[movian-jail] enabled=1 dropped=1 acknowledged=1 data_open=1 status=5` for the opt-in test. DNS success alone says nothing about HTTP status, returned bytes or torrent playback.
Capture `ps5upctl.cmd --addr 192.168.10.238 klog` and a fresh `rp_frame`. Confirm the target action on screen. For an unresponsive helper check console status and PM processes independently. A physical reboot can require re-establishing the console environment. Record the observed failure before recovery.

## Finish

In WSL check `git config user.name` (expected `brinza666`), `git diff --check` and `git status --short`. Stage only the intended paths, review `git diff --cached` and make a local commit with the test result. In orchestrated runs the loop handles commits on a clean starting checkout.
Record branch, starting revision, changed paths, package and binary hashes, host results, exact console evidence and the next open test. Separate pending checks from verified results.

## Development mode (owner decision 2026-12-14)

See "Development mode" in AGENTS.md: speed first, game app category (applicationCategoryType 0), do whatever unblocks testing, upstream Movian source may be consulted and reused with license notices. Only the four absolute guardrails stay: no bare connects to 192.168.10.238:9021 that close without bytes (real payload sends are fine), etaHEN only in the documented order (docs/DEPLOY.md "etaHEN with kstuff-ng"), tests and deploys scoped to PPSA99456 (never PPSA99455), never push to GitHub automatically.

### SEEING THE SCREEN

(verified 2026-12-14, details and more options in docs/VISIBILITY.md). After every deploy look at the screen with at least one of these; use two when something looks wrong.
1. Remote Play (shows video, game category): rp_session; if host is null call rp_start {console:"192.168.10.238"}; rp_frame {console, max_width:1280} (HTTP 429 busy means retry in about 1.5 s; frame_age_ms must stay small); to press buttons call rp_sequence {console, session:<id from rp_session>, steps:[{buttons:["cross"],hold_ms:120,wait_ms:1500}]} and then rp_frame; rp_stop when finished.
2. In-app frame grab (shows video, works without Remote Play): shell_run {console, cmd:"touch /mnt/sandbox/PPSA99456_000/download0/movian-frame.request"}, wait 1 s, shell_run cmd:"cat /mnt/sandbox/PPSA99456_000/download0/movian-frame.json" (frame counter, hash, timestamp), shell_run cmd:"cp /mnt/sandbox/PPSA99456_000/download0/movian-frame.png /data/movian-frame.png", then files_download {src_path:"/data/movian-frame.png", dest_dir:<an existing folder on the engine PC>, kind:"file"} and jobs_wait; open the 640 px PNG. files_write, files_read and files_download refuse /mnt/sandbox paths (path_unsafe, fs_read_path_not_allowed), so always create the request with shell_run touch and copy with shell_run cp. shell_run takes one command per call, no semicolons or pipes.
3. STPP mirror (shows the UI only, never video): the app listens on TCP 12000 (fallbacks 12001-12010, then ephemeral; the real port is in /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt; the sandbox denies TCP 40000 and above and UDP 42000, so there is no discovery). From WSL: bash scripts/stpp-mirror.sh open 192.168.10.238:12000; bash scripts/stpp-mirror.sh shot build/visibility/x.png; bash scripts/stpp-mirror.sh close.
4. Logs: shell_run cmd:"klog -n 16384"; shell_run cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log" (also movian-dns.txt); logs_recent; engine_events_recent; console_ui_state; processes_list (a changed PID means the app restarted).
5. PS5Upload MCP is mandatory for all of this: start every console session with engine_status, then engine_events_recent. ps5upctl only as a noted fallback.
