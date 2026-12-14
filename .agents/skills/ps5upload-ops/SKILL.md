---
name: ps5upload-ops
description: Use when inspecting the PS5, managing test-title files, apps or payloads, troubleshooting PS5Upload, collecting logs or taking Remote Play screenshots for Movian.
---

# PS5Upload on the Windows host

The owner authorizes project operations on `192.168.10.238` through PS5Upload MCP, HTTP or ps5upctl.
On 2026-12-12, `engine_version` reported 13.1.30 and `consoles_status` reported helper 13.1.31.
The Codex MCP connection exposed 188 tools. Check the running server when versions change.

## Three guardrails

1. Bare connects to 192.168.10.238:9021 that close without sending bytes (nc -z, /dev/tcp, Test-NetConnection, port-check, MOVIAN_DOCTOR_PROBE_9021=1) wedge the stock elfldr (ps5upload #344/#345). Real payload sends that stream an ELF and then half-close are allowed; prefer PS5Upload payloads_send. Use ps5upctl elfldr health for loader health.
2. Check `processes_list` or `ps5upctl pm processes` first. etaHEN is allowed, only in the documented order (docs/DEPLOY.md, "etaHEN with kstuff-ng": kstuff-ng and elfldr already running, /data/etaHEN/no_kstuff present, no second kstuff.elf or elfldr.elf, no game running).
3. Scope destructive tests to `PPSA99456`. Preserve production `PPSA99455`, unrelated titles, saves and system partitions. Keep commits local. Never force-push.

## Connect and choose a tool

The Windows engine serves Streamable HTTP at `http://127.0.0.1:19113/mcp`. The three local clients already have a `ps5upload` entry. Check before adding a missing one.

| Client | Check | Add only if missing |
| --- | --- | --- |
| Codex 0.177.1 | `codex mcp list` | `codex mcp add ps5upload --url http://127.0.0.1:19113/mcp` |
| OpenCode 2.4.3 | `opencode mcp list` | `opencode mcp add --global ps5upload --url http://127.0.0.1:19113/mcp` |
| Grok 1.0.106 | `grok mcp list` | `grok mcp add --transport http ps5upload http://127.0.0.1:19113/mcp` |

If `codex` is absent from PATH, use the installed CLI executable. A connected Codex session exposes `mcp__ps5upload__<tool>`.
Use `tools/list` for MCP schemas. For a route outside the named tools use `api_catalog` with `search`, then `api_describe` with `method` and `path`. Supply `query` and `body` as indicated to `api_request`.
Pass `"console":"192.168.10.238"` on each MCP tool that accepts a console. Job tools take their own ID. `rp_session` takes an empty object.

| Task | Tools and arguments in addition to console |
| --- | --- |
| Health | `engine_version`, `engine_status`, `consoles_list`, `consoles_status`, `consoles_readiness` for package readiness, `logs_recent` for engine logs |
| Apps | `games_installed`, `processes_list`, `console_ui_state`. Use `games_stop` and `games_launch` with `title_id=PPSA99456`. `processes_kill` takes a PID. Prefer title lifecycle for apps. |
| Files | `files_list`, `files_stat` and `files_read` use `path`. Page with `offset` and `max_bytes` up to 256 KiB. `files_hash` supports `blake3` and `crc32`. |
| Transfers | `upload_file(src,dest)` uses a full destination filename. `upload_dir(src_dir,dest_root)` uses the final directory. `files_download(src_path,dest_dir,kind)` accepts `file` or `folder`. Local paths belong to the engine PC. |
| Jobs | Poll `jobs_wait(job_id,timeout_s)` while `finished=false`. Check the terminal result with `jobs_get(job_id)`. A failed transfer also finishes. Check state before retrying. |
| Hardware | `files_volumes`, `hw_info`, `hw_storage`, `hw_temps`, `hw_power`, `hw_fps` |
| Controller | `console_pad` and `console_pad_release` work without Remote Play. For streams use `rp_input`, `rp_input_release`, `rp_sequence` or `rp_keyboard`. |

## Payload Manager

Check `processes_list` against `payloads_list`. Installed payloads need not be running. More than one process can appear as `payload.elf`. Compare PIDs and logs before and after a launch.
Use `payloads_launch` with the current listed console `path` for a stored payload. The installed Lapy-JB-Daemon v1.2 entry was

```json
{"console":"192.168.10.238","path":"/data/pldmgr/payloads/repo/lapy-jb-daemon@e8cce5d1/Lapy-JB-Daemon_v1.2.elf"}
```

For an engine-local file use `payloads_send` with `path`, or select a local catalog copy with `payload_id`. `payloads_store` uses `filename` and `local_path` and can replace a whole PM folder.
`pm load` exists in CLI help but the project has seen HTTP 405. Use `payloads_launch`. The HTTP equivalent is `POST /api/ps5/pldmgr/launch` with JSON fields `host` and `path`.

## CLI from PowerShell 5.1

```powershell
Set-Location -LiteralPath 'E:\ps5-tools'
$ctl = 'E:\ps5-tools\ps5upctl.cmd'
$ps5 = '192.168.10.238'
& $ctl --addr $ps5 --help
& $ctl --addr $ps5 status
& $ctl --addr $ps5 focus
& $ctl --addr $ps5 pm processes
& $ctl --addr $ps5 ftp ls /data/homebrew/PPSA99456
& $ctl --addr $ps5 syslog -n 40
& $ctl --addr $ps5 klog
```

Use `--help` after a subcommand. CLI 0.1.0 returns JSON with `ok` or `error.kind` for operations. Exit 0 means success, 1 operation failure, 2 transport or usage error.
`apps` and `appinfo PPSA99456` check registration. `app list` and `focus` identify the running app. For `app kill --app-id N` confirm the current app ID belongs to the test title. Start with `launch PPSA99456`.
`ftp ls [path]` lists via anonymous FTP on 2121. Use MCP for uploads, downloads and shell commands.

## Shell and diagnostics

The helper executes one built-in per `shell_run`. Pipes, `;` and `&&` cannot chain commands. Use `ls /path` without `-la`. Use `help` to check this helper. Pass an absolute `cwd` or reuse `session_id` for directory state. Check `exit_code`, `timed_out`, `err` and `stdout`.
Keep output below the project's observed ~32 KiB truncation point. `cat` has an 8 KiB limit. For longer logs page with `files_read`.
Useful built-ins include `ps`, `pid eboot`, `stat`, `head`, `tail`, `grep`, `wc`, `xxd`, `find`, `df`, `mount`, `sysctl` and `klog -n 4096` (bytes).
The title sees `/app0` and `/download0`. From the helper, use `/mnt/sandbox/PPSA99456_000/app0` and `/mnt/sandbox/PPSA99456_000/download0` while the title runs. Inspect installed files under `/data/homebrew/PPSA99456`.

```powershell
$base = 'http://127.0.0.1:19113'
$body = @{addr='192.168.10.238'; cmd='tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log'; timeout_s=5} | ConvertTo-Json -Compress
Invoke-RestMethod -Method Post -Uri "$base/api/ps5/shell/run" -ContentType 'application/json' -Body $body
```

For an empty klog compare `GET /api/ps5/klog?addr=192.168.10.238&max_bytes=65536` with `GET /api/ps5/syslog/tail?addr=192.168.10.238` and the app logs.
For a launch timeout or 502 check `focus`, `processes_list` and fresh logs before launching again. If the helper fails, compare `engine_version`, `consoles_status` and `pm processes` to distinguish PC, helper and console outages.

## Visual evidence

Read `rp_session({})` first. Reuse a matching stream or use `rp_start` with the console and `wait_s` for the paired console's single Remote Play slot.
Pass the returned numeric `session` to `rp_frame` with `format=png` and `max_width=1280`. Inspect the image and `frame_age_ms`.
After `rp_input` with e.g. `buttons=["down"]` and `duration_ms=120`, request `rp_frame` with `after` set to the old `frame_id` or `rp_wait` with `until=change`. Verify visually.
HTTP uses `POST /api/ps5/rp/start` with `host` and `GET /api/ps5/rp/frame?host=192.168.10.238&max_width=1280`.
Use `rp_stop` to finish a stream you started.

See [MCP.md](https://github.com/phantomptr/ps5upload/blob/main/MCP.md), the [helper built-ins](https://github.com/phantomptr/ps5upload/blob/main/payload/src/shell_builtin.c), the running engine's [OpenAPI](http://127.0.0.1:19113/api/openapi.json) and the [Movian loop](../movian-ps5-dev-loop/SKILL.md).

## Development mode (owner decision 2026-12-14)

See "Development mode" in AGENTS.md: speed first, game app category (applicationCategoryType 0), do whatever unblocks testing, upstream Movian source may be consulted and reused with license notices. Only the four absolute guardrails stay: no bare connects to 192.168.10.238:9021 that close without bytes (real payload sends are fine), etaHEN only in the documented order (docs/DEPLOY.md "etaHEN with kstuff-ng"), tests and deploys scoped to PPSA99456 (never PPSA99455), never push to GitHub automatically.

### SEEING THE SCREEN

(verified 2026-12-14, details and more options in docs/VISIBILITY.md). After every deploy look at the screen with at least one of these; use two when something looks wrong.
1. Remote Play (shows video, game category): rp_session; if host is null call rp_start {console:"192.168.10.238"}; rp_frame {console, max_width:1280} (HTTP 429 busy means retry in about 1.5 s; frame_age_ms must stay small); to press buttons call rp_sequence {console, session:<id from rp_session>, steps:[{buttons:["cross"],hold_ms:120,wait_ms:1500}]} and then rp_frame; rp_stop when finished.
2. In-app frame grab (shows video, works without Remote Play): shell_run {console, cmd:"touch /mnt/sandbox/PPSA99456_000/download0/movian-frame.request"}, wait 1 s, shell_run cmd:"cat /mnt/sandbox/PPSA99456_000/download0/movian-frame.json" (frame counter, hash, timestamp), shell_run cmd:"cp /mnt/sandbox/PPSA99456_000/download0/movian-frame.png /data/movian-frame.png", then files_download {src_path:"/data/movian-frame.png", dest_dir:<an existing folder on the engine PC>, kind:"file"} and jobs_wait; open the 640 px PNG. files_write, files_read and files_download refuse /mnt/sandbox paths (path_unsafe, fs_read_path_not_allowed), so always create the request with shell_run touch and copy with shell_run cp. shell_run takes one command per call, no semicolons or pipes.
3. STPP mirror (shows the UI only, never video): the app listens on TCP 12000 (fallbacks 12001-12010, then ephemeral; the real port is in /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt; the sandbox denies TCP 40000 and above and UDP 42000, so there is no discovery). From WSL: bash scripts/stpp-mirror.sh open 192.168.10.238:12000; bash scripts/stpp-mirror.sh shot build/visibility/x.png; bash scripts/stpp-mirror.sh close.
4. Logs: shell_run cmd:"klog -n 16384"; shell_run cmd:"tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log" (also movian-dns.txt); logs_recent; engine_events_recent; console_ui_state; processes_list (a changed PID means the app restarted).
5. PS5Upload MCP is mandatory for all of this: start every console session with engine_status, then engine_events_recent. ps5upctl only as a noted fallback.
