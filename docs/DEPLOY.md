# Deploy and debug PPSA99456

## Scope and preflight

Use the paired PS5Upload MCP at `http://127.0.0.1:19113/mcp` on development-host. Supply `console="192.0.2.238"` on every tool that takes a console. No other engines, direct HTTP, FTP, sockets or port checks. Only the test title PPSA99456 is in scope. Never touch production, other titles, saves or system partitions. Use the [current lease rules](../AGENTS.md). The host-only dry run does not grant deployment permission.

1. Call `engine_status`, then `engine_events_recent`, then `consoles_status`. Confirm the engine is paired and the helper available. Check `consoles_readiness`, `games_installed`, `processes_list`, `console_ui_state` and `rp_session`. Require complete data for the target. Stop on another running title or conflicting focus. The installed source should be `/data/homebrew/PPSA99456`.
2. Verify a [green build](BUILDING.md). Rebuild the clean commit after local commit. Match the exact build ID printed by the wrapper, including local time. No activation of a dirty package as a clean one.
3. With the PS5 lease run `bash scripts/deploy.sh --check`. This read-only command uses `~/ps5-tools/ps5upload_mcp.py` on port 19113. It checks the folder against its ZIP, then compares every packaged file by size and CRC32 on the console. It ignores remote-only files and never deletes them. A missing file, unavailable checksum or invalid local archive requires investigation. An incomplete check exits 2.
4. The helper can return ready while the file channel still reports `ava1_unreachable`. The client retries only those file reads, after 0.6 and 1.5 seconds. Use `shell_run` with `stat /data/homebrew/PPSA99456/eboot.bin` for independent metadata. Do not replay a launch or upload on an ambiguous response.

## Transfer

The Linux engine reads the checkout directly. With approval for the replacement, stop a running **test** title with `games_stop` and confirm exit via processes_list. Recheck focus before launching. Follow the preflight decision.

| Result | Operation |
| --- | --- |
| match | No upload is needed |
| upload_file | Only the eboot differs. Use `src=/home/developer/work/movian_ps5/build/app/PPSA99456/eboot.bin` and `dest=/data/homebrew/PPSA99456/eboot.bin` |
| upload_dir | Metadata or assets differ. Use `src_dir=/home/developer/work/movian_ps5/build/app/PPSA99456` and `dest_root=/data/homebrew/PPSA99456` |

Wait using `jobs_wait(job_id, timeout_s=15)`. Continue while unfinished. Confirm **status done** with `jobs_get` and inspect counts before retrying anything. Run `bash scripts/deploy.sh --verify`. Exit 0 requires all packaged files to match, exit 1 means differences remain. Use `files_stat` to check the eboot mode and size. Check registration again after a metadata update. A byte match cannot establish what is already running.

## Launch and observe

Call `games_launch` once with `title_id=PPSA99456`. Poll PID, focus and fresh logs for up to a minute or longer while startup is progressing, including after a timeout or 502. A second launch can background the first. Keep main in the screen loop.

Use `shell_run` with one helper command per call. Check exit_code and timed_out, filter output before sharing it and never collect credentials. The app sees /download0. With the title running, list `/mnt/sandbox` first. Substitute the newest active PPSA99456_00* folder for PPSA99456_000 in the examples. Run each command separately.

```text
tail -n 8 /mnt/sandbox/PPSA99456_000/download0/hevc-test-startup.log
tail -n 40 /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log
cat /mnt/sandbox/PPSA99456_000/download0/movian-dns.txt
cat /mnt/sandbox/PPSA99456_000/download0/movian-stpp-port.txt
```

Compare the startup ID and on-screen footer against the build. Inspect a fresh image via [the PS5Upload skill](../.agents/skills/ps5upload-ops/SKILL.md) and check frame age. Game category 0 should show a picture. Investigate black frames, stale registration or mismatches before claiming success. For playback require hardware and PCM counters, drops, verified pieces and progress after a seek. Never send an eboot to the payload loader or probe 9021. Use [the loop evidence format](LOOP.md#what-qualifies-as-progress) when reporting the result.

## etaHEN with kstuff-ng (decided 2026-12-14)

Console facts (read from the PS5 on 2026-12-14): CFI-1116A, `kern.version` = `r179926/releases/04.03 Oct 13 2021` (firmware **4.03**; `hw_info.kernel_fw_version` reports 0, do not trust it). The owner's autoloader (Payload Manager autoload: `local/allinone_full` = All-in-One with kstuff-ng v1.04, then `repo/ps5upload`) loads elfldr, kstuff-ng, ShadowMountPlus, ftpsrv, nanoDNS, websrv. etaHEN is not autoloaded.

Compatibility (sources below): kstuff-ng v1.04 covers firmware 1.00-13.60. etaHEN 2.5B (Dec 2025, latest release) runs on 4.03: this console already ran an etaHEN (`/data/etaHEN/etaHEN.log`: "starting etaHEN (0x403)", ver 4030000). etaHEN bundles its own kstuff and loads it unless a file named `no_kstuff` exists in `/data/etaHEN/` (or on a USB root; etaHEN 2.1B). A second kstuff on top of kstuff-ng can kernel-panic or leave kstuff "disabled" (Bundle Autoloader troubleshooting). etaHEN 2.4B+ needs the Payload SDK elfldr (already running).

Order and config (the only supported way here):
1. Chain already up: elfldr, then kstuff-ng (All-in-One), ShadowMountPlus, ftpsrv. Check `processes_list`: exactly one `kstuff.elf` and one `elfldr.elf`.
2. `/data/etaHEN/no_kstuff` must exist (empty file) so etaHEN loads no second kstuff. Create with `files_write` before the first launch.
3. `/data/etaHEN/config.ini`: `Kstuff_shortcut_opt=0` (the Create-button shortcut can silently switch kstuff off, then fPKGs fail with "isn't playable"). Backup: `config.ini.bak-20261214`.
4. Load etaHEN_2.5B.bin once with `payloads_launch` (path `/data/pldmgr/payloads/repo/etahen@e8cce5d1/etaHEN_2.5B.bin`) or `payloads_send`. Not while a game or app runs. Never kill `elfldr.elf`.
5. Do not add kstuff, elfldr or etaHEN to Payload Manager's own autoload (`/data/pldmgr/autoload.txt`).
6. If etaHEN misbehaves, stop it by killing its `hen_daemon` / `etaHEN` processes (`processes_kill`), not elfldr; if kstuff is off, restart the console and run the autoloader again.

Sources: https://github.com/etaHEN/etaHEN/releases (2.1B no_kstuff, 2.4B elfldr, 2.5B), https://github.com/EchoStretch/kstuff-ng/releases (v1.04, FW 1.00-13.60), https://1nk1.github.io/ps5-bundle-autoloader/docs/05-etahen.html and /06-troubleshooting.html, https://github.com/ArkSama/PS5-Lapy-JB-Daemon.
