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
   Never `port-check` 9021, never raw TCP/Test-NetConnection to 9021. `scripts/doctor.sh` skips 9021 unless
   `MOVIAN_DOCTOR_PROBE_9021=1`; never set that.
2. Touch only `PPSA99456` and its own `/download0` data. Never modify unrelated titles, other apps, saves,
   or system partitions. No power/rest/reboot, no deletes outside the test title.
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
   `EAI_NONAME` for hostnames; `app/src/torrent_peer.cpp` calls `getaddrinfo`).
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

### Launching Payloads via PS5Upload MCP (Authorized)
- You are explicitly authorized to launch payloads already stored in Payload Manager using the PS5Upload MCP tool payloads_launch ({"console":"192.168.10.238","path":"<path from payloads_list>"}).
- Note: ps5upctl pm load returns HTTP 405 on PS5Upload v13.1.31; always use the MCP payloads_launch tool instead.
- Lapy-JB-Daemon_v1.2.elf (/data/pldmgr/payloads/repo/lapy-jb-daemon@e8cce5d1/Lapy-JB-Daemon_v1.2.elf) appears as payload.elf in pm processes once launched.
- Keep the safety rules: **never** open a bare TCP probe or port-check to port 9021, and **never** launch etaHEN_2.5B.bin while kstuff.elf is running.
