# Playback worktree port log

## 2026-12-31 · Playback review

A host counterexample prevented a premature peer timeout change. See [the latest measurements](STATUS.md) and [remaining seek criteria](PORTING_PLAN.md). No new console playback claim. Use [the current Linux workflow](LOOP.md) for ongoing work. Earlier entries below preserve their original environments and evidence.

## 2026-12-13 - Plain torrent URI

[Console evidence](STATUS.md#2026-12-13---plain-torrent-uri-list-on-ppsa99456)
covers local descriptor routing and list navigation via the URI handler.

## 2026-12-13 - Local torrent file list

[PPSA99456 evidence](STATUS.md#2026-12-13---local-torrent-list-and-controller-selection-passed-on-ppsa99456)
covers the three ordered entries and controller wraparound in both directions.
URI variants remain separate tests.

## 2026-12-13 - HTTPS remote size discovery

[HTTPS size and seek](STATUS.md#2026-12-13---https-remote-size-and-seek-on-ppsa99456) verified the extra MP4 box beyond local EOF on PPSA99456. The three-second hardware frame matched the local decode.

## 2026-12-13 - HTTP remote size discovery

[Console evidence](STATUS.md#2026-12-13---http-remote-size-discovery-on-ppsa99456)
shows AVIO reading the eight extra bytes of the served MP4 and matching
the local hardware frame after seeking to three seconds.

## 2026-12-13 - HTTPS progressive seek

[PPSA99456 hardware seek evidence](STATUS.md#2026-12-13---https-seek-matched-local-hevc-pixels-on-ppsa99456)
covers a controlled TLS clip with known size. All 43 ranges returned 206
and the 3 s frame matched the local decode.

## 2026-12-12 — STPP outbound numeric setting

STPP outbound numeric setting passed on PPSA99456. On `test/native-playback` at `9501f1b` plus the uncommitted `tests/stpp_outbound.py` prove_num and `tests/ui_stpp.cpp` numeric assertions, a paired PC bridge changed the bounded torrent_connections setting and the title persisted it with bounds enforcement. The git index was left unstaged. Remote text and dropdown settings remain open. Direct `0.0.0.0:42000` bind still returns errno 13.

**Build.** Full `movian-build.cmd` passed at 2026-12-12T18:26:38 (`E:\ps5-tools\logs\build-status.json`, state PASS, mode self-check+build, started 2026-12-12T18:26:14, exit 0). `scripts/test-ui-stpp.sh` exited 0 and printed `Remote numeric connection limit write, bounds and restore persisted and pushed` (`host-gate.log`). `build/v52-ui/vendor` is absent, so that run set `MOVIAN_HOST_PLUGIN_HEADERS=/home/developer/.ps5-starter/kit-work/movian/src`. The built eboot hash matched the preserved copy, so this acceptance uploaded nothing.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `42e7d1f363421a7d0a494c8bf3f082cd1337aef626af1b970e5240282bb4df2d` |
| package zip | `72ecfc3d7afde68df91073b4d720fb11a791f86bd6bd89cfe7cf4fe2ddb63958` |

`kstuff.elf` pid 83 and `elfldr.elf` pid 85 were already running and were left running.

**Positive run.** `E:\strata\Strata\terminal\0.1.78\python\python.exe -u` with `MOVIAN_STPP_MODE=num` and `MOVIAN_STPP_HOLD_S=600` bound `192.0.2.115:42111`. `games_launch` of PPSA99456 returned HTTP 502 and PID 111 still came up, app id 8215. Syslog shows `createApp PPSA99456` and `<111> EXEC /app0/eboot.bin`. FTP 2121 stored `PPSA99456\n192.0.2.115\n42111\n` as `/mnt/sandbox/PPSA99456_000/download0/movian-stpp-bridge.request` while PID 111 was running. The follow-up cat and stat found the file already gone (errno 2); the title consumes a matching request. The bridge accepted only `192.0.2.238` and printed `INSTANCE 9b39d3769a43d6ca9a06b9c07a05add0fe68708b263462ec84e47a841ab33684`, `FLIP torrent_connections 4 7`, `BOUNDS held 7 rejected=-1,8,2147483647`, and `PASS outbound num torrent_connections 4 7 4`. `movian-dns-positive.txt` contains `[movian-stpp] outbound connected=1 peer=192.0.2.115:42111`, `page url=page:home`, and `page url=settings:bittorrent`. `settings-bounded.txt` differs only by `torrent_connections=7`. `settings-restored.txt` matches `settings-before.txt`. Remote Play frame `0.1999` (`frame_age_ms` 56) was black. `rp-frame.png` is a later black frame from the same session and is not the numeric result.

An earlier listener printed `BACKHAUL 192.0.2.115:42111` and exited when its launcher returned, before `ACCEPTED` (`bridge-attempt1.log`). That run is not the acceptance.

**Control relaunch.** PID 111 was stopped. `games_launch` of PPSA99456 returned HTTP 502 and PID 112 still came up, app id 16407. `movian-dns-control.txt` has the probe and `ntoa=0` lines only. `settings-control.txt` matches `settings-before.txt`. The new log line is `1797096807 [movian-stpp] listen=0 port=42000 error=STPP bind: 13`. Creating the release file made the same bridge print `RELEASE` and exit 0, with no `FAIL` and no second `ACCEPTED`.

Evidence directory: `E:\ps5-tools\logs\stpp-num-42e7d1f3\`.

## 2026-12-12 — STPP outbound boolean setting

STPP outbound boolean setting passed on PPSA99456. On `test/native-playback` at `21d2b7a` plus the uncommitted `tests/stpp_outbound.py` prove_bool, a paired PC bridge changed the disposable Show filename extensions toggle and the title persisted it. The git index was left unstaged. Remote numeric, text, and dropdown settings remain open. Direct `0.0.0.0:42000` bind still returns errno 13. The control relaunch logged `1797093794 [movian-stpp] listen=0 port=42000 error=STPP bind: 13`.

**Build.** The installed eboot matched the 2026-12-12T16:50:14 full `movian-build.cmd` PASS (`E:\ps5-tools\logs\build-status.json`, state PASS, mode self-check+build, exit 0). `scripts/test-ui-stpp.sh` printed `Remote OpenURL and real boolean setting write persisted and pushed` (`host-gate.log`). This acceptance uploaded nothing when the installed hash matched.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `42e7d1f363421a7d0a494c8bf3f082cd1337aef626af1b970e5240282bb4df2d` |
| package zip | `36837b83ca1238f93e3f6dd8cad7825d099d1d6c9ae72b8558e92a238ec72486` |

`kstuff.elf` pid 83 and `elfldr.elf` pid 85 were already running and were left running.

**Positive run.** `E:\strata\Strata\terminal\0.1.78\python\python.exe -u` with `MOVIAN_STPP_MODE=bool` and `MOVIAN_STPP_HOLD_S=240` bound `192.0.2.115:42111`. FTP 2121 stored `PPSA99456\n192.0.2.115\n42111\n` as `/mnt/sandbox/PPSA99456_000/download0/movian-stpp-bridge.request` while PID 109 was running. The title consumed that file. The bridge accepted only `192.0.2.238` and printed `INSTANCE 378dfd5c45b7f443a4fff9aa3ea2195fd646210cb27c4ff190d4aa224af4371e`, `FLIP show_extensions 1 0`, and `PASS outbound bool show_extensions 1 0 1`. `movian-dns-positive-run2.txt` contains `[movian-stpp] outbound connected=1 peer=192.0.2.115:42111` and `page url=settings:general`. `settings-flipped-run2.txt` differs only by `show_extensions=0`. `settings-restored-run2.txt` matches `settings-before-run2.txt`.

**Control relaunch.** PID 109 was stopped. `games_launch` of PPSA99456 came up as PID 110, app id 23. `movian-dns-control-run2.txt` has the probe and `ntoa=0` lines only. `settings-control-run2.txt` matches `settings-before-run2.txt`. Creating the release file made the same bridge print `RELEASE` and exit 0, with no `FAIL` and no second `ACCEPTED`.

An earlier bridge printed the same PASS and was killed while HOLDING (`bridge-hold-killed.log`, `bridge-run.exit` left as `exit=`). That run is not the acceptance. Evidence directory: `E:\ps5-tools\logs\stpp-bool-42e7d1f3\`.

## 2026-12-12 — STPP outbound page navigation

STPP outbound page navigation passed on PPSA99456. On `test/native-playback` at `7b20c44` plus the uncommitted navigation changes, PPSA99456 opened one TCP session to a paired PC bridge. The bridge subscribed to `navigators/current/currentpage/url`, sent OpenURL `movian:plugins`, then Back, and saw `page:home`, `movian:plugins`, `page:home`. The title appended the same three `page url=` lines. The git index was left unstaged. Remote settings remain open. Direct `0.0.0.0:42000` bind still returns errno 13.

**Build.** Full `movian-build.cmd` self-check and build passed at 2026-12-12T15:03:37. `scripts/test-ui-stpp.sh` printed `Remote plugins page OpenURL and Back restored page:home` (`E:\ps5-tools\logs\stpp-nav-42e7d1f3\host-gate.log`). This acceptance did not replace the installed eboot. The running binary matches the tree and the preserved copy.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `42e7d1f363421a7d0a494c8bf3f082cd1337aef626af1b970e5240282bb4df2d` |
| package zip | `04aae0cfc52ebeaaa00d46b76c680e139ddd31a022f00bab46a42a35292f1464` |
| preserved eboot | `42e7d1f363421a7d0a494c8bf3f082cd1337aef626af1b970e5240282bb4df2d` (`E:\ps5-tools\logs\stpp-nav-42e7d1f3\eboot.bin`) |

`kstuff.elf` pid 83 and `elfldr.elf` pid 85 were already running and were left running.

**Positive run.** Windows bridge `E:\strata\Strata\terminal\0.1.78\python\python.exe` with `MOVIAN_STPP_MODE=nav`, `tests/stpp_outbound.py`. It bound `192.0.2.115:42111` and printed `CONTROL 51150`. FTP 2121 stored `PPSA99456\n192.0.2.115\n42111\n` as `/mnt/sandbox/PPSA99456_000/download0/movian-stpp-bridge.request` while PID 99 was running. The title consumed that file and connected. The bridge accepted only `192.0.2.238` and printed:

```
INSTANCE 434e066ac235fc63a6eef1b0c5edd64fcebb6b9e2878d23577f6d6bfa7d700f1
PASS outbound page page:home movian:plugins page:home
```

`movian-dns-positive2.txt` is PID 99's `movian-dns.txt`: `[movian-stpp] outbound connected=1 peer=192.0.2.115:42111`, then `page url=page:home`, `page url=movian:plugins`, `page url=page:home`. An earlier bridge on PID 98 printed the same PASS and then `FAIL hold timeout` (exit 1) because its 300 s hold ended before the release file. That file is `bridge.log`. It is not the acceptance result.

**Control relaunch.** PID 99 was stopped. `games_launch` of PPSA99456 returned HTTP 502 and PID 100 still came up, app id 49175, focus 49175. The new `movian-dns.txt` (`movian-dns-control2.txt`) has the probe and `ntoa=0` lines only: no outbound line and no page line. `movian-ps5.log` added `1797086154 [movian-stpp] listen=0 port=42000 error=STPP bind: 13`. The held bridge accepted no second connection, printed `RELEASE`, and exited 0 (`bridge-run2.exit`). At record time, focus was still app id 49175, pid 100, title PPSA99456.

Remote Play frame `rp-frame.png` is black and is not the page result. Evidence directory: `E:\ps5-tools\logs\stpp-nav-42e7d1f3\`.

## 2026-12-12 — STPP OpenURL page

On `test/native-playback` with the uncommitted nav working changes, proved the
STPP OpenURL `movian:plugins` push and the Back return on PPSA99456 against a
paired PC bridge. The git index was left unstaged.

**Build.** The saved build was reused unchanged, so nothing was uploaded. The
deployed and preserved eboot hashes matched `42e7d1f3...4df2d` and the plan's
zip hash. The host gate `scripts/test-ui-stpp.sh` exited 0 with
`Remote plugins page OpenURL and Back restored page:home` and
`Shared UI STPP host acceptance passed (inert playback; no PS5/audio claims)`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `42e7d1f363421a7d0a494c8bf3f082cd1337aef626af1b970e5240282bb4df2d` |
| package zip | `04aae0cfc52ebeaaa00d46b76c680e139ddd31a022f00bab46a42a35292f1464` |

**Bridge and request.** The bridge ran as
`E:\strata\Strata\terminal\0.1.78\python\python.exe` with `MOVIAN_STPP_MODE=nav`
from `E:\ps5-tools`, printed `CONTROL`/`BACKHAUL 192.0.2.115:42111`, and
accepted only `192.0.2.238` with a nonzero instance id. FTP 2121 stored the
31-byte request `PPSA99456\n192.0.2.115\n42111\n` in the sandbox while the
title was running; the readback matched byte for byte and the title unlinked
the file (`stat` afterwards: `No such file or directory`).

**Run 1, pid 98.** The client printed

```
ACCEPTED 192.0.2.238
INSTANCE b09be51efdc39d58a479193da670cb943677931835c0e01235db955be3c650bb
PASS outbound page page:home movian:plugins page:home
```

and `movian-dns.txt` ended with `[movian-stpp] outbound connected=1
peer=192.0.2.115:42111`, then `page url=page:home`, `page url=movian:plugins`,
`page url=page:home`. The control relaunch (pid 99) came up clean. But the
bridge kept the default 300 s hold and the release file was written too late:
it printed `FAIL hold timeout` and exited 1. Those logs are kept as evidence
of the hold limit; the control side of run 1 passed.

**Run 2, pid 99, full pass.** With `MOVIAN_STPP_HOLD_S=600` the bridge printed
`INSTANCE 434e066ac235fc63a6eef1b0c5edd64fcebb6b9e2878d23577f6d6bfa7d700f1`,
`PASS outbound page page:home movian:plugins page:home`, and the dns file
repeated the exact outbound and page-url order. The control leg then stopped
pid 99 (`games_stop` sigkill, confirmed gone), relaunched PPSA99456 (the launch
call returned HTTP 502 but pid 100 came up with focus 49175), and its fresh
`movian-dns.txt` had only the probe/jail lines — no `outbound`, no `page url=`.
`movian-ps5.log` added
`1797086154 [movian-stpp] listen=0 port=42000 error=STPP bind: 13`
(prior line 1797085777, older 1797084170). The release file made the bridge
print `RELEASE` with zero `EXTRA 192.0.2.238` and exit 0.

Remote Play session 7 returned a black 1280×720 frame during the hold
(`rp-frame.png`); that is the expected media-scene block and is not the page
result. Direct `0.0.0.0:42000` bind still returns errno 13 and remote settings
writes remain open.

Evidence: `E:\ps5-tools\logs\stpp-nav-42e7d1f3\`
(`host-gate.log`, `bridge.log`, `bridge-run2.log`, `movian-dns-positive.txt`,
`movian-dns-positive2.txt`, `movian-dns-control2.txt`, `syslog-control.txt`,
`syslog-run2.txt`, `rp-frame.png`, `rp-frame-note.txt`, `hashes.txt`).

## 2026-12-12 — STPP outbound live property

On `test/native-playback` at `7b20c44` plus the uncommitted outbound changes,
PPSA99456 opened one TCP session to a paired PC bridge, subscribed the live
clock, and pushed a changed `unixtime`. The git index was left unstaged.
Remote navigation and settings remain open. Direct `0.0.0.0:42000` bind
still returns errno 13.

**Build.** Full `movian-build.cmd` self-check and build passed at
2026-12-12T14:29:08. The host STPP test printed `outbound connect passed`.
The tree contained no `movian-stpp-bridge.request`. The previous eboot was
kept at `E:\ps5-tools\logs\pre-outbound-67dff192.eboot.bin`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `8a675ce93c073ed5171d914a2569e4cbb1223f3f3a3f750d6d3bad37018bcc1e` |
| package zip | `8043a3da8da03f1770b2a4cab67ab5630cc66a8818df4b0080653e65458d0b2a` |
| preserved eboot | `67dff1924b06f84d135a8bd7dccdd860d3150bf1ab183c92fc8acaba2ed660ce` |

Uploaded only that eboot to `/data/homebrew/PPSA99456/eboot.bin`. The
download readback matched the eboot SHA-256. `kstuff.elf` pid 83 and
`elfldr.elf` pid 85 were already running and were left running.

**No-request launch.** `games_launch` of PPSA99456 returned HTTP 502 and
the title still came up as pid 96, app id 16407, focus 16407. Syslog has
`createApp PPSA99456` and `EXEC /app0/eboot.bin`. Its `movian-dns.txt` had
no `[movian-stpp] outbound` line.

**Bridge.** Windows `py` is not installed. The bridge ran as
`E:\strata\Strata\terminal\0.1.78\python\python.exe` (Python 3.12.15),
which is the interpreter `ps5upctl.cmd` uses. It bound `192.0.2.115:42111`,
the `Find-NetRoute` address for `192.0.2.238`, and printed `CONTROL 64197`.
Sandbox upload was refused, so FTP 2121 stored and read back
`PPSA99456\n192.0.2.115\n42111\n` while pid 96 was running. The title's
listen retry consumed that file and connected. No firewall change was needed.

The client accepted only `192.0.2.238`, required a nonzero instance id,
and subscribed `clock` then its one child. It printed:

```
INSTANCE f722515532b8bbb0023a19f6619050156b92c6577efed728913c6d9a3b3b6f5e
PASS outbound unixtime 1797082438 1797082439
```

While pid 96 was still running, `movian-dns.txt` ended with
`[movian-stpp] outbound connected=1 peer=192.0.2.115:42111`.
The request file was gone. Remote Play session 7 returned a black
1280×720 frame (`rp-frame.png`, frame id 0.336). That frame is recorded
and is not the property result.

**Control relaunch.** Stopped pid 96, confirmed no game process, and
launched PPSA99456 again. The launch call returned HTTP 502; pid 97 came
up with app id and focus 24599. Syslog has `createApp PPSA99456` and
`<97> EXEC /app0/eboot.bin`. The new `movian-dns.txt` has no outbound line.
`movian-ps5.log` added
`1797082496 [movian-stpp] listen=0 port=42000 error=STPP bind: 13`.
The held bridge accepted no second connection, printed `RELEASE`, and
exited 0.

Evidence: `E:\ps5-tools\logs\stpp-outbound-8a675ce9\`.

## 2026-12-12 — STPP v3 handshakes

On `test/native-playback` at `d901738` plus the working changes, tested the
[SPEC](../SPEC.md) native and modern STPP v3 version and instance check.
The [WSL wire observations](REMOTE_CONTROL_STPP.md#discovery-and-transport)
and [viewer identity](STPP_V60_NATIVE.md) are the reference.

**Direct connection failed.** PID 107 had `remote_control=1` and diagnostics
off. WSL received a refusal on port 42000. Split socket setup errors in
`app/src/stpp.cpp` and logged listener state changes in `app/src/ui.cpp`
when debug logging is enabled. Repeated failures do not flood the log.
The 13:22:48 full build passed. Its eboot SHA-256 was
`43a22a4428f7685ee3038a90913608915baf82b0511bc2a1b0610ae683ddb2e9`
and ZIP SHA-256 was
`617f49f449a6f5e69d6494b8a475e70f32b184801c4cbfde8dd18faa5f3018b8`.
Stopped PID 107, uploaded the eboot and verified the downloaded copy.
PID 108 logged `[movian-stpp] listen=0 port=42000 error=STPP bind: 13`.
Native M7 reported a reset and the Python client got errno 111.
See `E:\ps5-tools\logs\stpp-43a22a44\` and `build/stpp4/native-108.log`.

**Isolated protocol test.** The opt-in fixture in `app/src/screen.cpp`
consumes a separate ten-byte request. For up to 90 seconds it accepts
four inputs of at most 1 KiB each under the title's `/download0`.
An isolated `stpp::Server` in `app/src/stpp.{hpp,cpp}` uses the real HTTP,
WebSocket and STPP parsers with one random instance ID. It has no published
properties or UI callbacks. The WSL [test](../tests/console_stpp.py) passes
the clients' original bytes and the title's replies between local sockets
and the four file pairs via FTP 2121. It never generates a server hello.

The recorded viewer was absent from this WSL installation. Extracted the
[publisher's WSL2 package](https://movian.eu/Linux/movianM7-7.0.273-wsl2-amd64.deb)
under ignored `build/stpp4/m7`. The unmodified showtime SHA-256 matched
`da133c4a6ee509da8f3b74dd2dfd1b445988381c5b3210d57b15a2e3a96ac9b1`.
Used a disposable profile, local package resources and Ubuntu
websocket-client 1.7.0. The viewer connected to the host fixture on
127.0.0.1:42011 before the console tests.

1. With the test title running, run
   `python3 tests/console_stpp.py 192.0.2.238 --arm` in WSL. This checks
   for leftover files and verifies the marker by readback.
2. Restart only PPSA99456. Start M7 with a disposable profile and find its
   local HTTP port in the debug log. Within 90 seconds run
   `python3 tests/console_stpp.py 192.0.2.238 --viewer 42000` using
   that port. The script opens an ephemeral loopback endpoint via M7's
   local /api/open and then runs the modern client from scripts/movian_stpp.py.
3. Check both ID hashes, the four console exchanges, cleanup and a normal
   restart. A fresh test requires a fresh marker.

**Build and deployment.** Full self-check and build exited 0 at 13:27:17
local time. The extended `tests/stpp_server.cpp` covered a busy bind and
recovery, both hello forms, an extra frame and a wrong version. Signed-file
integrity and ZIP CRC passed. No request files were packaged. Stopped PID
108, confirmed exit, uploaded only the eboot to `/data/homebrew/PPSA99456`,
waited for successful upload and download jobs, and verified the installed
size and the full SHA-256 of the independent readback.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `build/app/PPSA99456/eboot.bin` | 8377751 | `67dff1924b06f84d135a8bd7dccdd860d3150bf1ab183c92fc8acaba2ed660ce` |
| `build/app/PPSA99456.zip` | 7235877 | `9fd146cef04e3661df95c249a6cca9f45b4d89f9b22e552ae4582ce332ca9008` |

**Live results.** Both clients got HTTP 101 and a binary v3 hello with
the same nonzero 16-byte ID per run. These are hashes of the IDs.

| PID | Playlist start | SHA-256 shared by both clients |
| --- | --- | --- |
| 109 | 1797078496 | `cbffe8fb2460fd19098c262735b07d2812ed54cb1cd5f976f4ede2ec290e1770` |
| 110 | 1797078542 | `198af1c88dedfff3912e2005b485f3ea97cbf24993b555d6f488e6becbfceeb0` |

Both helper reads of `/mnt/sandbox/PPSA99456_000/download0/movian-dns.txt`
showed `ntoa=0`, consumed access and the same four lines.

```text
[movian-stpp] file step=0 in=89 out=129 ok=1
[movian-stpp] file step=1 in=5 out=21 ok=1
[movian-stpp] file step=2 in=194 out=129 ok=1
[movian-stpp] file step=3 in=9 out=21 ok=1
```

M7 sent a subscription after the hello. The repeat checked its complete
26-byte payload for the subscribe opcode. The fixture ended there and M7
reported a reset. No subscription reached the title. Direct bind still
failed with errno 13. Testing live property updates requires a sustained
transport such as the [paired outbound connection](REMOTE_CONTROL_STPP.md).

**Control and evidence.** The test removed its exchange files. No marker
or exchange files remained before or after restarting without opt-in.
Launch returned 502 but PID 111 had focus, a fresh playlist at 1797078559,
DNS success and no file steps. Syslog confirmed createApp and EXEC on all
three launches. CLI klog missed the two fixture launches and captured
`<111> EXEC /app0/eboot.bin`. Remote Play session 6 returned black frames
0.1 (92 ms old) and 0.17 (77 ms old). The stream was stopped. No visual
claim. Build logs, ZIP, eboot, readback, client and title logs, syslog
excerpts, klog and PNGs are under `E:\ps5-tools\logs\stpp-67dff192\`.
Native viewer logs are in ignored `build/stpp4/native-{109,110}.log`.

## 2026-12-12 — Seeded HEVC playback

**Scope.** On `test/native-playback` at `d901738` plus the working changes,
`app/src/ui.cpp` accepts a separate private loopback descriptor for
`seeded.mp4` at startup. It uses the normal tracker worker, verified RAM
reader and player without changing preferences. Use RAM, HTTP trackers,
progressive playback and hardware decoding for this check.
`app/src/avdec.cpp` records the contiguous transfer's completion flag
at the first hardware frame. The tracker reference is the same TorrServer
MatriX.151 and tsynik/torrent v1.2.34 source listed in the
[tracker test](#2026-12-12--controlled-http-tracker).

**Host.** Full `movian-build.cmd` self-check and build passed at 13:15:28
local time, exit 0. ZIP CRC passed, with no request files packaged.
Build the standalone peer as in the tracker test below, then run
`python3 tests/console_playback.py` from the WSL repo root. This checks
all 2,640,741 bytes against `app/assets/hevc-test.mp4` and writes
`build/movian-playback-test.request`. The original synthetic block and
mismatched peer ID regressions also passed. FFprobe reported 6 seconds,
180 HEVC frames at 1920×1080 and 48 kHz mono AAC input.

| Artifact | SHA-256 |
| --- | --- |
| `build/app/PPSA99456/eboot.bin` | `4d034aaf591d4adc716be67a050b50135ed5ba7de4a2c60189a3bcca47a8d18b` |
| `build/app/PPSA99456.zip` | `fb58b07110048fff648fdeec0f7823421fce279e382796753e9490d4b4a383ca` |
| `build/tracker.elf` | `5f5cc0e12fa8c753a837e59c0eab96ce18163c3e03680782b700ec923e54b676` |
| `build/movian-playback-test.request` | `00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7` |

**Console.** Stopped PID 102. Both upload jobs finished successfully and
independent downloads of the installed eboot (8,375,655 bytes) and request
(357 bytes) beside it matched the hashes above. The test title's installed
clip matched the host size and CRC32 (1649958090). After process and loader
health checks, PS5Upload sent the single-use loopback fixture before each
launch. The peer reads that clip and pauses 700 ms after three 256 KiB
pieces. The title receives all eleven pieces over the peer socket for
info hash `ef264bd06c6a735e6f6a4e112e810ab94bb29cb3`.

Fixture PIDs 103 and 105 exited. Focus and syslog confirmed PPSA99456
EXEC for PIDs 104 and 106, even though the second launch returned 502.
The matching playlist starts were 1797077838 and 1797077880. Helper reads
under `/mnt/sandbox/PPSA99456_000/download0/` returned exit 0. Both
`movian-ps5.log` runs recorded the following sequence.

```text
v52 tracker=1 status=200 rc=0 peers=1
v52 torrent RAM allocate bytes=2654208 rc=0
v59 open video seeded.mp4
playing seeded.mp4
v59 peer playback started before download completed
v59 direct peer verified download
```

Both runs appended the same results to `hevc-test-decode.log`.
The completion flag was zero at frame one. Demux returned AVERROR_EOF.

```text
v52 first hardware frame codec=hevc a=1920 b=1080 frames=1
v52 torrent complete at first frame codec=hevc a=0 b=0 frames=1
v52 stereo PCM codec=hevc a=1 b=48000 frames=1024
v52 audio PCM EOF codec=hevc frames=288768
v52 hardware drain codec=hevc a=-541478725 b=0 frames=180
v52 AudioOut drain submitted=288768 nonzero=288108 dropped=0 rc=0 ready=1
```

**Control and limits.** Stopped PID 106, removed only the playback request,
confirmed absence and launched the same eboot. Despite another 502, klog
showed `<107> EXEC /app0/eboot.bin` and focus confirmed PID 107. Its
playlist start at 1797077903 had no tracker or playback entries. The decode
log tail was unchanged. All three DNS logs showed `ntoa=0` and consumed
access. CLI klog missed the two playback launches. Remote Play session 4
returned black frames during PID 106 playback (0.19, 77 ms old) and on the
control (0.27, 73 ms old). The stream was stopped. TV picture and sound
remain unconfirmed. See `E:\ps5-tools\logs\playback-4d034aaf\` for
`probe-104.txt`, `probe-106.txt`, `control-107.txt`, `control-syslog.txt`,
`during.png`, `control.png`, build logs and `readback\`.

## 2026-12-12 — Controlled HTTP tracker

**Scope.** On `test/native-playback` at `d901738` plus the working changes,
`app/src/screen.cpp` uses the private one-piece descriptor in
`/app0/movian-tracker-test.request` to opt into one synchronous transfer
before the input loop. The native downloader gets an empty direct address,
original trackers only, TCP and RAM. The test does not change saved settings.
The WSL M7 7.0.273 [TCP setting](NETWORK_V59.md) informed this choice.
[TorrServer MatriX.151](https://github.com/YouROK/TorrServer/blob/MatriX.151/server/go.mod)
pins tsynik/torrent v1.2.34. The fixture follows its
[compact HTTP announce](https://github.com/tsynik/torrent/blob/v1.2.34/tracker/http.go)
and [handshake](https://github.com/tsynik/torrent/blob/v1.2.34/peer_protocol/handshake.go).

**Host.** Full `movian-build.cmd` passed self-check and build, exit 0 at
13:06:01 local time. Both signed files passed integrity checks. ZIP CRC
passed and the ZIP contained no request files. The standalone
[fixture](../tests/console_http_tracker.c) built with both WSL cc and public
SDK prospero-clang using `-Wall -Wextra -Werror`. A WSL client confirmed
rejection of a mismatched peer ID, then a valid handshake and piece SHA-1.
The initial Windows LAN fixture timed out at accept. PID 99 reported tracker
status 0 and rc 0x80431068. Windows blocked inbound Python on the active
profile. No firewall changes were made.

| Artifact | SHA-256 |
| --- | --- |
| `build/app/PPSA99456/eboot.bin` | `fe524d10092c09024fcb280bcf69f8ff8f43aae675d310dcb966fca78f9942e5` |
| `build/app/PPSA99456.zip` | `60f57678b2fa7bc786f24823b139e783b5b14cedf1ae09be928417993bb7e775` |
| `tracker.elf` | `c8c29c8cf7dce985e174a0b2ff511324bae243e2ffec62cc2f98330e84506505` |
| `movian-tracker-test.request` | `3b233ef78b22308237571dee90c9271378c1e62b4d24c9e6cedb2e337c11a1fb` |

**Reproduction.** Build the fixture separately from the package in WSL.

```sh
cc -Wall -Wextra -Werror tests/console_http_tracker.c -o build/tracker-host
build/tracker-host --descriptor > build/movian-tracker-test.request
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -Wall -Wextra -Werror -O2 tests/console_http_tracker.c -o build/tracker.elf
```

With the test title stopped, put the descriptor beside its eboot. After
checking processes and loader health, send the fixture with PS5Upload
`payloads_send` and launch PPSA99456 within 120 seconds. The fixture listens
only on loopback. It sends the peer address in the compact reply and serves
the synthetic piece only after the handshake matches the announce for info
hash `0cea2f24bb8b640c62fb6981cb59490a320f098f`. It exits after one run.

**PS5.** Upload jobs completed and independent downloads from
`/data/homebrew/PPSA99456/` matched the eboot (8,374,855 bytes) and descriptor
(154 bytes) hashes. The fixture appeared as PID 100 and exited. Despite
launch 502 responses, focus and syslog showed `createApp PPSA99456` and
`<101> EXEC /app0/eboot.bin`. CLI klog samples missed these launches.
Helper reads under `/mnt/sandbox/PPSA99456_000/download0/` returned exit 0.
The new section of `movian-ps5.log` and the matching `movian-dns.txt`
(mtime 1797077440) showed the following.

```text
1797077440 movian-ps5 playlist start
v52 tracker=1 status=200 rc=0 peers=1
v52 torrent RAM allocate bytes=16384 rc=0
[movian-jail] enabled=0 dropped=0 acknowledged=0 data_open=0 status=1 path=consumed
[movian-tracker] verified=1 bytes=16384 result=ok
```

**Control.** Stopped PID 101, removed only the test descriptor, confirmed
its absence and relaunched the same eboot. PID 102 was focused and syslog
showed its EXEC. The fresh log at 1797077488 omitted the tracker result.
Remote Play frames 0.3 (67 ms old) and 0.12 (74 ms old) were black.
The test establishes loopback HTTP discovery and verified delivery only.
Local evidence in `E:\ps5-tools\logs\tracker-fe524d10\` includes
`hostcheck.py`, `readback\`, `syslog.txt`, `probe-101.txt`, `control-102.txt`,
`rp-101.png` and `rp-102.png`.

## 2026-12-12 — Native HTTP GET

On `test/native-playback` at `d901738` plus the working changes in
`app/src/screen.cpp`, the existing GET probe now requires a separate
`/app0/movian-http-test.request`. It runs once after the first flip and DNS
probe, before the input loop. It checks for `Example Domain` within the bytes
returned by `plugins::http_request` (8 KiB limit) without logging the body.

**Host.** `movian-build.cmd` passed `self-check+build` with exit 0 at 12:59:31
local time. Both signed files passed integrity checks. The ZIP passed CRC
verification and contained no request files. SHA-256 values under `build/app/`
were as follows.

| Artifact | SHA-256 |
| --- | --- |
| `PPSA99456/eboot.bin` | `6fdde35600e6a01ce5a95970ed2e4bfcdf2ac90e54e3cc04168f3f91279ed720` |
| `PPSA99456.zip` | `a8c98c66f51559a9f3b7ba1aed1118afa854c4c1f52e19a58e351c2e0abc88e8` |

**PS5.** The title was already stopped. PS5Upload reported `ava1_refused_0`
for the eboot upload. The installed file matched the local size (8,373,831
bytes) and CRC32. An independent download from
`/data/homebrew/PPSA99456/eboot.bin` matched the full SHA-256 above.
Uploaded `movian-http-test.request` containing `PPSA99456` and LF beside it.
The launch call returned 502. Focus and syslog confirmed `createApp PPSA99456`
and `<97> EXEC /app0/eboot.bin` without retry. The CLI klog sample missed this
launch. The playlist start and probe file mtime both read `1797076821`.

`shell_run` read `/mnt/sandbox/PPSA99456_000/download0/movian-dns.txt` with exit 0.

```text
[movian-dns] probe begin
[movian-dns] ready=1 pool=3001 resolver=14 ntoa=0
[movian-dns] addr=172.66.147.243
[movian-jail] enabled=0 dropped=0 acknowledged=0 data_open=0 status=1 path=consumed
[movian-http] rc=0 status=200 bytes=577 example_domain=1
```

**Control.** Stopped PID 97, confirmed exit, removed only the HTTP marker and
relaunched the same eboot. CLI klog showed `createApp PPSA99456` and
`<98> EXEC /app0/eboot.bin`. The new log at `1797076926` retained the DNS and
consumed lines and omitted the HTTP line. PID 98 remained in focus.

Remote Play frames 0.8 (54 ms old) and 0.22 (52 ms old) were black on the
two launches. They provide no visual confirmation of the UI. Local evidence
in `E:\ps5-tools\logs\http-6fdde356-readback\` includes the downloaded eboot,
`launch.txt`, `probe-97.txt`, `rp-97.png`, `control-klog.txt` and `control-98.txt`.

## 2026-11-22 — v55 SMB2 and FTP

- Active checkout is `C:/Users/brinza/Documents/deep/movian_ps5-playback-publish`,
  branch `test/native-playback`. Existing v54 Settings changes were preserved.
- Inspected WSL M7 7.0.273 Network properties and its FTP login UI. Retained REA
  ELF identity and package inventory evidence under `build/v55-wsl-network`.
  [Network v55](NETWORK_V55.md) distinguishes runtime observations, dependency
  source references and unverified desktop behavior.
- Added eight saved SMB2/FTP connections, separate credentials, Remember me,
  background sorted listings, list/grid folder navigation and seekable network
  input to the existing FFmpeg/Videodec2 player. Added observed Network settings
  and an authenticated FTP server for sandbox-visible title/library/USB roots.
- Fixed FFmpeg FTP reply 125 handling and added Unix LIST fallback. Added PS5
  SO_NBIO handling and numeric address helpers for the static transports.
- The full self-check passed, including the existing torrent RAM-cache,
  multi-peer, tracker, DHT and Matroska EOF/seek regressions. Controlled SMB2/FTP
  tests passed for login rejection, directory types, filtering, long filenames,
  seek/read and private settings. The FTP server passed read/upload, REST,
  listing fallback and path-protection checks. Host UI/player tests exercised
  H.264/AAC playback, forward/backward seek, login editing and Remember me.
- The signed v55 package is `build/PPSA99456-v55.zip`, version `01.000.055`.
  Build and archive verification are local. No sandbox-lift integration is
  included, and production `PPSA99455` and installed plugins were not changed.
- Console status was checked twice. ShadowMount port 10101 was reachable; FTP
  2120 refused connections and diagnostics 42000 was unavailable. v55 was not
  uploaded or mounted. No v55 hardware picture, audible output or controller
  result is claimed. The latest published release remains v53.
- Next check is to upload and mount v55 when FTP 2120 is enabled, then open a
  disposable SMB2 share and an FTP folder, capture hardware decoder and audio
  logs, and exercise forward/backward seeking. Test the title's FTP listener
  separately because the sandbox may deny its control or passive binds.

Automatic discovery, SMB1, share enumeration, WebDAV/FTPS, attribute storage,
remote control and network file-management actions remain open. See the
[UI work list](UI_WORK_LIST.md) for the visible pending controls.

Verified v55 archive SHA-256 is `2959ab59c5c6062bda94414783a2a97e6f5524ba6539dee533ba2e54e33390b5`. The final REA package bundle is
`build/v55-wsl-network/package-verified-rea.json`. Earlier package bundles in
that evidence folder precede the final socket/address dependency rebuild.


## 2026-11-22 — v55 console deployment attempt

- Reverified the saved v55 archive SHA-256 as
  `2959ab59c5c6062bda94414783a2a97e6f5524ba6539dee533ba2e54e33390b5`.
- At `192.0.2.238`, FTP 2120 refused connections or timed out on repeated
  probes. FTP 2121 responded with ftpsrv 1.16-ng-stable. Asked which FTP port to
  use because the user specifically requested 2120; no transfer was attempted
  through 2121 while that choice remained pending.
- ShadowMount's POST games list succeeded. It reported the installed test
  folder as version `01.000.047`, not mounted. The old folder and installed
  plugins were left intact while upload access was unresolved.
- Prepared read-only disposable SMB2 and FTP shares on workstation
  `192.0.2.29`, ports 1445 and 21219. Their media includes a 60-second
  1920x1080 HEVC/AAC Matroska fixture and a nested six-second clip. Local scripts
  and deployment evidence are under `build/v55-console`.
- Inspected the running Chiaki window for direct controller access. It displayed
  a blank white surface and did not provide a usable PS5 view. No PS5 controller
  test, login result, hardware frame or seek result is claimed.
- Next action remains upload and mount of the verified v55 artifact once the
  FTP port is resolved. Sandbox-lift remains excluded.


## 2026-11-22 — v55 uploaded; v56 startup repair

- User authorized FTP 2121. Uploaded v55 after moving the installed v47 folder
  outside `/data/homebrew` for rollback. All 23 package files passed readback
  verification; execute permissions were set. ShadowMount accepted the mount.
- The user reported v55 failed to start. Captured a native SIGSEGV at address
  zero from PID 103. The loaded text extent matched v55. Register values and
  binary disassembly pointed to the first clock-render path; startup file logs
  subsequently confirmed that v55 had entered main and completed UI loading.
- Replaced the v54 clock conversion with the earlier `localtime` path and
  bounded manual 12/24-hour formatting. Added checks for midnight/noon,
  conversion failure, invalid time fields and small/zero output buffers.
- Full self-check passed, including the new clock cases, SMB2/FTP service tests
  and existing RAM-cache, DHT and Matroska regressions. Built and uploaded v56,
  version `01.000.056`, preserving the failing v55 as a separate archive and
  rollback folder. All 23 files passed readback verification; mount succeeded.
- v56 archive SHA-256 is
  `0c8c3f7e488d5e3d2b38a976b2987c7a52e7228c7ee7ada1c2a7d27edcc4bffb`.
  User confirmed v56 reaches Home. Its startup log confirms fonts, pad and UI
  initialization. The diagnostic TCP bind still returns error 13; FTP log
  fallback is available at `/mnt/sandbox/download/PPSA99456` while it runs.
- Configured disposable SMB and FTP connections without existing network
  configuration or real NAS credentials. Moved the read-only fixture services
  from WSL to Windows Python 3.14, using its existing network allow rule; no
  firewall setting was changed. Both Windows services passed local login and
  file-read checks. Installed plugins and existing media settings were kept.
- The first captured v56 hardware decode was the bundled local HEVC clip,
  reporting 1920x1080, hardware frames and 48 kHz PCM. This is a local playback
  result, not yet an SMB or FTP playback result. Network and seek test evidence
  remains pending while the user performs the controller sequence.
- No sandbox-lift integration was added.


## 2026-11-22 — TV camera enabled

- User enabled the laptop's RGB webcam for observing the PS5 television.
  Verified Integrated Webcam through DirectShow at 1280x720 with MJPG. A 720p
  request without MJPG produced a black frame; default 640x480 also worked.
- Observed the physical TV showing Movian Home, with Plugins, Local network,
  Settings, Movian library, Title data, USB, Continue watching and Bookmarks.
  Current brightness is sufficient. No claim of playback smoothness or sound
  follows from a still camera image.
- Added `scripts/ps5-camera.py` for one-shot or timed local snapshots, with
  capture time/resolution metadata and camera release on exit. Instructions
  are in `docs/PS5_CAMERA.md`. Frames stay under ignored `build/camera`.
- The user reported both SMB and FTP playback with sound and forward/backward
  seeking. Record this as a user-reported pass. A subsequent FTP log capture
  from the running title still contained only the earlier bundled local HEVC
  decode, not a network open. Hardware network playback is not yet independently
  corroborated. The actual decoder filename is `hevc-test-decode.log`.
- v56 is the currently uploaded startup repair, with Home confirmed by the user
  and camera. Next network run can be observed with the camera and correlated
  with FTP diagnostics. Sandbox-lift remains excluded.


## 2026-11-22 — Webcam-assisted SMB open crash

- Started a fresh v56 run with the webcam showing the physical TV and prepared
  read-only SMB/FTP fixtures available. The user selected Server 1 and reported
  an error/freeze. The camera then showed PS5 error CE-108255-1.
- Kernel capture identifies PID 113, a listing worker SIGSEGV at address zero,
  with return addresses `0x48d8d4` and `0x48cf85`. No fixture connection from the
  PS5 reached the server. The crash happened before network authentication.
- Mapping against the exact v56 ELF locates the path in `network::connect` →
  `smb2_init_context`. Its first `arc4random_buf` call used a null function
  pointer; the register snapshot matches the eight-byte client-challenge call.
- Added a PS5 adapter using the existing `kern.arandom` sysctl source, bounded
  reads and explicit failure. The pinned SMB dependency now uses this adapter,
  rejects context initialization if entropy fails, and rejects encrypted-PDU
  nonce creation on failure. FFmpeg's `av_random_bytes` uses the same adapter.
  This removes the unsupported entropy import without sandbox-lift.
- Added entropy checks for bounded and partial reads, zero/oversized results,
  failures, clearing partial output, and null/zero-length arguments. Full
  self-check passed, including clock, SMB/FTP service and torrent regressions.
- Preparing v57 for console retest. v56 SMB/FTP success is not claimed; the fresh
  SMB test failed before connection and supersedes the earlier ambiguous
  user-reported pass. Raw evidence is under `build/v56-camera-test`.


## 2026-11-23 — Continue v57 with FTP logs

- User deferred webcam-photo testing in favor of a later visual approach.
  Confirmed no `ps5-camera.py` process is running. Updated camera instructions
  and handoff to keep capture disabled; existing evidence and helper are retained.
- Verified console FTP 2121 and ShadowMount are reachable. The installed
  metadata is `01.000.057`, the test title is mounted, and its startup log shows
  v57 entering main, loading fonts, initializing the controller and reaching UI.
- v57 had been built, uploaded with 23-file readback verification and mounted
  after the entropy fix. Its archive SHA-256 is
  `d1f7315a300db9691a9b4d7430dd4ce1ea671b203b5f2fd99f781542ea1d3d94`.
- Retrieved the current FTP logs into ignored `build/v57-live`. They contain
  network file opens and hardware H.264 frames, plus later torrent playback
  attempts. These mixed historical traces do not establish a protocol-specific
  1080p HEVC pass. Kernel TCP 3232 is currently unavailable.
- Read-only SMB2 1445 and FTP 21219 fixtures on the workstation remain reachable.
  Preserved the user's configured connections and installed plugins. Started
  a fresh incremental FTP log capture and requested a focused SMB browse,
  1080p HEVC, audible-sound and forward/backward seek run before testing FTP.
- No application rebuild or sandbox-lift integration was introduced in this
  continuation. Separate SMB/FTP results remain pending the focused tests.


## 2026-11-23 — v57 network results and v58 network packages

- User separately confirmed SMB browsing/playback, audible sound and seeks,
  then FTP browsing/playback, sound and forward/backward seeking.
- Fresh FTP logs retain successful SMB initialization/authentication, a 1080p
  HEVC hardware first frame with 48 kHz PCM and a separate 720p HEVC EOF run
  with 900 hardware frames. Later FTP listings succeeded, H.264 hardware frames
  appeared and seek targets 10/0 completed. Audible output is user-reported.
  The short HEVC trace does not prove sustained 1080p EOF, and the FTP trace
  does not independently identify the exact requested HEVC fixture. Logs are
  under ignored build/v57-live and build/v58-console/v57-*.
- Fixed local-only stat/fopen paths for plugin ZIPs, torrent metadata and the
  torrent transfer worker's metainfo read. A bounded reader reuses the existing
  authenticated SMB2/FTP File backend, with 8 MiB ZIP and 1 MiB torrent caps.
  Metadata stays in RAM; torrent payload cache policy remains unchanged.
- Network previews now run on a worker. Circle dismisses the result without
  freezing menus; a late response is discarded. ZIP installation uses the
  existing validation and temporary-write/rename flow. Existing plugins are
  retained. Saved servers are available in Plugins → Install from ZIP.
- Fixed remote directory extension filtering and null error-output handling,
  preventing a ZIP picker null access. Added protocol/size-only open diagnostics.
- Full self-check passed: bounded input faults/cleanup, entropy, clock,
  SMB2/FTP login/read/seek, actual remote ZIP installs, invalid/oversize rejection,
  installed-copy preservation, network ZIP filtering, FTP server regressions,
  RAM cache, multi-peer/DHT/private exclusion and Matroska EOF/seek.
  Shared-source UI tests passed remote torrent lists, ZIP preview/install,
  cancellation and network roots for both protocols (build/v58-ui).
- Inspected the installed WSL M7 build using REA ELF identity and live property
  captures. Its discovered: page exposes server rows with SMB2 host URLs.
  One selected server stayed loading, so successful share enumeration/prefill
  is still unverified. Documented the scanner as later work at the user's request;
  no old andoma source or new discovery implementation was used.
- Built and signed v58, contentVersion 01.000.058, isolated PPSA99456.
  build/PPSA99456-v58.zip SHA-256:
  ca72e93f24777fe93db15d6f4fa9fc0a75b5757e7473612af1d78df4078cda13.
  Uploaded and readback-verified all 23 files via FTP 2121, chmod 777, to a
  staging folder outside homebrew. v57 remains mounted. Requested Close Game
  before replacing the active folder and mounting v58. New console import
  tests remain pending. Sandbox-lift excluded; webcam capture disabled.

- Additional host integration passed: the actual transfer worker refetched the
  descriptor over SMB2 and FTP, then downloaded and hash-verified a controlled
  100-byte fixture in RAM on each path without creating download0/torrents.
  This tests the remote-descriptor handoff, not hardware playback. The seed
  process exited after the run; helper is build/v58-ui/peer-test.py.


## 2026-11-23 — v58 activation after Close Game

- User confirmed Movian was closed and requested v58 activation and separate
  SMB/FTP ZIP-install/torrent checks with RAM selected.
- Verified the staged title metadata, moved the old PPSA99456 folder outside
  homebrew as rollback, and renamed the verified v58 staging folder into
  /data/homebrew/PPSA99456. Only the isolated test title was changed. Persistent
  download0, credentials and installed plugins were not modified.
- ShadowMount scan returned HTTP 200. The immediate mount attempt returned
  409 while the scan was settling; after checking the test title state, the
  mount returned HTTP 200 with status 0 and mounted true. Active folder
  metadata is 01.000.058. ShadowMount's cached catalog version still reads
  01.000.047; do not treat that stale field as the installed build version.
- Activation and mount records are retained in ignored build/v58-console.
  The prior archive/readback hash remains unchanged:
  ca72e93f24777fe93db15d6f4fa9fc0a75b5757e7473612af1d78df4078cda13.
- Started fresh FTP diagnostics capture at build/v58-console/capture. Requested
  the user open v58, verify its footer and select RAM, then remain on Home.
  No v58 startup or console import result has been captured yet.
- Prepared controlled files in the existing read-only fixture share Imports:
  movian-network-v58.zip (API v2, distinct plugin ID) and
  movian-v58-ram-playback.torrent (real bundled 1080p HEVC media, private
  descriptor so the fixture does not use public DHT/retrackers). A controlled
  LAN tracker/peer is available for this descriptor only. These fixture reads
  are not a PS5 test result. User connections and existing plugins remain intact.
- Next: confirm Home and saved RAM setting, baseline installed plugin ZIPs,
  test one SMB ZIP install and torrent open/transfer, capture the matching
  logs, then repeat over FTP separately. Sandbox-lift remains excluded.
  Webcam and Chiaki control remain disabled.


## 2026-11-23 — v58 imports confirmed; v59 native HTTP and tracker chooser

- User confirmed v58 Home and RAM, SMB ZIP installation, and separately FTP
  ZIP installation plus FTP torrent file-list opening. Existing v58 UI logs
  contain successful package/import entries, but those entries predate the
  latest Home restart; the new per-protocol confirmations are user reports.
  The before/after private plugin listings retain the same 14 entries.
- Captured the failing SMB 19.1 GB torrent: RAM allocation succeeded at 64 MiB,
  but HTTP announces returned 0x8041013d/status 0 with zero verified pieces.
  Several real plugins returned the same error in 1–2 ms. Hardware playback
  was not demonstrated in that run. Saved RAM/cache/peer settings were read
  without overwriting the user's profile.
- Compared the installed WSL M7 BitTorrent settings through its live property
  API, rechecking the binary hash against retained REA ELF identity. Recorded
  exact numeric ranges, tracker chooser labels and retracker-policy differences
  in docs/NETWORK_V59.md. Opened the controlled reference torrent and observed
  a one-video file list using torrentfile:// input. Reference playback via the
  API remained unverified. No old andoma source was used.
- Fixed the missing sceNetInit-before-pool ordering using the public SDK's
  http2_get sample as the platform reference. Initialization is shared and
  mutex-protected, retries after failure and remains alive across requests.
  Added native HTTP failure-stage diagnostics without URLs or credentials,
  response reset and initialization/resource-cleanup regressions. The old
  error's failing native call is unknown; this remains a console fix candidate.
- Implemented the observed TCP & UDP / TCP / UDP tracker control, persisted
  in settings and passed into both transfer paths. It filters effective
  announces without changing privacy, DHT or direct-peer settings. Added
  effective cache/peer/protocol diagnostics and filter/persistence tests.
- Full self-check and shared-source UI checks passed. Built and signed v59,
  contentVersion 01.000.059, isolated PPSA99456. Archive SHA-256:
  b54442548d0689e75e99c53ff52fa4564c43a21bb40eacb3c2ca7f4743b4b5bf.
  All 23 files were uploaded via FTP 2121 with execute permissions and verified
  byte for byte. After Close Game confirmation, moved the old folder outside
  homebrew, activated v59 and mounted successfully (HTTP 200/status 0).
- v59 startup is captured through FTP: main, fonts, pad and UI load succeeded.
  Remote diagnostics still cannot bind (error 13); FTP fallback remains active.
  Fresh capture is build/v59-console/capture (session 42246). The user was asked
  to select RAM and TCP & UDP, start the same SMB Avanpost torrent and leave the
  title open. Its HTTP-stage, verified-piece and hardware result is pending.
  Installed plugins and private settings preserved; sandbox-lift excluded.


### v59 runtime follow-up — numeric tracker and hardware EOF pass

- Avanpost remains unsuccessful: native init rc=0, failed HTTP stage is send
  request (0x8041013d), UDP tracker DNS failed, DHT bootstrap nodes=0; no peers
  or verified pieces. Initialization alone did not fix hostname requests.
- Corrected test infrastructure: Windows rejected the old fixed peer/tracker
  port (WinError 10013). The replacement binds port 0 and records actual ports.
  Uploaded only a small private metainfo probe to /data/movian, with readback.
- The numeric-IP probe passed on v59: tracker HTTP 200/one peer, RAM cache=0,
  2,654,208-byte RAM allocation, 1080p HEVC hardware first frame, PCM, playback
  before transfer completion and a completed hash-verified transfer. The seed
  served 162 blocks/2,640,741 bytes. Decoder drained at 180 hardware frames;
  PCM drain submitted 288,768/nonzero 288,108/dropped 0/result 0.
- This is a small-file RAM/hardware EOF pass, not a 19.1 GB rolling-cache/seek
  pass. Audibility remains a user observation still to collect. Evidence was
  frozen at build/v59-console/probe-success before the WSL comparison run.
- Corrected WSL reference probe entered a video page, changed pause → play and
  advanced media time 0.833 → 3.367 seconds via its observed torrentfile:// URL.
  No visual picture/audio/seek pass is claimed from these properties alone.
- DNS is the strongest remaining lead: numeric HTTP works, while hostname
  HTTP/UDP/DHT fail. Asked for PS5 primary/secondary DNS and update-blocking
  context. No system network setting or registry was changed. Installed plugins
  remain preserved; sandbox-lift remains excluded.


## 2026-11-23 — Movian-to-Movian STPP investigation

- User deferred DNS work and prioritized reproducing WSL Local network → matv
  remote control for future PS5 automation. Used the running WSL M7 7.0.273
  and actual Android peer whose HTTP root identifies M7 7.0.289. No old andoma
  source was used. The attached 7.0.288 APK was not treated as that live build.
- WSL HTTP now listens on 44456; discovered it from the selected process sockets.
  The matv service has type movian, stpp:id:<instance-id>, and resolves to a
  direct stpp URL. Captured version-3 STPP over WebSocket at /api/stpp.
  Native legacy upgrade omits Host/WS version and sends Sec-WebSocket-Key: 1.
  The raw proxy sample has 440 subscriptions and 509 property notifications.
- Live UDP capture confirmed the 88-byte STPP discovery packet, multicast
  239.255.255.250:42000, unicast replies and advertised HTTP port. Individual
  flag meanings remain static deductions. Device IDs/endpoints/raw frames
  are retained only in ignored build/remote-control-rea.
- Controlled real-TV test: STPP opened General settings, changed Show filename
  extensions 1→0→1, and independent HTTP reads verified both changes. STPP
  opened KinoZal.TV; Back returned to the prior page. Final state is WSL
  connected directly to matv and Android on KinoZal.TV. Preference restored;
  no credential, plugin, update, permission or network setting was changed.
- Live subscriptions advanced the clock by two seconds and delivered log-buffer
  collection growth 43→44 after navigation without polling. Log entry fields
  are prefix/message/severity. Explicit unsubscribe stopped clock updates.
  Android /api/screenshot returned 404; pixel/audio mirroring is not established.
- REA: native-action PCAP 487 packets/complete coverage, evidence
  ev_c3ce5db4623bf60ac9167cb842605e30c93dae9dc7f42591c391b54ff79e50bf;
  discovery six packets/complete,
  ev_ec21ff9e20fcd28de9f714321429b5b52be3f9a7c277930cfda453ed0a63547b;
  selected WebSocket binary frames,
  ev_13fd9109076db098c10a9177a7772395b5d207e3a9f4f17f7c02d34faa7143d0.
  Native-connection capture has partial coverage; see REMOTE_CONTROL_STPP.md.
  Static protocol details came from identity-bound ELF/GNU disassembly after
  Windows REA Ghidra explicitly rejected ELF; no REA decompilation is claimed.
- Added scripts/movian_stpp.py: optional websocket-client dependency, read-only
  default JSON event stream, explicit navigation/actions/int writes and typed
  codec. Six standard-Python wire tests passed, now in scripts/self-check.sh.
  Reusable Client also passed actual Android subscription/unsubscription and
  navigation/Back tests. No PS5 app source or package was changed for this tool.
- Documented exact evidence, protocol and three-part implementation plan in
  REMOTE_CONTROL_STPP.md and static details in STPP_ARTIFACT_FINDINGS.md. Added
  one acceptance test per remote feature to SPEC.md. Next unfinished test is
  real WSL viewer interoperability with our host-preview server/property graph.
  PS5 transport/server remains unimplemented. Existing bind error 13 motivates
  an optional outbound paired bridge rather than sandbox-lift. App relaunch and
  pixel/audio inspection need separate supported paths. Installed PS5 v59 stays.


## 2026-11-23 — v60 STPP server and shared UI callbacks

- Implemented the first STPP server/property slice in test title PPSA99456.
  The queue copies commands into the UI thread; existing settings/navigation
  callbacks share saved state with the local controls. See [v60](STPP_V60.md).
- Unmodified installed WSL M7 7.0.273 rendered eight Home services and
  Settings/General. Actual native toggle tag13 changed extensions On→Off→On;
  the saved file and pushed view agreed. Back returned Home. Repeated this
  after the final vector/pthread server adaptation. [Evidence](STPP_V60_NATIVE.md).
- Full optional host self-check passed before packaging; final core ASan,
  UBSan/leak/socket and real UI callback tests passed again. Native compile,
  link, conversion, signing and integrity passed. SDK C++ strings are linked
  after platform imports; the required system-module set matches v59.
- Version 01.000.060 ZIP is 7,706,570 bytes; SHA-256
  `73b8b7a940703cf24abe6668ee53368ed74a451096b6c82c5e3b8421d419ef19`.
  Eboot SHA-256
  `7befb1d484baf4173beeda810d7950dc5807542802ecea0c255d450b40dab7e3`.
- Latest user request supersedes historical no-lift/preserve-plugin rules for
  this experiment. Added optional one-shot access and fresh-reset requests,
  excluded from public ZIPs. Access preloads modules and retains an open probe
  log/root descriptor; failed title-path restoration exits before the UI.
  Existing filesystem proof never counts as verified credential elevation.
- Archived and independently verified 28 inactive console backup folders, then
  removed only those folders (404,024,807 bytes). Consolidated 44 saved packages
  and the independently verified closed v59 profile image under
  `D:/GPTDEEP/PS5-Movian-Backups/2026-11-23`. Media and production title untouched.
- PS5 went offline before v60 upload: FTP2121 and ShadowMount10101 unavailable.
  v59 remains installed. Fresh-reset/access/listener/console remote tests are
  pending; no v60 PS5 playback or audibility claim. DNS/Avanpost stays deferred.
- Published source commit `44cdefb` / tag `playback-test-v60` and verified all
  four GitHub release assets, including the server-side ZIP SHA-256 digest.
  [Release](https://github.com/brinza666/movian_ps5/releases/tag/playback-test-v60).
  Updated repository description/homepage and main README/website. The first
  Pages deploy hit artifact-metadata visibility timing; a bounded metadata wait
  repaired it. Pages run `45241805249` completed successfully.
  [Project page](https://brinza666.github.io/movian_ps5/).


## 2026-11-24 — v60 upload and access/fresh-profile console test

- FTP2121 and ShadowMount10101 are reachable again. Closed title state was
  checked before staging. Kernel-log3232 and the payload-loader9021 endpoint
  are closed; access-helper availability must be judged from its runtime log.
- Saved a new closed 336,789,504-byte profile image in the consolidated PC
  backup folder and verified it against a second independent FTP read. The
  current image differs from the previous backup, which remains preserved.
- Uploaded published v60 ZIP SHA-256
  `73b8b7a940703cf24abe6668ee53368ed74a451096b6c82c5e3b8421d419ef19`.
  Readback verified all 29 package files (signed files against their decrypted
  load segments where needed), execute permissions and metadata01.000.060.
  Uploaded/readback-verified the separate exact one-shot access and fresh-reset
  requests. They remain absent from the public ZIP.
- Unmounted closed v59, activated the staged v60 folder, scanned and mounted
  PPSA99456 successfully. Archived, independently verified and removed the
  temporary v59 rollback folder from console storage (14,881,877 bytes).
- FTP startup/access/reset capture is running. A mounted title is not a
  startup result: awaiting its initial PS5 launch before checking markers,
  helper/root restoration, TCP42000 binding and native WSL control.


## 2026-11-24 — v60 startup diagnosis, v61 fresh reset, v62 access correction

- Recovered the private access log while v61 was open. v60 completed its
  elevation request but its original-root check failed. Both RTLD_DEFAULT
  root-function and loader-API lookups failed; the title intentionally requested
  shell exit before fonts/UI. This was not a verified decoder/STPP crash.
- v60's fresh reset was incomplete: old plugins remained and no completion
  marker existed. Replaced opendir/readdir/lstat reset traversal with the
  established console directory reader and no-follow opens. The access probe
  now proves an actual directory read. Added bounded, multi-batch and symlink
  preservation tests and durable startup/reset/access stages.
- Signed/readback-verified/mounted v61 (01.000.061), ZIP SHA-256
  `45abf4e030aa08f1c5ec8531df70729d97e7a8bd063b5391488cfa008155896f`.
  Console startup reached fonts, pad and UI. Fresh-reset log and completion
  marker confirm success; the previous plugins-v23 tree is absent.
- v61 logs show existing file access, not a helper credential change. Both
  STPP42000 and diagnostics42001 fail to bind with errno13. Thus filesystem
  success cannot be used as the access experiment's completion criterion.
- v62 explicitly requests the same pinned one-shot helper/owned PID protocol
  without the existing-filesystem shortcut or resident request marker. Added
  tests for existing-access bypass, acknowledgement/PID mismatch, corrupt proof,
  unsupported capability and null helper path. The privileged helper is unchanged.
- Replaced failed RTLD_DEFAULT loader lookup with public SDK imports and loaded
  module symbol resolution. Verified the fallback kernel_sys file exists on
  the console; no static kernel_sys startup dependency is introduced. Added
  file-only startup capture before helper execution, with no listener/worker.
- Full self-check (optional network/Matroska/UI fixtures and public client
  regressions) and signed v62 packaging pass. ZIP 7,706,558 bytes, SHA-256
  `2757c2c476427786a863c5c909af6e9ca0f8c6fa2dd70c8637315f03c99f33ae`;
  eboot SHA-256
  `b6e4fe60c66e90935f36c5bc72a6cc99c6a3f6cceb4bd7208f961cd82d64af4c`.
- User permits autonomous further work while unavailable10h. Verified current
  ShadowMount1.7beta12 API capabilities and remote unmount; bounded kernel/debug
  logs are available through its API even with TCP3232 closed. PFS presence alone
  is not proof that a process is live. Autonomous launch support is being checked.
- v62 is readback-verified, activated and mounted with the one-shot access request. The
  successful fresh v61 state is preserved. Native helper/bind/WSL control remain
  pending the next actual v62 launch; no remote-control pass is claimed yet.

## 2026-11-24 — v63 orderly Quit and autonomous control findings

Implemented and tested General Quit, sidebar Exit and native STPP activation
through one production callback. Shutdown cancels torrent work, drains FTP and
network listings without blocking UI updates, joins completed owned workers,
waits for IME ownership, saves settings and requests shell exit. Shell refusal
restores input/server; successful asynchronous exit keeps main alive. The full
optional host self-check and signed SDK build passed. See [v63](UI_V63.md) for
package hashes, evidence and test boundaries.

Read-only investigation identified installed PS5Upload Minion 12.6.23 on 9180,
its exact-title launch guard and app-ID close API. ShadowMount only mounts the
filesystem. Console services became unreachable before the launch request, so
v62 remains mounted without startup/helper/bind/WSL verification, and v63 has
not been uploaded. No new console picture, sound or STPP result is claimed.
The latest one-shot access experiment remains authorized and separately gated.
Completed the pending-settings inventory and per-feature tests from actual
WSL/shipped-view evidence, without using old andoma source.

## 2026-11-24 — v64 native details and plugin Uninstall

Implemented P02's installed/local-package details and scoped Uninstall using
installed WSL M7 7.0.273 runtime/shipped-view observations and retained REA
artifact identity. Removed unverified Check for updates/Changelog detail actions.
Author/status/version order and a single action now replace the old details menu.
Uninstall runs on the plugin worker and removes only its package/private files,
invalidates cached pages/artwork and clears its KinoZal session when applicable.
Descriptor-relative, no-follow cleanup passed escape/link/depth/failure/retry tests.

Full optional self-check passed. Shared UI tests installed real ZIPs, ran routes
and stores, removed fixtures locally and by native dynamic STPP event, checked
pushed status/old-reference isolation and ran the retained plugin again. The real
unmodified WSL viewer then rendered the remote native plugin details; clicking
Uninstall removed that fixture's ZIP/settings/stores, showed Not installed and
cleared Installed version. Another fixture survived. Native WSL returned to its
local Home and the owned acceptance server stopped. A saved capture helper had
old import-time actions; those were removed from its test copy before the final
explicit native sequence was repeated. No new REA runtime trace is claimed.

Signed v64 package passed integrity: 29 files, 7,713,845 bytes, SHA-256
422c96f03f906c9686f7e475770fc5c169848dd7cfd04887948c9ab3d82f6bae.
Eboot SHA-256 605a9affb1765d331b1575fa9b4ff08ecdd9e612f83215ff3d0712e492814b1f.
No authorization/reset request is packaged. The authorized explicit access
experiment remains gated. v62 is mounted; v64 is not console-tested/uploaded.
After the user reported PS5 online, the saved address's services alternated
between refusal and timeout, ending in timeouts on FTP2121, SMP10101, Minion9180.
Current IP clarification is pending. See [v64](UI_V64.md) for remaining checks.

## 2026-11-24 — v64 publication and lifecycle guard

Published the v64 prerelease with binary ZIP, matching dependency source archive
and SHA256SUMS. GitHub asset digests match local files. Updated development/main
README and project page; Pages workflow45435801322 succeeded on attempt2 after
an initial transient backend deployment failure. HTTP200 page includes v64.
The v60 release now records its actual startup failure and links to v64.

Added a host-only Minion control CLI restricted to PPSA99456. Six tests pass for
other-game refusal, exact app-ID recheck, malformed/ambiguous state and verifying
a process transition rather than trusting an ACK. A real status call failed at
token GET; no launch/close command was sent. Both Windows and WSL now report
connection refused on saved-address FTP2121, SMP10101 and Minion9180. Current-IP
clarification remains pending. The PS5 active build remains mounted v62.

## 2026-11-24 — v64 uploaded/mounted/running; WSL STPP failed

FTP2121 was reachable. Verified the published ZIP hash, independently backed up
the closed profile image to PC, staged v64 with executable permissions and
verified all29 packaged files. Final readback with SELF decryption disabled
matched the exact signed ZIP bytes. No fresh-reset request or repeated wipe.

Restored the running ShadowMount1.7beta2 LAN API by backing up its config and
adding its supported legacy api_bind_address alias; the newer bind_address key
had been ignored. The initial Device busy response was caused by another active
utility. That utility was no longer active when the guarded close was about to
run; no close request was sent. v64 was promoted to the active test folder and
mounted with status0. The existing Minion12.6.23 ELF was verified against its
release digest and started through the existing loader. Minion launched the test
title; fresh process observations and v64 diagnostics confirm main/fonts/pad/UI
initialization and a still-running title. No physical-screen/audio claim.

STPP42000 and diagnostics42001 still fail bind with errno13. Both saved remote
options are enabled. The prior v62 consumed marker remains, so v64 skipped the
access helper. Recovered earlier v62 evidence stops during root restoration
without success proof; no unchanged helper retry was attempted. Real WSL M7
7.0.273 attempted the PS5 URL and logged Connection reset by peer. STPP handshake,
remote navigation and setting mutation FAILED/not reached. WSL returned to local
Home; v64 remains running. [Full results and next acceptance](STPP_V64_CONSOLE.md).

Fixed the host lifecycle wrapper's false rejection of native HTTP200 {} launch
ACKs; process verification remains mandatory. Seven focused tests pass on both
Windows and WSL. v61/v62 rollback folders were independently archived to the
consolidated PC backup and removed from PS5, with the ftpsrv226 deletion-response
recovery recorded in the backup manifest. Public packages are unchanged.
