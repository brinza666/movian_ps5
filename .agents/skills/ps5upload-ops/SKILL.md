---
name: ps5upload-ops
description: Check the paired Linux PS5Upload engine, inspect the Movian test title, verify transfers, launch, read logs and capture frames through MCP.
---

# PS5Upload on development-host

Use only `ps5upload` at `http://127.0.0.1:19113/mcp`. The engine runs on Omarchy Linux beside the checkout. Use absolute native Linux source paths. No direct REST calls, CLI fallback, console sockets, FTP, SSH or alternate engine. Follow [AGENTS.md](../../../AGENTS.md), [DEPLOY.md](../../../docs/DEPLOY.md) and [the dev loop](../movian-ps5-dev-loop/SKILL.md).

## Scope

- Every tool that takes a console gets `"console":"192.0.2.238"`. Only PPSA99456. Never touch PPSA99455, other titles, saves or system partitions.
- Without the orchestrator's PS5 lease use read-only status only. Check the active run mode and the tool's requirements before any change. Never alter leases yourself.
- Never probe ports. A bare 9021 connection wedges stock elfldr. Check processes_list before any actual payload. etaHEN requires the exact documented order, including a single running elfldr and kstuff-ng, no_kstuff and no running game. Never use payloads to refresh pairing.
- Never read auth.json files. Keep tokens, pairing codes, URL parameters, user data and cookies out of output. Select only relevant fields from responses and logs.

## Session start

1. Call `engine_status`, then `engine_events_recent`, then `consoles_status`. Check version and pairing on this engine. If not_paired, report the Connection screen requirement. Do not open a different engine.
2. Use `consoles_readiness`, `games_installed`, `processes_list`, `console_ui_state` and `rp_session`. Check for incomplete lists, focus conflicts and another running app. Confirm that registration points to `/data/homebrew/PPSA99456`. The sandbox may be absent when stopped.
3. Check `files_stat` and `files_hash` on the test eboot. Helper status and file transport can disagree. For a transient ava1_unreachable, retry the read with bounded backoff. MCP `shell_run` with `stat /data/homebrew/PPSA99456/eboot.bin` gives independent metadata. Size alone cannot verify a replacement.
4. For missing capabilities consult `api_catalog` and `api_describe` through MCP, keeping operations scoped to the test title.

## Transfer and launch

Follow [deployment](../../../docs/DEPLOY.md). `bash scripts/deploy.sh --check` compares the package via the read-only local MCP client. The uploader uses `upload_file(src,dest)` for the binary or `upload_dir(src_dir,dest_root)` for the folder. Confirm exit before overwriting. Follow `jobs_wait(job_id,timeout_s)` until finished and check terminal success with `jobs_get`. Check deployed size and checksum, then `--verify`. Never blindly retry a write, stop, launch or payload after a timeout.

Call `games_launch` once with title_id PPSA99456. Poll processes and focus for a new PID. In `shell_run` use one command per call. Check exit_code and timed_out. No pipes or command chaining. List `/mnt/sandbox` and use the newest active `PPSA99456_00*` directory. Substitute its exact name for `<dir>` below. Check only that title’s `download0/` logs. Match the latest hevc-test-startup.log build ID to the footer and record fresh, filtered movian-ps5.log and movian-dns.txt observations. Read the actual STPP port from movian-stpp-port.txt. Do not probe 42000 or other high ports.

## Picture and sound

- Use `rp_session` first. Reuse a matching stream. Start Remote Play only when authorized. Request `rp_frame` with max_width 1280 and the current session. Check frame_id and frame_age_ms. Retry HTTP 429 after about 1.5 s. A black frame on game category 0 requires investigation.
- For input use `rp_sequence` with the session and explicit steps. Request a newer frame to confirm the effect. Stop only the session you started.
- When Remote Play is busy or `rp_start` returns HTTP 409 `no_credentials`, request a frame with MCP `shell_run` and `touch /mnt/sandbox/<dir>/download0/movian-frame.request`. Wait one second, then read `movian-frame.json` there. Verify the timestamp, hash and frame counter. Read `tail -n 30 /mnt/sandbox/<dir>/download0/hevc-test-startup.log` and retain only sanitized evidence. For an image download copy the title PNG to `/data/movian-frame.png` using a separate helper command. Use `files_download` and `jobs_wait` on that file. Direct file tools may reject sandbox paths.
- Compare fresh frames against the startup ID, log timestamps, hardware frame counters, PCM frames, drops and seek position. Keep host and console evidence separate. A sent command or UI-only mirror does not verify video.
