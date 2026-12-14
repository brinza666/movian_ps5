---
name: movian-ps5-dev-loop
description: Use when building, rebuilding, deploying or verifying a Movian PPSA99456 acceptance test from the Windows host and WSL2 checkout, or preparing its local evidence commit.
---

# Movian PS5 development loop

Building and rebuilding are always allowed and expected. The owner authorizes the PS5Upload steps below on `192.168.10.238`.
Use [ps5upload-ops](../ps5upload-ops/SKILL.md) for client setup, tool arguments, diagnostics and Remote Play.

## Three guardrails

1. A bare TCP connection to 9021 wedges stock elfldr. Never use `nc`, `/dev/tcp`, `Test-NetConnection`, `port-check` or `MOVIAN_DOCTOR_PROBE_9021=1` there. Use `ps5upctl elfldr health` for loader health and PS5Upload for payloads.
2. Check `processes_list` or `ps5upctl pm processes` first. Never start `etaHEN_2.5B.bin` while `kstuff.elf` runs.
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

See "Development mode" in AGENTS.md: speed first, game app category (applicationCategoryType 0), do whatever unblocks testing, upstream Movian source may be consulted and reused with license notices. Only the four absolute guardrails stay: no raw TCP to 192.168.10.238:9021, no etaHEN_2.5B.bin while kstuff.elf runs, tests and deploys scoped to PPSA99456 (never PPSA99455), never push to GitHub automatically.
