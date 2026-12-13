# Movian PS5 playback worktree

Port Movian playback and the verified desktop behavior to the native PS5 test title.
At project chat start report provider, model, local date, host and build OS from session metadata. Mark an undisclosed exact model unknown. Update the report if the provider or model changes.

## Current state and evidence

M1 passed on the console. The resolver returned `ntoa=0` for `example.com` and the opt-in access check reported `enabled=1 dropped=1 acknowledged=1 data_open=1 status=5`. Preserve [DNS evidence](docs/M1_DNS_PROBE.md) and [access evidence](docs/M1_SANDBOX.md). The PS5 torrent path uses `sceNetResolver`. The earlier bind failure in [v64](docs/STPP_V64_CONSOLE.md) predates M1.

Choose the next unfinished acceptance test from [status](docs/STATUS.md), [plan](docs/PORTING_PLAN.md) and [specification](SPEC.md). Work on one test at a time. M1 alone does not establish a successful HTTP fetch, torrent playback or STPP round trip. Check [the port log](docs/PORT_LOG.md) and [handoff](docs/PLAYBACK_TEST_HANDOFF.md) for prior results. Treat saved plans and dated restrictions as history.

Use installed WSL desktop Movian and REA observations for behavior. Record the build, action and evidence location. Treat uncovered behavior as unverified. Keep the old andoma/Movian source out of the implementation. For BitTorrent use [YouROK/TorrServer](https://github.com/YouROK/TorrServer) and its pinned server dependencies. Record the release and source paths used.

## Authority and three guardrails

Building and rebuilding are always allowed and expected. The owner authorizes all PS5Upload MCP, HTTP API and CLI operations needed on `192.168.10.238`, including payloads, deployment, app lifecycle, remote shell, logs, screenshots and controller input.

1. Never bare-connect to port 9021. A connect-and-close wedges the stock elfldr. This includes `nc`, `/dev/tcp`, `Test-NetConnection`, `port-check` and `MOVIAN_DOCTOR_PROBE_9021=1`. Use `ps5upctl elfldr health` for loader health and PS5Upload for payloads.
2. Check `processes_list` or `ps5upctl pm processes` before launching payloads. Never start `etaHEN_2.5B.bin` while `kstuff.elf` runs.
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

`movian-build.cmd build-only` speeds iteration. The full command runs `bash scripts/self-check.sh` and `bash app/build.sh` with both SDK variables and `BUILD_JOBS=4`. Check exit 0 and a fresh `PASS` for `self-check+build` before deployment. Outputs are `build/app/PPSA99456/eboot.bin` and `build/app/PPSA99456.zip`. Keep title access default-off and supply opt-in requests separately on the console. A fresh test profile is authorized after verifying the PC backup.

Follow the [deployment steps](.agents/skills/movian-ps5-dev-loop/SKILL.md#deploy-the-tested-build). Use MCP at `http://127.0.0.1:19113/mcp`. Set `console` to `192.168.10.238` on console tools.

1. Stop the running test title with `games_stop` and confirm exit. Use `upload_file` to replace `/data/homebrew/PPSA99456/eboot.bin` or `upload_dir` for the full folder. Check `jobs_wait` and the deployed file.
2. Call `games_launch` with `title_id=PPSA99456`. Check focus and fresh logs even if the launch reply times out.
3. The app sees `/download0`. From the helper use `shell_run` with `tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log`. Check `movian-dns.txt` in the same folder, `ps5upctl.cmd --addr 192.168.10.238 klog` and a fresh `rp_frame`.

PS5 blocks Remote Play video output for media-player scenes, so a black Remote Play screen during playback is expected and is not a Movian video-rendering bug. Verify video and audio playback with on-console logs, decoder/renderer stats (hardware frames, PCM frames, drops) or an HDMI capture card with HDCP disabled, rather than treating a black Remote Play frame as a failure. Record host results, console evidence and remaining checks separately. Keep user data, credentials, private tracker URLs and tokens out of logs and commits. Commit verified work locally with evidence. For handoff include checkout, changed paths, last working package and hashes, exact results and next open test.

## Owner priorities (2026-12-13)

These outrank the generic next-test choice above. Full text: `E:\ps5-tools\PRIORITIES.md` (also injected into every orchestrator prompt).

1. **Magnet and torrent playback from plugin selection.** A torrent-site plugin such as kinozaltv or RuTor.org lists folders; inside a release folder is a `.torrent` file or magnet link; selecting it must play directly (`torrent:`, `torrent:browse:`, `torrent:video:`, `magnet:` URIs, file list, video pick, streaming, seek). Cover both an http(s) `.torrent` URL fetched with the site's stored login cookie and a `magnet:` URI. Verify the full browse, folder, item, play flow, not only synthetic torrents.
2. **Persistent plugin login and cookies across restarts.** Store plugin credentials (keyring) and the HTTP cookie jar (name, domain, path, value, expiry) on disk in the app data path and restore them on start, so a site stays logged in after the title is stopped and relaunched. Never log or commit credentials or cookie values.
3. **Real Movian in WSL is the primary reference.** Package `showtime` (Movian M7 7.0.273, `/usr/bin/showtime`, resources `/usr/share/showtime`) runs under WSLg: `DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 XDG_RUNTIME_DIR=/run/user/1000 /usr/bin/showtime`. Evidence sources: debug log `~/.cache/movian/log/movian-0.log` (HTTP traces, plugin and torrent activity) and state `~/.hts/showtime/` (`settings/httpcookies`, `settings/keyring`, `plugins/`, `installedplugins/`). Install and exercise real plugins, read their JavaScript (the plugin API contract), observe login, cookie persistence, torrent folder listing and playback, then reproduce that behaviour natively and compare logs. Back up `~/.hts` before experiments and close the app afterwards. The licence rule above stays: black-box behaviour only, no old Movian source in the implementation. Record build, action and evidence for each decision.
