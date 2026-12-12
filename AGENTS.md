# Movian PS5 playback worktree

At the start of each project chat, report the current provider, model identity, local date, host OS, and build OS from the available session metadata. Mark an undisclosed exact model as unknown. If the user changes the model or provider, report the new values from the updated metadata. Answer identity and verification questions using the same evidence.

Read [SPEC.md](SPEC.md), [STATUS](docs/STATUS.md), the local port log, and the project handoff. Check the index, working tree, branch and saved build artifacts before editing. Preserve unsaved changes. Work on one unfinished acceptance test at a time. Keep title `PPSA99456` separate from production. The latest 2026-11-23 user request authorizes an explicit, default-off title-access experiment for STPP; earlier no-sandbox-lift instructions remain historical and do not override this request. Never package console opt-in request files. The same request authorizes a fresh test-title plugin/config profile after a verified PC backup; do not preserve stale plugins for this test.

For a context handoff, record the active checkout, changed files, last working package and hashes, exact console results, and the next unfinished acceptance test. Use the chat host’s supported compaction and helper agents when available and authorized. Use REA for shipped artifact or runtime evidence. Apply the same rule to external MCP tools and hooks. Keep user data, credentials, private tracker URLs, and access tokens out of checked-in artifacts.

Before packaging, run `wsl -d Ubuntu-24.04 -- bash scripts/self-check.sh` from this worktree. Record which host tests passed and which console checks still need evidence.

## Evidence and implementation sources

- Use the installed desktop Movian build running in WSL Ubuntu 24.04 and captured REA evidence as the reference for desktop features, settings, and behavior. Record the build, the action observed, and the evidence location. Treat behavior as unverified if the installed build does not expose it or the observation does not cover it.
- Do not use the old andoma/Movian Git source to reconstruct desktop behavior or implement the PS5 port.
- Use [YouROK/TorrServer](https://github.com/YouROK/TorrServer) and the exact dependencies pinned by its server build as the implementation reference for BitTorrent, including discovery, peer transport, caching, buffering, and playback while downloading. Record the release and source paths used, then adapt those behaviors to the native PS5 title.


---

# Autonomous loop harness (Windows agent + WSL2 build)

Appended 2026-12-12. The rules above still apply; where they conflict on safety, the stricter rule wins.

## Environment and build
- Source + build live in WSL2 `Ubuntu-24.04` (user `brinza`): `/home/brinza/work/movian_ps5`.
  From Windows the tree is `\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5`.
- Build from Windows (preferred for Windows agents), PowerShell 5.1 or cmd:
  - `E:\ps5-tools\movian-build.cmd` = self-check, then build (~25 s total)
  - `E:\ps5-tools\movian-build.cmd build-only` = build only (~13 s)
  - Output: `build/app/PPSA99456/eboot.bin` and `build/app/PPSA99456.zip`. Non-zero exit = failure; read the log.
- Build inside WSL:
  ```bash
  export PS5_PAYLOAD_SDK=/home/brinza/.ps5-starter/ps5-payload-sdk PS5_STARTER=/home/brinza/work/ps5-homebrew-starter BUILD_JOBS=4
  cd /home/brinza/work/movian_ps5
  bash scripts/self-check.sh
  bash app/build.sh
  ```
  Keep `BUILD_JOBS=4` (higher -j hit a zlib rename race). Set both SDK vars in non-interactive calls.
  Do NOT pass `deploy` to `app/build.sh` from an automated step unless the deploy step below is intended.
- From Windows PowerShell, a WSL command is `wsl -d Ubuntu-24.04 -u brinza -- bash -lc "<cmd>"`.
  No `&&`/`||` in PowerShell 5.1 itself (fine inside the quoted bash string).

## Full PS5Upload Autonomy & Tool Reference

**Authorization (user directive, 2026-12-12):** the user explicitly authorizes every agent working on this project
(Grok, OpenCode/local Qwen, Codex, any helper) to use **any** PS5Upload MCP tool, PS5Upload HTTP API endpoint or
`ps5upctl` command on the console `192.168.10.238` -- without stopping to ask the user -- to: send, launch,
list, store and stop payloads; deploy builds and upload/read/write/delete files; launch and stop apps and titles;
run remote shell commands; take Remote Play screenshots and send controller/keyboard input; and read logs,
processes and hardware state. If a step needs the console, do it through PS5Upload yourself. Do not report
"needs the user" for something PS5Upload can do (the user only has to act for physical things such as a reboot).
Study the tools with `api_catalog` / `api_describe` / `tools/list`; `api_request` reaches any engine route.
Docs: `/home/brinza/work/ps5upload/MCP.md`, `API.md`, `docs/AUTOMATION.md`.

**The only two technical guardrails (everything else above is authorized):**
1. **Never open a raw/bare TCP connection to port 9021** (`nc`, `/dev/tcp`, `Test-NetConnection`, `ps5upctl port-check`):
   connect-and-close wedges the stock elfldr. To send/launch payloads or check the loader, use ONLY PS5Upload's own tools:
   `payloads_launch`, `payloads_send`, `ps5upctl elfldr health`.
2. **Never launch `etaHEN_2.5B.bin` while `kstuff.elf` is running** (check `pm processes` / `processes_list` first).

### Connection
- MCP (JSON-RPC over HTTP): `POST http://127.0.0.1:19113/mcp`, headers `Content-Type: application/json`,
  `Accept: application/json, text/event-stream`, `MCP-Protocol-Version: 2025-06-18`; `initialize` returns an
  `mcp-session-id` header to send on later calls. 188 tools (verified 2026-12-12, engine v13.1.31). Clients already
  wired: OpenCode, Grok CLI, Codex. Pass `"console":"192.168.10.238"` to every console tool.
- HTTP API base `http://127.0.0.1:19113` (PowerShell: `Invoke-RestMethod -Method Post -Uri ... -ContentType application/json -Body ...`).
- CLI: `E:\ps5-tools\ps5upctl.cmd --addr 192.168.10.238 <cmd>` (details in the ps5upctl section below).

### Cheat sheet: MCP tools by workflow (verified names; key params)
**Payloads & Payload Manager**
- `payloads_list {console}` -- PM payloads with `path` (e.g. `/data/pldmgr/payloads/repo/<slug>@e8cce5d1/<file>.elf`) + autoload list.
- `payloads_launch {console, path}` -- run a payload already stored in PM (returns `{ok:true}`; it then shows as `payload.elf`
  in `pm processes`). Example: Lapy-JB-Daemon v1.2 at `/data/pldmgr/payloads/repo/lapy-jb-daemon@e8cce5d1/Lapy-JB-Daemon_v1.2.elf`
  (launched 2026-12-12 as pid 93 after the reboot). `ps5upctl pm load` returns HTTP 405 on v13.1.31: use this tool.
- `payloads_send {console, path | payload_id, port?, release?, confirm_friends?}` -- send an .elf/.bin from this PC or the catalogue
  (PS5Upload talks to the loader itself; never do it by hand).
- `payloads_store {console, filename, local_path, confirmed}` -- copy a local payload into PM; `payloads_delete {console, filename}`;
  `payloads_autoload {console, enabled, list}`; `payloads_pm_sync {console}`; `payloads_pm_choice {console, ids, autoload_ids}`.
- `payloads_catalog`, `payloads_sources`, `payloads_source_download {id}`, `payloads_updates`, `payloads_updates_check`, `payloads_rollback {id}`.
- Check state: `processes_list {console}`, `ps5upctl pm processes`, `ps5upctl pm payloads`.

**Files & Deploy**
- `upload_file {console, src, dest}`, `upload_dir {console, src_dir, dest_root, excludes?, skip_existing?}`,
  `upload_archive {console, archive, format, dest_root}` (jobs: `jobs_list/get/wait/cancel`, `queue_*`). Test-title deploy target: `/data/homebrew/PPSA99456/`.
- `files_list {path, console}`, `files_stat`, `files_read {path, offset, max_bytes}`, `files_write {console, path, text | base64}`,
  `files_mkdir`, `files_copy {from,to}`, `files_move`, `files_delete {console,path}`, `files_chmod`, `files_hash {algo}`, `files_extract`,
  `files_download {src_path, dest_dir, kind}` (console -> PC), `files_download_url`, `files_volumes`, `files_mount/unmount/eject`.
- Sandbox data of the running test title: `/mnt/sandbox/PPSA99456_000/download0/` (logs, settings).
- ShadowMountPlus: `POST http://192.168.10.238:10101/api/v1/scan` or engine routes `/api/ps5/smp/status`, `POST /api/ps5/smp/rescan`.

**Apps & Titles**
- `games_installed {console}`, `games_launch {console, title_id}`, `games_stop {console, title_id}`,
  `games_register {console, src_path}`, `games_unregister {console, title_id}`, `games_doctor {console, title_id}`.
- `processes_list {console}`, `processes_kill {console, pid}`. Engine routes: `POST /api/ps5/app/launch`, `POST /api/ps5/app/lifecycle`
  (`kill`/`suspend`), `GET /api/ps5/process/list`, `POST /api/ps5/process/kill`, `GET /api/ps5/appdb`.
- CLI: `ps5upctl focus`, `launch PPSA99456`, `app list`, `app kill --app-id N`.

**Remote Shell** (helper built-ins, runs as uid 0; see "Remote shell" section for limits)
- `shell_run {console, cmd, cwd?, session_id?, timeout_s?}`; HTTP `POST /api/ps5/shell/run` body `{addr, cmd, cwd, session_id, timeout_s}`.
  One command per call, no pipes/`;`/`&&`. Useful: `ps`, `pid eboot`, `klog -n 200`, `tail -n 40 <file>`, `grep PAT <file>`, `stat`, `mount`, `df`, `sysctl`.

**Diagnostics & Logs**
- Console kernel log: `ps5upctl klog`, `GET /api/ps5/klog?addr=192.168.10.238&max_bytes=65536`, shell `klog -n 200` (the buffer is consumed by readers; klogsrv is on 3232).
  `ps5upctl syslog -n N`. App log: `tail -n 80 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log` via `shell_run`.
- `logs_recent {category, level, limit, minutes}` (engine logs), `engine_status`, `engine_events_recent`, `notifications_list {console}`.
- `consoles_status`, `consoles_readiness`, `consoles_list`, `hw_info`, `hw_temps`, `hw_storage`, `hw_power`, `hw_fps`, `health_scan`, `ps5upctl doctor`.
- `api_catalog {search}`, `api_describe {method, path}`, `api_request {method, path, query, body}` for anything not wrapped.

**Remote Play & UI**
- `rp_start {console, wait_s, width, height, fps, ...}` -> session; `rp_session`; `rp_frame {console, session, format, max_width}` (screenshot; save + inspect
  with vision); `rp_input {console, session, buttons, duration_ms, left, right}` / `rp_input_release`; `rp_sequence {console, session, steps}` (presses,
  waits and frames in one call); `rp_wait {session, until, stable_ms, timeout_ms}`; `rp_keyboard {text, accept}`; `rp_passcode`; `rp_stop`.
- Without Remote Play: `console_pad {console, buttons, steps, duration_ms}` (+ `console_pad_release`), `console_ui_state {console}` (which app owns the screen).
- HTTP: `POST /api/ps5/rp/start`, `GET /api/ps5/rp/frame?host=192.168.10.238&max_width=1280`, `POST /api/ps5/rp/input`, `POST /api/ps5/pad/press`.

**Console, Volumes, Network, System**
- `consoles_list`, `consoles_discover`, `consoles_helper_ensure {console}` (restarts the PS5Upload helper), `files_volumes`, `space_check`,
  `hw_*`, `power_control`/`power_wake` (use only when a reboot/rest is truly needed), `settings_get/set`, `GET /api/ps5/net/interfaces`, `/api/ps5/net/ports`.

### Key HTTP endpoints (engine `http://127.0.0.1:19113`)
`POST /api/ps5/shell/run` | `GET /api/ps5/klog` | `POST /api/payload/send`, `/api/payload/send-check` | `GET /api/ps5/pldmgr`, `POST /api/ps5/pldmgr/launch|store|delete|autoload`
| `POST /api/ps5/app/launch`, `/api/ps5/app/lifecycle` | `GET /api/ps5/process/list` | `GET /api/ps5/list-dir`, `/api/ps5/fs/*` | `POST /api/ps5/rp/start|stop|input`, `GET /api/ps5/rp/frame`
| `GET /api/ps5/smp/status`, `POST /api/ps5/smp/rescan`. Machine-readable catalogue: MCP `api_catalog` or `ps5upload://openapi`.

### Typical loop with PS5Upload only
1. `processes_list` / `ps5upctl pm processes`: confirm `ps5upload.elf`, `elfldr.elf`, `kstuff.elf`, `shadowmountplus.elf`, `ftpsrv.elf`; if Lapy-JB-Daemon (`payload.elf`) is missing, `payloads_launch` it.
2. `games_stop` the test title; `upload_dir` the build to `/data/homebrew/PPSA99456/`; `POST :10101/api/v1/scan` if a re-mount is needed; `games_launch PPSA99456`.
3. `rp_start` + `rp_frame`; `shell_run tail -n 80 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log`; `ps5upctl klog`.
4. Adapt and repeat. If a tool errors, read the error, try `api_describe`/the HTTP route, and retry before giving up.

## PS5 target and tooling
- PS5 `192.168.10.238` (fw 4.03). Test title `PPSA99456` only; keep production `PPSA99455` untouched.
- `ps5upload` engine + MCP: `http://127.0.0.1:19113` / `http://127.0.0.1:19113/mcp` (Windows localhost).
  Docs: `/home/brinza/work/ps5upload/MCP.md`, `AUTOMATION.md`, `docs/AUTOMATION.md`, `API.md`.
  Useful MCP tools: `engine_version`, `consoles_list`, `files_list`/`files_read`, `upload_file`/`upload_dir`,
  `games_launch`, `games_stop`, `rp_start`, `rp_frame`, `rp_input`, `rp_sequence`, `rp_wait`,
  `console_pad`, `shell_run`, `api_catalog`/`api_describe`/`api_request`.
- JSON CLI: `E:\ps5-tools\ps5upctl.cmd --addr 192.168.10.238 <command>` (e.g. `status`, `focus`, `launch PPSA99456`,
  `klog`, `ls <dir>`, `elfldr health`). Rules: `/home/brinza/work/ps5upctl/AGENTS.md`.
- Remote Play (engine HTTP, base `http://127.0.0.1:19113`):
  - start: `POST /api/ps5/rp/start`
  - screenshot: `GET /api/ps5/rp/frame?host=192.168.10.238&max_width=1280` (PNG/JPEG; save to a file and inspect with vision)
  - input: `POST /api/ps5/rp/input`, release `POST /api/ps5/rp/input/release`
  - virtual pad (no Remote Play needed): `POST /api/ps5/pad/press`
- Logs and shell: `GET /api/ps5/klog`, `POST /api/ps5/shell/run`; app log `/download0/movian-ps5.log` (FTP get).
  klogsrv is on 3232.
- Deploy: FTP (ftpsrv 2121) the built folder to `/data/homebrew/PPSA99456/`, then ShadowMountPlus
  `POST http://192.168.10.238:10101/api/v1/scan` and mount (see `docs/DEPLOY.md`), or use the equivalent
  `ps5upload` MCP upload + ShadowMount tools. Close the running test title before replacing its files.
  Launch with `ps5upctl --addr 192.168.10.238 launch PPSA99456` or MCP `games_launch`.

## Strict safety rules
1. **NEVER bare-connect to PS5 port 9021** (connect-and-close permanently wedges the stock elfldr).
   The only allowed loader check is `E:\ps5-tools\ps5upctl.cmd --addr 192.168.10.238 elfldr health`.
   Sending/launching payloads is authorized, but only via PS5Upload (`payloads_launch`, `payloads_send`): see "Full PS5Upload Autonomy" above.
   Never `port-check` 9021, never raw TCP/Test-NetConnection to 9021. `scripts/doctor.sh` skips 9021 unless
   `MOVIAN_DOCTOR_PROBE_9021=1`; never set that.
2. Scope (data safety, not a PS5Upload restriction): destructive file/app operations stay on `PPSA99456` and its own
   `/download0` data; do not modify production `PPSA99455`, unrelated titles, saves or system partitions. Payload, shell,
   launch, screenshot, input and log operations are all authorized. Avoid power/rest/reboot unless essential (a reboot drops the jailbreak).
3. Run `self-check.sh` (and a successful build) before every deploy.
4. After every verified green milestone: local `git commit` (no push) with the evidence in the message.
5. If the console becomes unreachable, or the title crashes twice in a row on the same step: stop, save logs
   and screenshots under `/home/brinza/work/logs/`, and write a clear status note for the user.
6. Keep credentials, private tracker URLs and tokens out of commits and logs.

## Loop
edit -> `movian-build.cmd` -> deploy -> launch `PPSA99456` -> read klog + Remote Play screenshot -> inspect -> adapt -> repeat.

## Current goal: Milestone 1 (online network)
1. Implement a `libSceNet` DNS resolver shim (`sceNetResolver`) for hostname lookups where `getaddrinfo`
   is NULL-stubbed / numeric-only (`app/src/network_posix.c` `movian_net_getaddrinfo` currently returns
   `EAI_NONAME` for hostnames; on PS5 `app/src/torrent_peer.cpp` resolves hostnames through `sceNetResolver`, not `getaddrinfo`).
2. Implement the `/download0/etahen_jailbreak` sandbox lift via `Lapy-JB-Daemon` to fix bind `errno 13`,
   following `EVO-PLAYER-PS5` patterns and the existing title-access work in `docs/STPP_TITLE_ACCESS.md`
   (test title only, default-off opt-in as documented there).
3. Then deploy, launch `PPSA99456`, and verify online web/torrent fetch via klog + a Remote Play screenshot.
   Commit when green.


## ps5upctl and the PS5 remote shell

Added 2026-12-12. `ps5upctl` v0.1.0 is installed as `E:\ps5-tools\ps5upctl.cmd`; its source, README and
agent rules are in `/home/brinza/work/ps5upctl` (also `E:\ps5-tools\ps5upctl`).

### Invocation (Windows)
```powershell
E:\ps5-tools\ps5upctl.cmd --addr 192.168.10.238 <command> [args] [--text]
```
- The wrapper sets `PS5_ENGINE=http://127.0.0.1:19113` and `PS5_ADDR=192.168.10.238`. Still pass
  `--addr 192.168.10.238` every time (the engine's saved address can go stale).
- Connection flags (`--engine --addr --timeout --text`) work before or after the subcommand.
- Output is exactly one JSON object on stdout: `{"ok":true,"cmd":...,"data":{...}}` or
  `{"ok":false,"cmd":...,"error":{"kind","message","hint"}}`. Exit 0 = ok, 1 = operation failed,
  2 = transport/usage error. `--text` gives compact human output. Branch on `error.kind`.
- Help is `--help` (or `<command> --help`). There is **no `help` subcommand**:
  `ps5upctl ... help` fails with exit 2 (`invalid choice: 'help'`).
- **UNC working directory:** when the shell's cwd is
  `\\wsl.localhost\Ubuntu-24.04\home\brinza\work\movian_ps5`, cmd.exe prints
  `CMD.EXE was started with the above path as the current directory. UNC paths are not supported.`
  This is only a warning; the command still runs (the wrapper uses absolute paths). Judge success by
  the exit code and `ok`. On 2026-12-12 the two "FAIL exit=1" calls were real failures plus this
  warning: `help` (not a subcommand) and `ls /download0` (`/download0` does not exist outside the
  title sandbox, see below). To avoid the warning, either `Set-Location E:\` first (PowerShell) or
  call Python directly:
  `& 'E:\strata\Strata\terminal\0.1.78\python\python.exe' 'E:\ps5-tools\ps5upctl\ps5upctl' --addr 192.168.10.238 status`

### Useful ps5upctl commands (all verified present in `--help`)
| Command | Purpose |
|---|---|
| `status`, `version` | helper status / versions (is the console reachable?) |
| `focus` | running apps with `title_id`, `pid`, `app_id` (check whether `PPSA99456` runs) |
| `apps`, `appinfo TID`, `icon TID` | app.db registration |
| `launch PPSA99456` | launch the test title |
| `app list`, `app kill --app-id N` | lifecycle; get `N` from `focus`. Only for `PPSA99456` |
| `ls <console path>` | list a directory via the helper |
| `ftp ls [path]` | FTP :2121 listing |
| `klog` | kernel log text in `data.text` (can be empty: the buffer is consumed by readers) |
| `syslog [-n N]` | console syslog tail |
| `volumes`, `hw info\|power\|storage\|temps\|sensors`, `time` | mounts, hardware, clock |
| `pm processes`, `pm payloads` | Payload Manager process / payload lists |
| `doctor` | non-destructive health report |
| `elfldr health` | the ONLY allowed loader check (sends a harmless HTTP probe) |

- `ps5upctl` has **no** upload, download, deploy or remote-shell subcommand. Upload with the
  `ps5upload` MCP (`upload_file`/`upload_dir`) or FTP as in `docs/DEPLOY.md`; read files with MCP
  `files_read` or the remote shell `cat`.
- Destructive commands (`delete`, `move`, `junk clean`, `pm kill`, `pm delete`, `elfldr send`,
  `register`, `unregister`, `mount`, `unmount`, `repair`) are out of scope for the loop unless the
  deploy procedure explicitly needs them.
- **Port 9021:** never bare-connect to or probe 9021. Never run `port-check <ip> 9021`, raw TCP or
  `Test-NetConnection` against 9021. Use only `E:\ps5-tools\ps5upctl.cmd --addr 192.168.10.238 elfldr health`.

### Remote shell (ps5upload helper's built-in shell)
The remote shell is part of the ps5upload helper, not of `ps5upctl`. The PS5 has no `/bin/sh`; the
helper implements ~44 built-ins. Each call runs ONE command line and returns JSON
`{exit_code, timed_out, stdout, cwd, session_id, err}`.
- HTTP (works from PowerShell, verified):
  ```powershell
  $b = @{addr='192.168.10.238'; cmd='tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log'; timeout_s=5} | ConvertTo-Json -Compress
  Invoke-RestMethod -Method Post -Uri http://127.0.0.1:19113/api/ps5/shell/run -ContentType 'application/json' -Body $b
  ```
  Optional fields: `cwd` (must start with `/`), `session_id` (keeps `cd` across calls with the same id).
- MCP: tool `shell_run` with `{"console":"192.168.10.238","cmd":"..."}` (marked destructive; it can read anything).
- There is no interactive mode; send one command per call.
- Limits: built-ins only; output capped at ~32 KiB (`truncated`); engine deadline max 10 s.
  No pipes, `;` or `&&`: `echo a && echo b` prints the text literally, and `ls /data | grep X` just
  lists `/data`. `ls` takes no options (`ls -la` fails: "-la: No such file or directory").
  Quoting inside the command: `'literal'`, `"weak"`, `\\X`.
- Commands: `help`, `ls [path]`, `cat` (8 KiB cap), `head/tail [-n N]`, `wc`, `stat`, `file`,
  `xxd|hexdump`, `find [path] [-name G] [-type f|d|l]`, `grep [-riElc] PAT path`, `du`, `sfoinfo`,
  `cd`, `pwd`, `mount`, `df`, `ps`, `pid <name>`, `date`, `uname -a`, `id`, `env`,
  `sysctl <name>`, `klog [-n N]`, `which`. Write commands (`rm`, `mv`, `cp`, `chmod`, `kill`,
  `mkdir`, `touch`, `mtrw`, ...) exist; do not use them outside `PPSA99456`'s own data.
  No `ifconfig`/`netstat`/`nslookup`; the shell runs as uid 0 (`id`).
- **`/download0` is per-title.** From the helper it does not exist (`ls /download0` -> ENOENT /
  `http_404`). The test title's data is at `/mnt/sandbox/PPSA99456_000/download0/`
  (contains `movian-ps5.log`, `plugin-http.log`, `settings.txt`, ...). Its `app0` is
  `/mnt/sandbox/PPSA99456_000/app0`. The installed folder is `/data/homebrew/PPSA99456/`.
- Read-only debugging examples:
  ```
  ls /mnt/sandbox/PPSA99456_000/download0
  tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log
  grep movian-dns /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log
  stat /data/homebrew/PPSA99456/eboot.bin        # size + mtime of the deployed build
  ps                                            # look for eboot.bin
  pid eboot
  mount                                         # active mounts incl. the sandbox
  id
  ```
  `grep` returns exit 1 with empty output when nothing matches.

### ps5upctl vs ps5upload MCP
Both talk to the same engine at `http://127.0.0.1:19113`. Use `ps5upctl` for quick JSON status,
focus, launch, ls, klog and `elfldr health`. Use the MCP (`http://127.0.0.1:19113/mcp`) for uploads,
file reads, Remote Play (`rp_frame`, `rp_input`), `games_stop`, and `shell_run`. The remote shell is
not reachable through `ps5upctl`; use the HTTP endpoint or MCP above.
