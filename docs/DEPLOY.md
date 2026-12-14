# Deploy and debug

Console: **192.168.10.238** (this house). Override with `PS5_HOST`.

## Prerequisites on the PS5

Your jailbreak chain (this console: firmware 4.03) → elfldr → kstuff-ng → ShadowMountPlus → ftpsrv, then optionally etaHEN (see "etaHEN with kstuff-ng" below).

| Service | Port | Use |
| --- | --- | --- |
| ftpsrv | 2121 | upload the title folder |
| klogsrv | 3232 | live kernel / app stderr |
| ShadowMountPlus API | 10101 | scan / list / mount |
| Payload Manager | 8084 | payloads only |
| elfldr | 9021 | optional, **not** for `eboot.bin` |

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

## Upload

```bash
bash app/build.sh deploy 192.168.10.238
```

Or from Windows:

```powershell
C:\Users\brinza\Documents\deep\tools\ps5-ftp.ps1 -Action put `
  -Local C:\Users\brinza\Documents\deep\movian_ps5\build\app\PPSA99455\eboot.bin `
  -Remote /data/homebrew/PPSA99455/eboot.bin
```

The kit deploy uploads under a temp name and publishes `eboot.bin` last.
**Close Movian** before replacing files. ShadowMountPlus scan interval is
about 90 seconds (`stability_wait_seconds=20`). Force a scan:

```bash
curl -sS -X POST http://192.168.10.238:10101/api/v1/scan
curl -sS -X POST http://192.168.10.238:10101/api/v1/games
```

There is no public “launch” RPC. `POST /api/v1/games/mount` with
`{"title_id":"PPSA99455"}` mounts the title; on this console that has
also triggered `launchApp(PPSA99455)`.

## klog

```powershell
# existing monitor writes C:\Users\brinza\Documents\deep\ps5-logs\
```

Success looks like `createApp PPSA99455` then `EXEC /app0/eboot.bin`.
A SIGSEGV immediately after a payload toast is the **SDK CRT `_start`**
bug on `hello.elf`, not a title bug. Titles must **not return from
`main`** — `screen::run` loops forever so the shell can close the app.

## Logs inside the title

`/download0/movian-ps5.log` (FTP get after a run).

## Do not

- Send `eboot.bin` or `payload.elf` to 9021 interchangeably.
- Put videos inside `PPSA99455/` (that folder is the app image).
- Relaunch an `.ffpfsc` of the same path without restarting
  ShadowMountPlus (stale mount). Phase 0 ships a **folder**, not ffpfsc.
