# Status

## 2026-12-19 - KinoZal seek acceptance blocked by console readiness

The v75 evidence below confirms KinoZal plugin selection, torrent file browse and a first picture before download completion. The previous R2 attempt happened after playback had reached "Torrent interrupted." The open test is a seek during active peer playback, with a completed input seek and a new decoded picture while the torrent is still downloading.

Full self-check and PPSA99456 build passed from clean revision `8399ffa` (build ID `8399ffa 2026-12-19 13:59`). The WSL self-check confirmed that an uncached seek requests piece 8 before read-ahead pieces 9 and 10, and that complementary peers and DHT-only discovery can supply pieces for a distant seek.

- Previous local eboot SHA-256 `52251081a663412a07f5426c30197814ccd7e0d674404e40148ec8d23e9a3e3f`
- New eboot SHA-256 `48e23f0d8244d1f2fc6d65d71b3e64dea28267185fc44a115d4052211aebd764`
- New ZIP SHA-256 `7981c9616652aca080fb879ff946e5be556b4f1f82bbc87cd9786bca5bb6926b`

PS5Upload MCP 13.1.30 first reported `ava1_unreachable`. After the wake request, status reported `awake` with `helper_not_ava1`, and the engine reported no available helper or loader. Remote Play ended with `no_session_id` before a frame was available. There was no deployment or PPSA99456 input. Console verification requires the PS5Upload helper to be online.

Desktop reference: WSLg Movian M7 7.0.273 started with its existing profile after a private backup. A desktop capture showed the KinoZal.TV and RuTor.org tiles on Home. The desktop log at `~/.cache/movian/log/movian-0.log` recorded the launch. Plugin playback and seek were unverified in this run.


## 2026-12-16 - v75 d79d8fc one R2 did not seek the interrupted KinoZal picture

PS5Upload MCP only. No rebuild, no upload, no relaunch, no Remote Play. engine_status 13.1.30, nothing streaming, last Remote Play end code=in_use. processes_list: eboot.bin pid 112, app id 20, title PPSA99456; one kstuff.elf (pid 86) and one elfldr.elf (pid 85). Live mount /mnt/sandbox/PPSA99456_004. Footer not re-read off the movie PNG; this is the same pid 112 whose last identified footer is `v75 d79d8fc 2026-12-16 06:21`. Pid 112 left running. console_pad_release at the end returned removed false (nothing held).

Pre-R2 grab 9 hash 0204c05f frame 161840 unix 1797405850 uptime_ms 14366422 png_bytes 691678. Movie picture (river, title card, NTV mark). Player chrome: `Приговорённый 2021_Nataleksa_.mkv`, 0:20 / 1:22:00, HW 1264 720x576, center status `Torrent interrupted`. No BitTorrent file row and no tab bar. Saved copy `E:\ps5-tools\logs\movian-frame-pre-r2-grab9-0204c05f.png`.

`v59 direct peer verified download` was absent (grep v59 exit 0, that phrase not in the output). The playback lines already present are `1797404113 v59 tracker discovery started`, `1797404115 v59 open video Приговорённый.2021_Nataleksa_.mkv`, `1797404115 v59 peer playback started before download completed`. The R2 was into an incomplete download. No later picture, so this is not a piece-priority result.

One console_pad R2 (user WMAPA, bind true, keep_s 90, duration_ms 120). Reply: bound false, new_pad true, player 4, slot 4, user 348056051, took_ms 220. No second button. sleep 8 completed. Grab 10 hash 0204c05f frame 162808 unix 1797405888 png_bytes 691678 (same hash and size as grab 9). sleep 12 returned HTTP 502 `SHELL_RUN: timed out after 10s` and was not repeated. Later grab 11 hash 0204c05f frame 164752 unix 1797405965 png_bytes 691678.

grep v52 on hevc-test-decode.log has no `v52 input seek complete`, no `v52 torrent picture after seek`, and no `v52 input seek failed`. Lines present: `v52 picture mapping allocated`, `v52 hardware decoder ready`, `v52 hardware display buffer`, `v52 stereo PCM`, `v52 first hardware frame`, `v52 hardware drain`, `v52 AudioOut drain submitted`. grep seek on that log exited 1. grep Seeking on movian-ps5.log exited 1, so the progressive refusal `Seeking is unavailable during progressive playback` was not logged. On-screen status stayed `Torrent interrupted`.

Miss: post-R2 PNG hash did not differ from the pre-R2 movie picture.

## 2026-12-16 - v75 d79d8fc first Cross on the mkv file list starts peer playback

PS5Upload MCP only. No rebuild, no upload, no relaunch, no Remote Play. engine_status 13.1.30, nothing streaming, last Remote Play end code=in_use. processes_list: eboot.bin pid 112, app id 20, title PPSA99456; one kstuff.elf (pid 86) and one elfldr.elf (pid 85). Live mount /mnt/sandbox/PPSA99456_004. Footer on the pre-Cross file list (grab 7, already on disk): `v75 d79d8fc 2026-12-16 06:21` with no +dirty. Pid 112 left running. console_pad_release at the end (slot 4 removed).

Cycle 11's touch produced grab 7 and the executor then stalled in a host timer, so this Cross is the first press on that file list. Re-read of movian-frame.json before the press was still grab 7 hash ae10444c frame 84768 unix 1797403565 uptime_ms 12081844. That grab is BitTorrent, row `Приговорённый.2021_Nataleksa_.mkv`, 989922328 bytes, highlighted, right-hand word Local.

Log already recorded before this press, unix 1797402312: `v73 cross type=video class=browse-root depth=3 row=1 busy=0`, `v73 cross-branch join-ok`, `v59 opened torrent file list`, `Torrent files=1 video_candidates=1 largest_row=1`. No `v59 peer playback started` line before this Cross.

One console_pad Cross (user WMAPA, bind true, keep_s 90, duration_ms 120). Reply: bound false, new_pad true, player 4, slot 4, user 348056051, took_ms 220. No second button. After sleep 8, grab 8 hash 509fd2bc frame 118000 unix 1797404124 uptime_ms 12640989 png_bytes 691678. The PNG is a letterboxed movie picture (river, stereo mark, Berg Sound title card, 12+). No BitTorrent file row and no tab bar.

grep v59 after the Cross:

- `1797404113 v59 tracker discovery started`
- `1797404115 v59 open video Приговорённый.2021_Nataleksa_.mkv`
- `1797404115 v59 peer playback started before download completed`

Pass: the post-Cross line is `v59 peer playback started before download completed` and the picture has no file row.

## 2026-12-16 - v75 keyring seed stopped: KinoZal.TV.stores missing

PS5Upload MCP only. No rebuild, no keyring write, no relaunch, no pad, no Remote Play. engine_status 13.1.30, nothing streaming, last Remote Play end code=in_use. processes_list: eboot.bin pid 108, app id 49172, title PPSA99456; one kstuff.elf (pid 86) and one elfldr.elf (pid 85). Payloads left running. Pid 108 left running.

Sandbox mounts: PPSA99456_004, PPSA99456_002, PPSA99456_003, PPSA99456_000, PPSA99456_001. Only PPSA99456_004 has download0 (dir size 512, mtime 1797399628). Live mount /mnt/sandbox/PPSA99456_004. Footer not re-grabbed this step; the previous grab on this pid was `v75 d79d8fc 2026-12-16 06:21`.

plugins-v23 (dir size 512, mtime 1797397365) names: KinoZal.TV.settings, KinoZal.TV.zip. No KinoZal.TV.stores. keyring and httpcookies are absent, so neither was stated. No host bin, no /data/kz-keyring.bin, no cookie rename. Stopped before seeding.

## 2026-12-16 - v75 d79d8fc watch-row Cross is type=account, no keyboard on the grab

PS5Upload MCP only. No rebuild, no upload, no relaunch, no Remote Play. engine_status 13.1.30, nothing streaming, last Remote Play end code=in_use. processes_list: eboot.bin pid 108, app id 49172, title PPSA99456; one kstuff.elf (pid 86) and one elfldr.elf (pid 85). Live mount /mnt/sandbox/PPSA99456_004. Footer on the grabs: `v75 d79d8fc 2026-12-16 06:21`. Pid 108 stayed the focus app after the Cross.

In-app frames on that launch (hash is the grab json hash). App uptime_ms is not the launch age; frame/60 matches the 1797399198 start.

- grab hash 0c9a0386 frame 17392 unix 1797399488: KinoZal.TV root, search row highlighted
- grab hash f564287b frame 20136 unix 1797399534: Новинки кинопроката highlighted (one Down from search)
- grab hash 3c9ee8bb frame 21480 unix 1797399556: release list, first release highlighted
- grab hash 4b46e891 frame 23040 unix 1797399582: release page, first row type account, then YouTube, YouTube трейлер, Yohoho. No video row in the six rows
- grab hash a78bfd63 frame 25680 unix 1797399626: same release page after the Cross. No username keyboard in the app framebuffer

Pad: console_pad user WMAPA bind true keep_s 90 duration_ms 120. Each reply was bound false. The highlight still moved. console_pad_release at the end. No terms page.

Cross at log unix 1797399612 on the highlighted first row (not a video row):

- `1797399612 v73 cross enter depth=3 busy=0 import=0 categories=0`
- `1797399612 v73 cross type=account class=other depth=3 row=1 busy=0`
- `1797399612 v73 cross-branch other`

No `KinoZal.TV username keyboard did not open`, no `sign-in target rejected`, no `sign-in keyboard failed`. plugin-http.log has no new path token from this Cross. The older torrent-fetch token is still `null`. No `download.php` token. The highlighted title is not `KinoZal download link missing`. Pid 108 left running on PPSA99456_004.

## 2026-12-16 - v74 8362fa9 watch-row Cross is v73 cross-branch join-ok

PS5Upload MCP only. No rebuild, no upload, no relaunch, no R1/R3, no Remote Play. engine_status 13.1.30, nothing streaming. processes_list: eboot.bin pid 100, app id 16404, title PPSA99456; one kstuff.elf (pid 86) and one elfldr.elf (pid 85). files_stat /data/homebrew/PPSA99456/eboot.bin size 8480199 mtime 1797396378. Live mount /mnt/sandbox/PPSA99456_001 (512 bytes). Pid 100 was still that eboot after the Cross (ps5u-vinput pid 102 seated beside it).

Footer on every grab: `v74 8362fa9 2026-12-16 05:46` with no `+dirty`. In-app frames (hash is the grab json hash):

- grab 5 hash 5bb7c39a uptime_ms 6326748 unix 1797397810: KinoZal.TV root, search row highlighted
- grab 6 hash f25b55b0 uptime_ms 6370525 unix 1797397854: search row still highlighted (first Down did not move the highlight; hash change is the uptime text)
- grab 7 hash 57437b42 uptime_ms 6387475 unix 1797397871: Новинки кинопроката highlighted
- grab 8 hash 1638eb77 uptime_ms 6401089 unix 1797397884: Loading plugin
- grab 9 hash 9a4bda9c uptime_ms 6423912 unix 1797397907: release list, first release row highlighted
- grab 10 hash 20c07fb3 uptime_ms 6449805 unix 1797397933: release page, video row highlighted, then YouTube / YouTube трейлер / Yohoho
- grab 11 hash e76559c7 uptime_ms 6475030 unix 1797397958: same release page; the notify was already gone

Pad: console_pad user WMAPA bind true keep_s 90. The tool reply was bound false. Helper log then: `pad 459533 is seated in a user (0x14bee9f3, code 0)`. No terms row, no sign-in row, no HTTP notify code on screen.

Watch-row Cross at log unix 1797397949. Uptime_ms about 6466000 (grab 10 unix 1797397933 uptime_ms 6449805; grab 11 unix 1797397958 uptime_ms 6475030). movian-ps5.log:

- `1797397949 v73 cross enter depth=3 busy=0 import=0 categories=0`
- `1797397949 v73 cross type=video class=browse-rel depth=3 row=1 busy=0`
- `1797397949 v73 cross-branch join-ok`
- `1797397949 Could not fetch torrent descriptor`

Earlier crosses on the way in were `v73 cross-branch page` (directory class=other). plugin-http.log page lines: status=200 rc=0 bytes=19727 or 20835 ms=1440/1133/1147/1154/4937 stage=-. Torrent fetch line: hop=0 status=404 rc=0 bytes=146 stage=- reason=status cookie flag 0. URL redacted; the logged path token is the literal `null`. No ms field on that line. No file list and no playback picture. Terms gate passed. Next work is the fetch (404, path token null). Pid 100 left running. No Remote Play session was started.

## 2026-12-15 - v74 late-open cycle: console still ava1_unreachable, KinoZal unopened

PS5Upload MCP only. engine_status (13.1.38) then engine_events_recent. Engine knows 192.168.10.238, can_wake true, nothing streaming, no jobs running, last Remote Play end code=lost. engine_events_recent for 180 minutes shows only the status/klog/ui 502s. consoles_status at 2026-12-15 11:29 +01:00 was HTTP 502 reason ava1_unreachable: the PS5 is not answering (off, on another network, or rest mode with network features off). No power_wake was sent this cycle. One ICMP ping of 192.168.10.238 from the Windows host (ping -n 1 -w 2000) got "Reply from 192.168.10.115: Destination host unreachable" — the console has no ARP/L3 presence. The deployed eboot was left in place at /data/homebrew/PPSA99456/eboot.bin (commit 6e43bed, expected 8480199 bytes, SHA-256 b0c96b84b2a10a3dfdec9e71e663cd09675eec9c2ded420eb8e2ef263d776c8f, footer v74 6e43bed 2026-12-15 11:01) and was not re-stat'd. The host eboot (8480199 bytes, SHA-256 45186277cc6d7e70549b472e5f0ce783cf2ef6d0def43112e4582c3a8858f2a2) stayed on the host. KinoZal stays unopened. No processes_list check, no launch, no R3, no watch-row Cross, no v73 cross-branch line, no toast.

Next: when 192.168.10.238 answers, confirm one kstuff.elf and one elfldr.elf, files_stat the deployed eboot (8480199 bytes), launch PPSA99456 only if it is not a live Home, wait for Home uptime >= 20 s, then R1, R1, R1, Down, R3 and classify the watch row from the v73 cross-branch line or toast. The startup cache is unproven on the console.

## 2026-12-15 - v74 180 s wake still ava1_unreachable, KinoZal unopened

PS5Upload MCP only. engine_status then engine_events_recent. Engine 13.1.38 knows 192.168.10.238, can_wake true, nothing streaming, last Remote Play end code=lost. engine_events_recent for 180 minutes is only status, klog and ui/state 502s. One power_wake at 2026-12-15 11:21:07 +01:00 (request sent; the call does not mean the console answered). consoles_status at 11:21:32, 11:22:01, 11:22:25, 11:22:49, 11:23:16, 11:23:40 and 11:24:10 was HTTP 502 reason ava1_unreachable: the PS5 is not answering (off, on another network, or rest mode with network features off). Still unreachable 183 s after that one wake. KinoZal was not opened. No launch, no R3, no watch-row Cross, no v73 cross-branch line, no toast. The deployed eboot was left at /data/homebrew/PPSA99456/eboot.bin (commit 6e43bed, expected 8480199 bytes, SHA-256 b0c96b84b2a10a3dfdec9e71e663cd09675eec9c2ded420eb8e2ef263d776c8f, not re-stat'd and not re-uploaded). The host eboot stayed on the host.

Next: when 192.168.10.238 answers, confirm one kstuff.elf and one elfldr.elf, files_stat the deployed eboot (8480199 bytes), launch PPSA99456 only if it is not already a live Home, and send R3 only after Home uptime is at least 20 s. The startup cache is unproven on the console.

## 2026-12-15 - v74 second wake still ava1_unreachable, KinoZal unopened

PS5Upload MCP only. engine_status then engine_events_recent. Engine 13.1.38 knows 192.168.10.238, can_wake true, nothing streaming, last Remote Play end code=lost. Recent events are the same status 502s (status_failed, ava1_unreachable). One power_wake at 2026-12-15 11:15:54 +01:00 (request sent; the call does not mean the console answered). consoles_status at 11:16:12, 11:16:34, 11:16:56, 11:17:18 and 11:17:33 was HTTP 502 reason ava1_unreachable: the PS5 is not answering (off, on another network, or rest mode with network features off). Still unreachable 99 s after that one wake. KinoZal was not opened. No launch, no R3, no watch-row Cross, no v73 cross-branch line, no toast. The deployed eboot was left at /data/homebrew/PPSA99456/eboot.bin (commit 6e43bed, expected 8480199 bytes, SHA-256 b0c96b84b2a10a3dfdec9e71e663cd09675eec9c2ded420eb8e2ef263d776c8f, not re-stat'd and not re-uploaded). The host eboot (SHA-256 3e7c0450..., id e7a9708+dirty) stayed on the host.

Next: when 192.168.10.238 answers, confirm one kstuff.elf and one elfldr.elf, files_stat the deployed eboot (8480199 bytes), launch PPSA99456, and send R3 only after Home uptime is at least 20 s. The startup cache is unproven on the console.

## 2026-12-15 - v74 wake still ava1_unreachable, KinoZal unopened

PS5Upload MCP only. engine_status then engine_events_recent. Engine 13.1.38 knows 192.168.10.238, can_wake true, nothing streaming, last Remote Play end code=lost. One power_wake at 2026-12-15 11:10:15 local (request sent; the call does not mean the console answered). consoles_status at 11:10:30, 11:10:50, 11:11:11, 11:11:38 and 11:12:03 was HTTP 502 reason ava1_unreachable: the PS5 is not answering (off, on another network, or rest mode with network features off). Still unreachable more than 90 s after that one wake. KinoZal was not opened. No launch, no watch-row Cross, no v73 cross-branch line. The deployed eboot was left at /data/homebrew/PPSA99456/eboot.bin (commit 6e43bed, 8480199 bytes, not re-uploaded).

Next: when 192.168.10.238 answers, confirm one kstuff.elf and one elfldr.elf, relaunch PPSA99456 if Home uptime is already over 6 s, open KinoZal, and classify the watch row from the v73 cross-branch line. The startup cache is unproven on the console.

## 2026-12-15 - v74 6e43bed footer confirmed, console dropped before KinoZal open

Host `kinozal-login` exited 0. After `prepare_file_access`, unlinking `protocol`, `domain`, `domain0` and `tosaccepted` still returned origin `https://cached.example`.

Clean commit 6e43bed (`Cache KinoZal startup settings so a late open skips terms`), then build-only. Build ID `6e43bed 2026-12-15 11:01` with no `+dirty`. Host build PASS, exit 0, mode build-only. Local and deployed eboot 8480199 bytes, SHA-256 b0c96b84b2a10a3dfdec9e71e663cd09675eec9c2ded420eb8e2ef263d776c8f. The on-disk eboot before this rebuild was not the deployed v73 hash, so it was copied to E:\ps5-tools\logs\eboot-pre-v74.bin: 8476775 bytes, SHA-256 1db620183ae28c445769926038c4f37c70508ffa6b9c04c74b83e4b5d5689c8f. contentVersion 01.000.074. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Stopped pid 173. Upload job 9981ac57-41af-4a6a-98db-97528c33ecc0 done, files_stat size 8480199. Launch pid 174, app id 23 (launch rc 0x17). Remote Play session 30.

Frame 0.2 (frame_age_ms 133) was Home at uptime 7 s, footer `v74 6e43bed 2026-12-15 11:01` with no `+dirty`. That first Home was already over 6 s, so one relaunch was required. games_stop then failed HTTP 502 `ava1_unreachable`. Session 30 ended: the console stopped sending for 15 s (`code=lost`). Two power_wake calls were sent. The console stayed unreachable: ARP has no 192.168.10.238, and ping from 192.168.10.115 gets destination host unreachable. KinoZal was not opened. No watch-row Cross, no v73 cross-branch line, no plugin-http tail. The deployed eboot was left at /data/homebrew/PPSA99456/eboot.bin. Session 30 was already ended, so rp_stop had nothing to stop.

Next: when 192.168.10.238 answers, confirm one kstuff.elf and one elfldr.elf, relaunch PPSA99456 if Home uptime is already over 6 s, open KinoZal, and classify the watch row from the v73 cross-branch line. The startup cache is unproven on the console.

## 2026-12-15 - v73 89e2a4f late open still shows Accept plugin terms

Clean commit 89e2a4f (`Read plugin files through the startup directory fd on ENOSYS`), then build-only. Build ID `89e2a4f 2026-12-15 10:53` with no `+dirty`. Host build PASS, exit 0, mode build-only. Local and deployed eboot 8476775 bytes, SHA-256 c0fb462915520beb2bc943837ae912aae391b5a1190c510629ac328c5bafc59b. Preserved v72 copy E:\ps5-tools\logs\eboot-v72-b2a2f52.bin is 8476759 bytes, SHA-256 f43f76cf469a74c79cc90ff3616577664160ec556cb15629c7d86d8ed6121f93 (matches the deployed v72). contentVersion 01.000.073. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Stopped pid 172. Remote Play session 29.

Launch pid 173 (app id 57367), mount PPSA99456_061 (the only non-zero PPSA99456 sandbox, size 576). Frame 0.10 was Home at uptime 17 s. Frame 0.13 was Home at uptime 31 s, footer `v73 89e2a4f 2026-12-15 10:53` with no `+dirty`. R1, R1, R1, Down, R3 (hold 80 ms, wait 150 ms, R3 wait 400 ms) completed in 1511 ms, so R3 was sent at about 32 s of uptime. Frame 0.18 (frame_age_ms 133, uptime 43 s) is the KinoZal terms page with `Accept plugin terms` highlighted. The terms row appeared. Cross was not pressed. No credential prompt. No on-screen toast. No 80431068, 8095f00c, or Plugin HTTP request limit on the frame.

This launch's movian-ps5.log on PPSA99456_061 (16140 bytes, mtime 1797328483) includes `1797328430 v59 plugin catalog ready count=2`, `1797328470 v59 plugin artwork unavailable`, and `1797328470 Plugin page depth=1 rows=1 selected=1 remote_torrents=0`. grep for `v73` exits 1. No `v73 cross enter`, no `v73 cross type=`, no `v73 cross-branch`, no `v73 log-open errno=`, no `v73 cross swallowed overlay`. No `v70 torrent-fetch` line. No depth line past 1. The openat fallback did not restore `tosaccepted`. Remote Play session 29 stopped. Pid 173 left running on the same download0.dat.

Next: play the opened file list when a file list or picture appeared. A terms page at uptime >= 20 s means the following cycle caches `tosaccepted` and `domain0` at `prepare_file_access` because openat did not serve them. `join-ok`/`remote` with `Could not fetch torrent descriptor` stays on the fetch. `local` stays on absolute_torrent_item. class `other` means the row is not a torrent URI. swallowed-overlay or busy=1 means the Cross never reached the item arm. no v73 line means the held handle still did not reach the helper. P2 stays after a play result.

## 2026-12-15 - v72 b2a2f52 terms page: no watch-row Cross, no v72 line

Clean commits 1fc21ae (v71 STATUS) then b2a2f52 (`Keep the PS5 log handle open and show the KinoZal cross branch`), then build-only. Build ID `b2a2f52 2026-12-15 10:41` with no `+dirty`. Host build PASS, exit 0. Local and deployed eboot 8476759 bytes, SHA-256 f43f76cf469a74c79cc90ff3616577664160ec556cb15629c7d86d8ed6121f93. Preserved v71 copy E:\ps5-tools\logs\eboot-v71-cd702dd.bin is 8475671 bytes, SHA-256 83b59ba7fc0e1b9b25e437b353f58f8bb015467fea8af437cb7ff9e37cbd1f1d (matches the deployed v71). contentVersion 01.000.072. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Stopped pid 170. Remote Play session 28.

First launch pid 171 (app id 40983). Frame 0.17 was Home at uptime 44 s, footer `v72 b2a2f52 2026-12-15 10:41` with no `+dirty`, past the 6 s window. One relaunch: pid 172, app id 49175, mount PPSA99456_060 (the only non-zero PPSA99456 sandbox, size 576). Frame 0.28 was Home at uptime 8 s with the same footer. R1, R1, R1, Down, R3 (hold 80 ms, wait 150 ms, R3 wait 400 ms) completed in 1512 ms. Frame 0.31 (frame_age_ms 133, uptime 21 s) is the KinoZal terms page with `Accept plugin terms` highlighted. The Home frame was already 8 s, so this open was late. Cross was not pressed. No second relaunch. No credential prompt. No other on-screen notify. No 80431068, 8095f00c, or Plugin HTTP request limit on the frame.

This launch's movian-ps5.log on PPSA99456_060 (15856 bytes, mtime 1797327837) includes `1797327807 v59 plugin catalog ready count=2` and `1797327825 Plugin page depth=1 rows=1 selected=1 remote_torrents=0`. grep for `v72` exits 1. No `v72 cross enter`, no `v72 cross type=`, no `v72 cross-branch`, no `v72 log-open errno=`, no `v72 cross swallowed overlay`. klog -n 16384 was empty, so no stderr `v72 <class> <branch>` line. plugin-http.log gained no line for this launch; newest line is still `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`. No `v70 torrent-fetch`, no `v59 opened torrent file list`, no `Torrent files=` line. The depth=1 line was written, so the held handle reached the terms page. No depth line past 1. Remote Play session 28 stopped. Pid 172 left running on the same download0.dat.

Next: the watch-row Cross was not reached because the open landed on the terms page. The following cycle needs R1, R1, R1, Down, R3 while the Home frame uptime is under 6 s, then one Cross on the highlighted video row and the `v72 cross-branch` line. P2 stays after a play result.

## 2026-12-15 - v71 cd702dd watch row: no v71 line written

Clean commit cd702dd (`Log which plugin Cross branch handles a KinoZal watch row`), then build-only. Build ID `cd702dd 2026-12-15 10:28` with no `+dirty`. Host `tests/plugin_http_native` passed (`Native HTTP initialization/retry, stage errors, response reset and resource cleanup passed`). Local and deployed eboot 8475671 bytes, SHA-256 83b59ba7fc0e1b9b25e437b353f58f8bb015467fea8af437cb7ff9e37cbd1f1d. Preserved v70 copy E:\ps5-tools\logs\eboot-v70-32e6f31.bin was already present, 8474183 bytes, SHA-256 a80d5c7d992648fc51c9ed9dada79e96e2e62af46bd979cf4a23c69d2244b37a (matches the known deployed v70). contentVersion 01.000.071. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Stopped pid 168. Remote Play session 27.

First launch pid 169 (app id 24599) was already Home at uptime 35 s (frame 0.5), past the 6 s window, footer `v71 cd702dd 2026-12-15 10:28` with no `+dirty`. One relaunch: pid 170, app id 32791, mount PPSA99456_058. Frame 0.11 was Home at uptime 4 s with the same footer. R1, R1, R1, Down, R3 (hold 80 ms, wait 150 ms, R3 wait 400 ms) opened the KinoZal plugin root (frame 0.17, uptime 27 s): folders, search row, no credential prompt, no terms page. Down highlighted `Новинки кинопроката` (frame 0.21). Cross opened the release list (frame 0.29). Cross on the first row opened `Приговорённый / 2021 / РУ, СТ / IPTV` with the video row highlighted, then YouTube, `YouTube трейлер`, Yohoho (frame 0.32, uptime 74 s). One Cross on that video row (hold 120 ms, wait 2000 ms). Frame 0.66 (uptime 178 s, frame_age_ms 155) is the same release page. No `Loading torrent…`, no notify, no file list, no picture.

No v71 line was written. movian-ps5.log on PPSA99456_058 is 15439 bytes, mtime 1797327017, and still ends at `1797327017 Plugin page depth=1 rows=11 selected=1 remote_torrents=0`. grep for `v71` exits 1. plugin-http.log is unchanged at 2891 bytes; newest line is still `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`. No `v70 torrent-fetch`, no `v59 opened torrent file list`, no `Torrent files=` line. The on-screen category and release pages changed after that log line, and those page updates are applied in the same function that appends `Plugin page depth=`, so the helper-visible log stopped growing after the plugin root. A missing v71 line here does not by itself prove the watch-row Cross missed `update_plugins`.

Bind map on this launch (`movian-bindmap.txt`): `tcp 12020 socket_errno=0 bind_errno=0`, `tcp 35000 socket_errno=0 bind_errno=0`, `tcp 39999 socket_errno=0 bind_errno=0`, `udp 12000 socket_errno=0 bind_errno=0`, `udp 12020 socket_errno=0 bind_errno=0`. TCP 40000 and UDP 42000 remain bind_errno 13 (not retested as a target). Remote Play session 27 stopped. Pid 170 left running on the same download0.dat.

Next: no v71 line was written, so there is no class or branch to follow. The following cycle has to get a Cross line into the helper-visible log (the file froze after depth=1 while the UI kept opening pages) before treating the watch row as join-ok, remote, local, or other. P2 stays after a play result.

## 2026-12-15 - v70 32e6f31 watch row: two Crosses, no notify, no fetch line, no log growth

Console-only check of deployed v70, no source edit and no upload. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Remote Play session 26. Deployed eboot /data/homebrew/PPSA99456/eboot.bin stayed 8474183 bytes, mtime 1797322724, SHA-256 a80d5c7d992648fc51c9ed9dada79e96e2e62af46bd979cf4a23c69d2244b37a.

Pid 168 (app id 16407, mount PPSA99456_056) was already inside the KinoZal release page `Приговорённый / 2021 / РУ, СТ / IPTV` with the first video row highlighted (frame 0.488, frame_age_ms 173, uptime 1467 s). Footer `v70 32e6f31 2026-12-15 09:18` with no `+dirty`. No terms page, no credential prompt, no 80431068, 8095f00c, or Plugin HTTP request limit, so no relaunch; the plan's 10 s window did not apply.

The first Cross (rp_sequence, hold 120 ms, wait 2000 ms) left the page up (frame 0.520, uptime 1575 s) with no `Loading torrent…` and no notify. One more Cross on the same row followed (frame 0.537, uptime 1628 s). Polling ran past 90 s: frames 0.568 (uptime 1731 s), 0.587 (uptime 1790 s), 0.603 (uptime 1847 s), same page, no notify, no file list, no picture in any frame.

Nothing observable happened: plugin-http.log stayed 2891 bytes with mtime 1797310495 (newest line still `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`), no `v70 torrent-fetch` line, no `v59 opened torrent file list`, no `Torrent files=` line. movian-ps5.log for this launch still ends at `1797324436 Plugin page depth=1 rows=11 selected=1 remote_torrents=0` and grew zero lines across both Crosses. The UI itself stayed live: clock advanced, uptime advanced, frames fresh (frame_age_ms 129-173). Remote Play session 26 stopped. Pid 168 left running on the same download0.dat.

Next: the Cross on the watch row neither starts the torrent job nor logs anything, unlike v68 (`Expected a local .torrent under /app0 or /download0`) and v69 (`Could not fetch torrent descriptor`). The v70 plugin Cross path appears to return silently for this item; the following cycle needs to instrument or inspect the Cross handler for the video row (which href the row carries, whether absolute_torrent_item rejects it, and whether the job is dispatched at all) before the fetch line can appear. P2 stays after a play result.

## 2026-12-15 - Port rules settled; diagnostics moved 42001 -> TCP 12020, bind map extended

Research of working PS5 payloads (etaHEN 1337/9021/9081/9090/12800/9028-local, ftpsrv 2121, websrv 8080, shsrv 2323, klogsrv 3232, gdbsrv 2159, ShadowMountPlus 10101, ps5upload 9120 + UDP 41641 with forged debugger authid) shows they all use plain bind/listen in 1024-13000 from payload context; only escalated-credential payloads bind >= 40000. The etaHEN file-drop lift does not give Movian those credentials (P1b map identical pre/post). New mandatory rules: AGENTS.md "Ports (mandatory)", notes in docs/PS5-PORT-BINDING.md.

Source change (not built or deployed yet): app/src/diagnostics.hpp port 42001 -> 12020 (42001 always failed with errno 13, so LAN diagnostics never worked), matching UI strings in app/src/ui.cpp, tests/diagnostics_outbound.py host listener 12020. log_bind_matrix now also probes tcp 12020/35000/39999 and udp 1900/5353/6881/12000/12020. STPP stays TCP 12000-12010; Discovery::start (sends to UDP 42000, no bind) unchanged.

Next for the loop: include this in the next normal build/deploy (bump contentVersion), then read movian-bindmap.txt for the new lines and confirm "LAN port 12020" when Remote diagnostics is enabled. P1 KinoZal playback stays the priority.

## 2026-12-15 - v70 32e6f31 watch row not reached: terms page after the one relaunch

Console-only check of deployed v70, no source edit and no upload. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Remote Play session 25. Deployed eboot /data/homebrew/PPSA99456/eboot.bin stayed 8474183 bytes, mtime 1797322724, SHA-256 a80d5c7d992648fc51c9ed9dada79e96e2e62af46bd979cf4a23c69d2244b37a.

Pid 166 (app id 23, mount PPSA99456_054) was still inside the lost page open. movian-frame.request stayed present (size 0, mtime 1797323647) and movian-ps5.log stayed at `1797323506 Plugin page depth=1 rows=11 selected=1 remote_torrents=0` on checks spanning 90 s. That is a stuck compositor, so the one allowed relaunch ran. games_stop closed pid 166. games_launch started pid 167, app id 8215, mount PPSA99456_055. R1, R1, R1, Down, R3 (hold 100 ms, wait 300 ms, R3 wait 1500 ms) completed in 3295 ms.

Frame 0.311 (frame_age_ms 152) is the KinoZal terms page with `Accept plugin terms` highlighted, uptime 18 s. Footer `v70 32e6f31 2026-12-15 09:18` with no `+dirty`. R3 was after the 10 s window, so the attempt ends. Cross was not pressed. No second relaunch. No credential prompt. No 80431068, 8095f00c, or Plugin HTTP request limit on the frame. No other on-screen notify.

This launch's movian-ps5.log starts at 1797323910 with `v59 plugin catalog ready count=2` and has no plugin-page line. plugin-http.log has no `v70 torrent-fetch` line. Newest line is still `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`. No `v59 opened torrent file list` and no `Torrent files=` line. Remote Play session 25 stopped. Pid 167 left running on the same download0.dat.

Next: the watch-row fetch was not reached because the open landed on the terms page after 10 s. The following cycle needs R3 before 10 s so KinoZal opens past terms, then the watch-row Cross and the `v70 torrent-fetch` line. P2 stays after a play result.

## 2026-12-15 - v69 5783d01 watch row: Could not fetch torrent descriptor

Clean commit 5783d01, then build-only. Build ID `5783d01 2026-12-15 08:55` with no `+dirty`. Local and deployed eboot 8472455 bytes, SHA-256 67e75a595bba0dbdbd104dc93bce1554d4b1f90b52f1749b8e6e3ac467cdf768, copy E:\ps5-tools\logs\eboot-v69-5783d01.bin. v68 copy E:\ps5-tools\logs\eboot-v68-8f66f5a.bin still 8471559 bytes, SHA-256 bf14f6b89a443b2a4a1647d0e8c8c2f19b933e1c5650f87ff284680d8fcbacb6. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Stopped pid 161. Replaced /data/homebrew/PPSA99456/eboot.bin (prior size 8471559). Remote Play session 24.

Pid 162 (app id 32791) was Home at uptime 2 s with footer `v69 5783d01 2026-12-15 08:55` and no `+dirty` (frame 0.3). R3 landed on the KinoZal terms page at uptime 16 s (frame 0.7). Cross was not pressed. One relaunch: pid 163, app id 40983, mount PPSA99456_051. R3 before 10 s opened the plugin root at uptime 8 s, folders and no credential prompt (frame 0.17). `Новинки кинопроката` listed releases (frame 0.27, uptime 36 s). Cross on the first row opened `Приговорённый / 2021 / РУ, СТ / IPTV` with the watch row highlighted, then YouTube, YouTube трейлер and Yohoho (frame 0.33, uptime 53 s). No 80431068, 8095f00c, or Plugin HTTP request limit.

The watch row is type video. The first Cross left that page up through frames 0.41 (uptime 75 s) and 0.57 (uptime 129 s) with no toast in those frames. A second Cross showed the system notify `Could not fetch torrent descriptor` (frames 0.73 and 0.75, uptime 177 s and 180 s). That notify is the remote-fetch failure, so the joined item was a remote torrent URL rather than a local path. The exact URL was not logged. Same plugin 0.1.3.10 still builds the watch item as `torrent:browse:` plus a root-relative href; this build joins the stored https origin before the fetch. No `v59 opened torrent file list` and no `Torrent files=` line.

plugin-http.log was not appended (size 2891, mtime 1797310495). Newest line, from before this launch: status=200 rc=0 bytes=20051 ms=158 stage=-. movian-ps5.log for pid 163 still ends at 1797321419 with `Plugin page depth=1 rows=11 selected=1 remote_torrents=0`. Footer on these frames stayed `v69 5783d01 2026-12-15 08:55` with no `+dirty`. Remote Play session 24 stopped. Pid 163 left running on the same download0.dat. absolute_torrent_item stays as committed.

Next: the fetch failure `Could not fetch torrent descriptor`. P2, stop and relaunch with no login prompt, stays after a play result.

## 2026-12-15 - KinoZal watch row is a relative torrent:browse: item; absolute join compiled, not deployed

Console play on the already-deployed v68. PS5Upload MCP only. engine_status then engine_events_recent. kstuff.elf pid 89 and elfldr.elf pid 99, one of each. Remote Play session 23. Pid 158 (app id 23) was Home with footer `v68 8f66f5a 2026-12-15 07:34` and no `+dirty` (frame 0.2). Deployed eboot /data/homebrew/PPSA99456/eboot.bin stayed 8471559 bytes, mtime 1797316491, SHA-256 bf14f6b89a443b2a4a1647d0e8c8c2f19b933e1c5650f87ff284680d8fcbacb6, copy E:\ps5-tools\logs\eboot-v68-8f66f5a.bin. R3 at uptime 606 s opened the KinoZal terms page (frame 0.12). Cross was not pressed. Two later boots also hit terms when R3 was after 10 s (uptime 19 s). The boot that opened the plugin before that window is pid 161, app id 24599, mount PPSA99456_049.

Pid 161: plugin root at uptime 9 s, no terms page and no credential prompt (frame 0.88). `Новинки кинопроката` listed releases (frame 0.95). Cross on the first row opened `Приговорённый / 2021 / РУ, СТ / IPTV` with the watch row highlighted, then YouTube, YouTube трейлер and Yohoho (frame 0.107). No 80431068, 8095f00c, or Plugin HTTP request limit. Footer on these frames stayed `v68 8f66f5a 2026-12-15 07:34` with no `+dirty`. Cross on the watch row showed the system notify `Expected a local .torrent under /app0 or /download0` (frames 0.124 and 0.125, uptime 89 s and 92 s).

movian-ps5.log for this launch ends at mtime 1797320826 with `Plugin page depth=1 rows=11 selected=1 remote_torrents=0`. No later depth line was written. plugin-http.log gained no line for the watch-row Cross, so the local opener returned before a fetch. Installed KinoZal.TV 0.1.3.10 builds the watch item as `torrent:browse:` plus the raw details href (`checkUrl` and the BASE_URL prefix are commented out). The notify means that remainder was not magnet:, http://, or https://.

Patch, not deployed (build id `14eeffb+dirty`). `plugins::absolute_torrent_item` keeps a `torrent:browse:` or `torrent:video:` prefix, copies magnet/http/https remainders through, joins an `https://host` origin to a `/` remainder or inserts a slash for a scheme-less remainder, and rejects an empty remainder, a `//` remainder, a non-https origin, and a result that does not fit. For KinoZal.TV only, when `remote_torrent_url` is null and `kinozal_login_origin` plus `absolute_torrent_item` produce a remote URL, Cross calls the existing torrent job. `fetch_torrent` already sends the stored cookie jar through `session_request`. The resolved URL is not logged. contentVersion is 01.000.069.

Host test `/tmp/plugin-http-native` passed (`Native HTTP initialization/retry, stage errors, response reset and resource cleanup passed`). The new asserts use id=1: `torrent:browse:/download.php?id=1` with origin `https://kinozal.cloudns.nz` becomes `torrent:browse:https://kinozal.cloudns.nz/download.php?id=1` and `remote_torrent_url` points at that https URL; `torrent:browse:download.php?id=1` inserts the slash; `torrent:video:/a.torrent` keeps the video prefix; an already-https item is unchanged; `torrent:browse://other.example/a` and an `http://` origin return false. `movian-build.cmd build-only` PASS at 2026-12-15T08:50:51, exit 0. Local eboot 8472455 bytes, SHA-256 5f29cd9716bfa40c1bb78ad15b71c062bc940b0d3fe4dcf27867300407781dfb. The console binary is unchanged. Remote Play session 23 stopped. Pid 161 left running.

Next: clean commit, then deploy, then repeat the KinoZal browse, release, watch-row, file list, picture, and pad-right check on that footer.

## 2026-12-15 - P1b post-lift bind map on v68: udp 42000 and tcp 40000/42000 still denied (errno 13), discovery stays off

Console-only measurement on the deployed v68, no source edit. Session started with engine_status and engine_events_recent, PS5Upload MCP only. kstuff.elf pid 89 and elfldr.elf pid 99 were already running, one of each, so no payload launch. Stopped pid 155 (app id 49175).

Deployed eboot /data/homebrew/PPSA99456/eboot.bin confirmed 8471559 bytes, mtime 1797316491, SHA-256 bf14f6b89a443b2a4a1647d0e8c8c2f19b933e1c5650f87ff284680d8fcbacb6; copied to E:\ps5-tools\logs\eboot-v68-8f66f5a.bin before the test. /data/homebrew/PPSA99456/etahen-jailbreak-test.request was absent (fs_stat errno 2); wrote the 10-byte app0 request `PPSA99456\n` with files_write and confirmed size 10. /user/download/PPSA99456 held only download0.dat (336789504 bytes); the older download0.dat.bak-20261214 no longer exists, nothing to preserve. With the title stopped, moved download0.dat to download0.dat.bak-v68-kinozal and launched on a fresh image: pid 157, app id 57367, active mount PPSA99456_045.

Pass conditions met. movian-dns.txt (mtime 1797319772) jail line: `[movian-jail] enabled=1 dropped=1 acknowledged=1 data_open=1 status=5 path=/download0/etahen_jailbreak` (path is not consumed; probe line `ready=1 pool=3001 resolver=17 ntoa=0 addr=104.20.23.154`). movian-bindmap-postlift.txt exists; the three measured lines plus context:

```
udp 42000 socket_errno=0 bind_errno=13
tcp 40000 socket_errno=0 bind_errno=13
tcp 42000 socket_errno=0 bind_errno=13
tcp 12000 socket_errno=0 bind_errno=48   (STPP's own listener, in use by this app)
tcp 12001 socket_errno=0 bind_errno=0
tcp 12010 socket_errno=0 bind_errno=0
tcp 30000 socket_errno=0 bind_errno=0
tcp 8080  socket_errno=0 bind_errno=48
```

Matching pre-lift lines from movian-bindmap.txt (same mount): `udp 42000 ... bind_errno=13`, `tcp 40000 ... bind_errno=13`, `tcp 42000 ... bind_errno=13`, `tcp 12000 ... bind_errno=0`. The acknowledged lift does not open udp 42000 or tcp 40000/42000 on v68; the result matches the 2026-12-14 standard-access map. Per the plan, with udp 42000 bind_errno 13, stpp.cpp Discovery::start is unchanged and discovery stays off; STPP keeps listening on TCP 12000 only.

Frames: first boot Home frame id 0.7 (frame_age_ms 80) and restored-image boot frame id 0.74 both show footer `v68 8f66f5a 2026-12-15 07:34` with no `+dirty`. Evidence downloaded to E:\ps5-tools\logs: movian-dns-p1b.txt, movian-bindmap-postlift-p1b.txt, movian-bindmap-pre-p1b.txt (copies left in /data on the console).

Restored state: stopped pid 157, archived the fresh image as /user/download/PPSA99456/download0.dat.p1b-20261215 (336789504 bytes), moved download0.dat.bak-v68-kinozal back to download0.dat, relaunched (pid 158, app id 23) and confirmed the KinoZal image boots to Home with footer `v68 8f66f5a 2026-12-15 07:34`. The title was left running on the restored image. Remote Play session 22 stopped.

Next: P1, open the restored KinoZal release and play the torrent item (torrent:/magnet:, file list, video, seek). P2 restart-without-login-prompt stays after that play check.

## 2026-12-15 - v68 relaunch, KinoZal release page opened (v68 timeout bump verified)

Console-only check of the deployed v68, no source edit. Old pid 153 (app id 32791) was stopped; first relaunch was pid 154 (app id 40983). R3 on KinoZal.TV 0.1.3.10 landed on the terms page at uptime about 12 s; Cross there produced "Could not save plugin setting", which per the plan ends that process. One relaunch the same way gave pid 155 (app id 49175). Remote Play session 21 throughout, PS5Upload MCP only.

Pid 155: R3 on the KinoZal.TV catalog row at uptime about 3 s (frame 0.111 already showed the plugin root at uptime 3 s, no terms page, no credential prompt, no second notify). A stray Cross opened the search keyboard (uptime 7 s); Circle once, Down, Cross on `Новинки кинопроката` listed releases at uptime about 80 s. Cross on the first release row rendered the release page: `Приговорённый / 2021 / РУ, СТ / IPTV` with video, YouTube, YouTube трейлер, Yohoho, Искать везде and Подобные раздачи rows. Release frame id 0.165, selection left still. The frame shows none of 80431068, 8095f00c or Plugin HTTP request limit. Footer on every frame: `v68 8f66f5a 2026-12-15 07:34` with no `+dirty`.

Active mount PPSA99456_044. movian-ps5.log for this launch ends 1797318877 with `v59 plugin artwork decoded` and `Plugin page depth=1 rows=11 selected=1 remote_torrents=0`. plugin-http.log grew during this launch; its newest lines are all `v52 KinoZal.TV HTTP status=200 rc=0 bytes>0 ms<600 stage=-` (latest for the release open: status=200 rc=0 bytes=20051 ms=158 stage=-; novinki/details fetches 28898/17806 bytes also 200). No new 80431068, 8095f00c, stage=send request or stage=KinoZal CA line. The v68 15 s sceHttp timeouts fixed the 3 s send failure: redacted line `KinoZal.TV HTTP status=200 rc=0 bytes=28898 ms=518 stage=-`.

Deployed eboot /data/homebrew/PPSA99456/eboot.bin: 8471559 bytes, mtime 1797316491, SHA-256 bf14f6b89a443b2a4a1647d0e8c8c2f19b933e1c5650f87ff284680d8fcbacb6. Remote Play session 21 stopped. P1b post-lift bind is the next open test; torrent playback from the release page follows.

## 2026-12-15 - v68 relaunch missed the 10 s KinoZal open

Console check of deployed v68, no source edit. Footer on every Movian frame was `v68 8f66f5a 2026-12-15 07:34` with no `+dirty`. Eboot SHA-256 bf14f6b89a443b2a4a1647d0e8c8c2f19b933e1c5650f87ff284680d8fcbacb6. Remote Play session 20. Prior frame 0.388 was the pid 150 terms page at uptime 1256 s. kstuff.elf stayed pid 89 and elfldr.elf stayed pid 99, one of each. PS5Upload MCP only.

Stopped pid 150 (app id 16407). First relaunch was pid 152, app id 24599, helper clock 13244067 ms. Its first frame, 0.440, was Home at uptime 19 s, so that process was stopped without R3.

Second relaunch was pid 153, app id 32791, helper clock 13346071 ms. First frame 0.466 was Home at uptime 4 s. R1, R1, R1, Down landed on Plugins. Frame 0.468 at uptime 15 s showed KinoZal.TV 0.1.3.10 highlighted (catalog count 2, with Local samples 1.0.0 under it). R3 then opened the plugin. Frame 0.469 at uptime 17 s is the KinoZal terms page with "Accept plugin terms" highlighted. R3 was between those frames, so uptime at R3 was about 16 s, not under 10 s. No credential prompt. Cross was not pressed: the terms row was already past 15 s. "Could not save plugin setting" did not appear. A third launch was not taken.

No release page. Active mount PPSA99456_042. movian-ps5.log for this process ends at 1797318180 with `v59 plugin catalog ready count=2` and has no plugin-page line. plugin-http.log was not appended (size 2891). Its newest line is still `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`, not from this open. No 80431068, 8095f00c, or Plugin HTTP request limit on the frames. P1b post-lift bind is the next open test (existing profile kept; download0.dat.bak-20261214 is the older backup). Remote Play session 20 was stopped.

## 2026-12-15 - Local v68 timeout bump, dirty build kept for clean deploy

Diagnosis of the v67 release-open failure: footer `v67 1325038`, pid 149, Cross on the first release row left `Error: HTTP request failed (80431068) at send request` (SCE_HTTP_ERROR_TIMEOUT). The older plugin-http line for the same failure was `status=0 rc=0x80431068 bytes=0 ms=3073`. From WSL on 2026-12-15 the KinoZal primary mirror answered the index details.php fetch with HTTP 200 in 4.94 s (novinki.php?sid=0 in 1.21 s), and the plugin index route GETs the details URL twice. http_request used a 3000000 us (3 s) resolve/connect/send/receive timeout and an 8000 ms read deadline, so sceHttpSendRequest returned before the headers arrived. This is not 8095f00c (ISRG Root X2 is already loaded for the mirror) and not a Plugin HTTP request limit.

Change: app/src/plugin_http.cpp raises the four sceHttpSet*TimeOut values to 15000000 us (15 s) and the response read deadline to 20000 ms, with a comment recording the 5 s details measurement. tests/plugin_http_native.cpp records the unsigned argument of sceHttpSetResolveTimeOut, sceHttpSetConnectTimeOut, sceHttpSetSendTimeOut and sceHttpSetRecvTimeOut and asserts each is 15000000u on the successful request path; the stage-name asserts, including "send timeout", are unchanged. app/sce_sys/param.json contentVersion is 01.000.068. The KinoZal CA load is unchanged.

Full self-check and build passed at 2026-12-15 07:25 (exit 0; the native HTTP test printed its passed line with the new timeout asserts). Build ID line: `Build ID: 346b82b+dirty 2026-12-15 07:25`; the built-in version is v68. The tree was uncommitted at build time, so the ID carries +dirty and does not match a single commit; per the owner rule the deployed build must be a clean commit. Pre-rebuild eboot saved to E:\ps5-tools\logs\movian-v67-eboot.bin, SHA-256 0DF790904D55C9DF8F7D94054E94BB00EC47DB2DEF4C7CF0A2365EE8C80EB7A8 (8471559 bytes). New eboot SHA-256 25e98029a77c621e8f0150398fa95f981501d4439846da0ac4689e99c0ef8522 (8471559 bytes), zip SHA-256 576759a0a4d0e6f02c14521806d43c1302f84ad497433c5f18102aa8c57240a0 (7286296 bytes). No console interaction this cycle. P1b post-lift bind is still open. The console check is the clean v68 deploy in the following cycle after the orchestrator commit.

## 2026-12-15 - Grok v67 release open, send failed 80431068

Remote Play session 19 on PPSA99456 showed footer `v67 1325038 2026-12-15 06:23` with no `+dirty` (frames 0.564, 0.576, 0.600, 0.605, and 0.608).

Pid 147 was already on the KinoZal consent page at about 167 s (frame 0.564). That page was left unaccepted and the title was stopped. The next launch, pid 148, was Home at 23 s (frame 0.576) and the plugin catalog at 50 s (frame 0.586, KinoZal.TV 0.1.3.10). That was past the window where terms can be saved, so it was stopped before R3.

The following launch was pid 149, app id 8215, same Remote Play session. R3 on KinoZal.TV 0.1.3.10 at uptime 9 s opened the plugin root with the folder list, no terms prompt, and no credential prompt (frame 0.600). The first folder listed release rows at uptime 22 s (frame 0.605). Cross on the first release left that list on screen. Frame 0.608 at uptime 29 s showed `Error: HTTP request failed (80431068) at send request`. That frame is not a release page. It shows `80431068` and stage `send request`. It does not show `8095f00c` or `Plugin HTTP request limit`.

The active mount was `PPSA99456_039`. `movian-ps5.log` for this pid ends at 1797314928 with `Plugin page depth=1 rows=11 selected=1 remote_torrents=0`. `plugin-http.log` was not appended during this launch (size 2891, mtime 1797310495). Its newest line is `v52 KinoZal.TV HTTP status=200 rc=0 bytes=20051 ms=158 stage=-`. There is no new line with stage `send request`. Older lines in that file, without a stage field, include `v52 KinoZal.TV HTTP status=0 rc=0x80431068 bytes=0 ms=3073`. No credential prompt appeared. P1b post-lift bind is still open. The source tree was left unchanged apart from this note. Remote Play session 19 was stopped. All console calls used PS5Upload MCP.

## 2026-12-15 - Codex cycle 14, restart and release verification

PPSA99456 showed footer v66 c580252 2026-12-15 05:44 on Remote
Play. After a confirmed stop and relaunch from PID 138 to 139, the
catalog showed KinoZal.TV 0.1.3.10 (session 16, frame 0.12). The
plugin showed its consent prompt at 16 seconds and reported
"Could not save plugin setting" when selected (frames 0.15 and 0.17).
The helper found the existing owner profile's keyring and cookie jar
by filename in the active _031 mount.

After a second full stop and relaunch (PID 140, _032), the same
plugin opened at five seconds and listed new releases at nine seconds
without a credential prompt (frames 0.31 and 0.32). Release selection
still failed during HTTP send with 0x8095f00c (frame 0.34).
Public category access alone does not establish authentication after
restart. No torrent item reached playback. All console calls used
PS5Upload MCP. Remote Play was stopped.

The standard-access bind map in _032 showed errno 13 on UDP 42000
and TCP 40000 and 42000. TCP 12000 bound successfully. This was a
standard launch with the lift request absent.

The full self-check and PPSA99456 build passed at 05:53:20. The
rebuilt TLS patch has footer ID c580252+dirty 2026-12-15 05:53 and
was kept local under the owner's clean build ID requirement. The
orchestrator commit and clean rebuild are needed for live validation.

- Pre-rebuild eboot SHA-256: cac08ec9672a02bc9c991c2a1b8a51287e05cd1f10458756d1baee7c6c7676ed
- Rebuilt eboot SHA-256: a0533ca529da61a95428c5d3b6d8e5df25a5ef6294dfa8ac538daeede2fb00db
- Rebuilt ZIP SHA-256: 5ded8120e8faa975bc82be524f0ece7c57f3e97a98dd313512826e0e1e0fc87d


## 2026-12-15 - Codex cycle 13, KinoZal TLS trust

PS5Upload MCP showed PPSA99456 PID 138. Remote Play session 15 frame 0.3
showed the primary mirror and footer v66 c580252 2026-12-15 05:44.
Opening New Releases on this running baseline returned 0x8095f00c at
"send request" in frame 0.7. Remote Play was stopped. The same code is
documented as [SCE_SSL_ERROR_UNKNOWN_CA](https://www.psdevwiki.com/ps4/CE).

The owner KinoZal.TV 0.1.3.10 ZIP matched cycle 12's SHA-256. Its release
route fetches the selected detail URL through movian/http. From WSL the
public category and a linked release detail both returned successfully.
OpenSSL verified the primary mirror's hostname and certificate chain
against ISRG Root X2 alone with TLS 1.2 and TLS 1.3. The native HTTP
context now loads that [root](https://letsencrypt.org/certs/isrg-root-x2.pem)
for the primary HTTPS host on port 443 before sending a request. Native
HTTP self-checks covered authority matching and failure before send
when certificate loading fails.

Full self-check and PPSA99456 build passed at 05:50:46 local with footer
ID c580252+dirty 2026-12-15 05:50. The owner requires a clean commit ID
for deployment, and the orchestrator owns the local commit. The patched
binary awaits that clean rebuild and console verification. Authenticated
release and torrent playback remain open. No new P1b measurement was
taken. The existing record reports bind errno 13 on UDP 42000 and TCP
40000 and 42000.

- Pre-rebuild eboot SHA-256: 0cfc0140e874b0dfa1822b092cdd0c71344c70ab1ea428907280654eed31ff1e
- Patched eboot SHA-256: 901b8d53b0b4df8c648ad239df826631b7830bbad684d012d4654879002a5e36
- Patched ZIP SHA-256: bd4901cf8ef544f16076cd53f325bfc09caaa7590cbe57a569a1f904536bd1c1


## 2026-12-15 - Codex cycle 12, delayed KinoZal open and HTTP send failure

Full self-check and build passed from clean c580252. PS5Upload job
ae72475b-5226-448f-bca4-16a7b6274bfd transferred 8470503 bytes to
PPSA99456 with readback on. Remote Play session 14 frame 0.6 showed
the footer v66 c580252 2026-12-15 05:44. Frame 0.7 showed installed
KinoZal.TV 0.1.3.10. The owner ZIP and installed WSL Movian M7
7.0.273 ZIP both had SHA-256
6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce.

KinoZal executed its opening route after startup and again at 38
seconds (frames 0.11 and 0.16). Both attempts reached the plugin
terms page ahead of the archive reopen failure seen last cycle.
Trying to accept the terms at 28 seconds displayed "Could not save
plugin setting" (frame 0.12). After stopping PPSA99456, confirming its
process had exited, and relaunching, the existing owner profile
opened KinoZal at four seconds and listed new releases at nine
seconds without a credential prompt (frames 0.20 and 0.21).
Selecting a release failed with native HTTP 0x8095f00c at "send
request" (frame 0.23). A separate restart showed the primary HTTPS
mirror in frame 0.33 and five new HTTP 200 entries in the active
_030 plugin-http.log during the Films attempt. Films stayed on the
KinoZal menu, and a later attempt showed the same send error
(frame 0.40). Klog supplied no matching HTTP error detail.

The owner profile was reused. Authenticated-only browsing, torrent
selection and playback remain open. No new P1b measurement was
taken. All console calls used PS5Upload MCP. Remote Play was stopped.

Pre-rebuild eboot SHA-256 was
435009e0c2ea399a4e6f9edfbba18f23b4fdfe568eb1dfda658eea041c453f39.
Deployed eboot SHA-256 was
0b9b4d77c79516e3e3f0d054342a6af66b26b28d61fe9cb9ef969d438e98f8db.
Built package ZIP SHA-256 was
dd85673d22771e79abc563052ef6abb7e3ffa1b02d1c0550d20cb6aa91224991.

## 2026-12-15 - Codex cycle 11, first KinoZal open after catalog scan

On the installed PPSA99456 build, Remote Play session 13 frame 0.16
showed Home after a full stop and relaunch with footer v66 d9a70d7
2026-12-15 05:29. Frame 0.25 showed KinoZal.TV 0.1.3.10 installed.
At 31 seconds, opening the installed plugin for the first time failed
with archive reopen errno 78 (frame 0.27).

After a second full stop and relaunch, opening KinoZal at two seconds
succeeded (frame 0.42). The new releases category listed results on the
existing owner profile with no credential prompt (frame 0.45).
Opening a release displayed HTTP error 8095f00c (frame 0.46). The
available profile HTTP log showed successful category responses but
did not identify the native call stage for this failure. Authenticated-only
browsing after restart and torrent playback remain open. Console calls
used PS5Upload MCP. Remote Play was stopped.

The catalog now retains the validated KinoZal ZIP when the existing
one-package cache is empty. A late first route open can reuse that
archive on ENOSYS. Runtime archive validation and install/remove
invalidation still apply. The patch also retains the prior cycle's
six-request Films budget and HTTP call-stage reporting.

Full self-check and PPSA99456 build passed at 05:42:50. Initial eboot
SHA-256 was 35167fd989a0c789c29d8caaf0c457dd542955a96fecb54e39010ed4e969b725.
The pre-patch rebuild SHA-256 was
9fcfc38770ef536b4aee5b6cb8e1b9ed4e0e03c3cdc04d29081e5d4b6cd85f06.
The patched eboot SHA-256 is
4c0a8afc5c94610f33e9cad5d5d30a31b5bc9faab3a7d283c833735c7bcef5b5.
The package ZIP SHA-256 is
c81038f29361dd44bbe16563f23b4056a0b99f28cbbed5b5d01b2d98a9560709.
The generated ID is v66 d9a70d7+dirty 2026-12-15 05:42. Console
verification of the patch requires the orchestrator commit and a
clean rebuild. No fresh P1b measurement was taken.

## 2026-12-15 - Codex cycle 10, KinoZal Films request budget

Reused the deployed v66 d9a70d7 build and existing owner test profile on
PPSA99456. Remote Play frame 0.17 confirmed the visible build ID and
KinoZal.TV 0.1.3.10. After a full stop and relaunch, frame 0.28 showed
new releases at two seconds with no credential prompt. Selecting a
different release reproduced 0x80431068 (frame 0.31). The _024 plugin
HTTP log recorded status=0, bytes=0 and 3089 ms. Enabling remote
diagnostics through Settings failed (frame 0.54).

A subsequent restart followed by Films reached the plugin request limit
(frame 0.74). The _025 plugin HTTP log recorded four HTTP 200 responses
before the error. The owner ZIP matched the installed WSL M7 7.0.273
ZIP at SHA-256 6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce.
Its Films route invokes two loaders with three GETs each. The native
KinoZal request limit is now six per route. Native request failures also
display the fixed call-stage label in the UI when file diagnostics are
unavailable. The native HTTP host test checks the stage and its reset.

The full self-check and build passed. Before rebuilding, the cycle 9
diagnostic eboot SHA-256 was
1353f390aa606d01c4e22df1ab780b67ac1f03c0c8eb1882b0eb13bfa785cb55.
The cycle 10 eboot SHA-256 is
830f159cca754e759aceaa5070c5f06aa04696ec3bf0c84ba6e5d6d19950ba11.
The changed binary awaits the orchestrator commit and clean rebuild for
deployment. All live calls used PS5Upload MCP. Remote Play was stopped.

Authenticated-only browsing after restart, release details, and torrent
playback remain open. The existing P1b measurement recorded errno 13
for UDP 42000 and TCP 40000/42000 after acknowledgement. There was no
fresh P1b measurement this cycle.

## 2026-12-15 - Codex cycle 9, KinoZal release HTTP diagnostics

Full self-check and build passed from clean d9a70d7. The pre-rebuild
eboot SHA-256 was dd6f2774b31fdfcde57b3b155cc57b642575ba4532327ea71b325c2f68cf17ff.
The deployed eboot SHA-256 was
d55d76ce0231a4d91fab1fc2d2da84350688b98b8e042e7fc401e19e60c53183.
PS5Upload job 6ef33912 completed with readback on for 8470167 bytes.
Remote Play frame 0.2 showed v66 d9a70d7 2026-12-15 05:29 on PPSA99456.
Frame 0.3 showed KinoZal.TV 0.1.3.10 in the catalog at six seconds.
The owner archive and the installed WSL Movian M7 7.0.273 archive
matched SHA-256 6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce.

KinoZal opened on the primary HTTPS mirror with the existing owner profile
and no credential prompt (frame 0.5). The new releases category returned
8095f00c on the first launch (frame 0.8). After a full stop and relaunch,
the category listed releases at five seconds (frame 0.15). Selecting a
release returned 80431068 (frame 0.18). The active _022 plugin HTTP log
recorded HTTP 200 responses followed by status=0, rc=0x80431068 and
3073 ms. Helper klog returned no lines. Authenticated-only browsing,
torrent item selection and playback remain unverified. Console calls used
PS5Upload MCP. The title ran under standard access and Remote Play was
stopped afterward. No new P1b measurement was taken.

Native HTTP now reports the failed call stage in the plugin HTTP log as
well as the existing diagnostics stream. The stage is a fixed label and
the log contains no URL, headers or cookies. Full self-check and build
passed with the diagnostic change, eboot SHA-256
1353f390aa606d01c4e22df1ab780b67ac1f03c0c8eb1882b0eb13bfa785cb55.
The changed binary awaits the orchestrator commit and clean rebuild for
console verification.


## 2026-12-15 - Codex cycle 8, plugin catalog at startup

The full self-check and build passed from clean e773fe6. Pre-rebuild
eboot SHA-256 2a1f70e596064afe4ce66f829fd8732dbfe4d0e6ff81dc3b325269bce141e223.
Deployed eboot SHA-256
04fa57a0c8549e17ffebfa743a8695b4e5ecfa73954b2432b7633e8a91dface4.
PS5Upload job 1f8d1ba6 completed with readback on for 8470151 bytes.
Remote Play frame 0.2 showed v66 e773fe6 2026-12-15 05:25 on PPSA99456.

Opening Plugins at 13 seconds showed catalog stat errno 2 for both
app and data (frame 0.3). After a full stop and relaunch, opening
Plugins at 2 seconds showed KinoZal.TV 0.1.3.10 (frame 0.6). Its ZIP
matches the owner ZIP and installed Movian M7 7.0.273 package at
SHA-256 6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce.
The existing owner profile opened the primary HTTPS mirror without a
credential prompt and listed release folders (frames 0.8 and 0.10).
Release selection failed with 8095f00c (frame 0.11). A second full
restart again listed releases, then returned 80431068 at 10 seconds
(frame 0.32). The active _020 plugin-http.log recorded HTTP 200 for
the category and status=0 rc=0x80431068 after 3079 ms for the failure.
Authenticated-only browsing and playback remain open. The title ran
with standard access and Remote Play was stopped after testing.

The catalog now starts its existing background job during UI startup,
after preparing plugin file access. This addresses the delayed first
catalog scan. Explicit reload still rescans the catalog. The local
build-only pass retained the v66 footer and produced eboot SHA-256
8e96508b1c3becbfa9dedc59780b607566c74ae141d3cb3fa258b7737288e6d4.
The catalog change awaits the orchestrator commit and a clean
deployment. The prior P1b observation remains the bind evidence.


## 2026-12-15 - Codex cycle 7, KinoZal browsing after restart

The full self-check and build passed from clean aff3719. The preserved
pre-rebuild eboot SHA-256 was
35ae51e4b625bdb6be9aa5ded280c0e0794e9e6dded89deb7fea73481ea85212.
The deployed eboot SHA-256 was
4450bfc227e6593853294f751a893abcc43d080e301939177ec502d9006959e0.
The package ZIP SHA-256 was
52c2723e4e234d4bbdec99e58f7991f6e5904fbba496ed526552a35acaeaf2a5.
PS5Upload job 95aea7f7 completed with readback on and 8470151 bytes.
The installed eboot stat matched that size. Remote Play frame 0.1
showed the Home footer v66 aff3719 2026-12-15 05:20 on PPSA99456.

The owner ZIP and installed WSL M7 7.0.273 ZIP still matched SHA-256
6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce.
Frame 0.2 showed KinoZal.TV 0.1.3.10. Frame 0.5 showed the primary
HTTPS mirror. Category attempts at 17, 24 and 51 seconds returned
8095f00c (frames 0.8, 0.11 and 0.21). The route reached HTTP at the
point where cycle 6 had seen archive reopen errno 78. Reopening KinoZal
at 62 seconds showed its terms prompt again (frame 0.26).

After a full title stop and relaunch, KinoZal opened without a credential
prompt, and the category listed release folders at 7 seconds (frames
0.32 and 0.34). Selecting a release returned 8095f00c at 13 seconds
(frame 0.37). After another full stop and relaunch, an earlier release
selection returned 80431068 at 10 seconds (frame 0.43). In the active
_017 mount, the plugin HTTP log recorded successful 200 responses and
the release failure with status=0 and rc=0x80431068. File metadata
confirmed the existing owner profile still held a 320-byte keyring,
a 24832-byte cookie jar and the 213795-byte archive. Authenticated-only
browsing after restart and torrent playback remain open.

The launches used standard app access. The cycle 1 bind measurements
remain the P1b evidence (UDP 42000 and TCP 40000/42000 returned errno 13).
All console operations used PS5Upload MCP. Remote Play was stopped
after verification.

## 2026-12-15 - Codex cycle 6, v66 and KinoZal archive reopen

Full self-check and build passed from clean 58976e0. The eboot used for
deployment was staged and preserved with SHA-256
020cbdca3cd26fd6e9585cbd86e97daa20208cda6d943c76e7e55e9b0780a01f.
The pre-rebuild eboot SHA-256 was
618cd463d1c786148f2682991fa5a93a38343b1d430ba6d6710097239ccdc625.
PS5Upload job 3c191978 completed with readback on and 8469815 bytes.
Remote Play frame 0.3 confirmed the Home footer v66 58976e0
2026-12-15 05:14 on PPSA99456. The helper klog call returned no lines.

On the first launch, the catalog showed app and data stat errno 2
at 17 s (frame 0.5). The helper still listed the mounted assets and
profile. Fully stopped the title and relaunched into _014, PID 121.
The catalog was opened at 4 s and showed KinoZal.TV 0.1.3.10
(frame 0.12). The plugin opened on https://kinozal.cloudns.nz using
the existing owner profile, with no credential prompt (frame 0.13).
At 25 s a category selection failed with archive reopen errno 78
(frame 0.19). The helper independently confirmed that the 213795-byte
ZIP was present in the active profile. The package matches the
installed WSL M7 7.0.273 ZIP. No authenticated-only page or torrent
playback was reached. The prior P1b observation remains the bind
evidence for UDP 42000 and TCP 40000 and 42000 (all errno 13).

The runtime now retains one validated plugin ZIP within the existing
8 MiB package limit and reuses it on ENOSYS when opening another
route for that path. An in-app replacement or removal invalidates
the retained copy. The bundled host script is read at startup so the
same mount symptom cannot block that script on a later route.
This change covers reuse after the first successful archive open.
A late first catalog scan and persistent profile access still need
console evidence.

A WSL probe with the owner's ZIP injected ENOSYS on reopen and
verified byte equality, isolation by path, normal inspection failure,
EACCES rejection and invalidation. The full self-check and package
build passed. Local eboot SHA-256
604e5695674bae047f194296345fab1d00d10d1ea759bc6f48ac221b50c7ae08,
ZIP SHA-256 01b71a86a28e19e5e0e79efce5627a64f4030038ab6c2c9fcf5b4b77151ad3f4.
The patch awaits the orchestrator commit and clean rebuild for console
verification under the visible build ID rule.

## 2026-12-15 - Codex cycle 5, live KinoZal sign-in and build ID

Built and deployed clean commit 7afa8c5 to PPSA99456 through
PS5Upload, full-folder job e001707e. Home Remote Play frame 0.5
showed the footer v65 7afa8c5 2026-12-15 05:06. The deployed eboot
was 8469815 bytes. The staged eboot SHA-256 was
fdca0fd5c5092c66758be9c994f279ac37dd9baaa31c46ec5b28d9353f872b26.
The pre-rebuild eboot SHA-256 was
5e3557b0c93c3f4558ad8bb1041d807ab1d3ae7f4789c22ff94a6c2784597ad9.
The footer displayed v65 while the deployed package metadata was
01.000.066. The build now generates the UI version from contentVersion.
The full self-check and follow-up build passed, and the generated
header says v66. That build was kept local so the deployed commit ID
remains clean. Follow-up eboot SHA-256
d63602dd402b88fb2942207deb091bbdf6f587d28f73510a944d7d4262f7ad18.

Installed the owner ZIP matching the WSL M7 7.0.273 package. Remote
Play frame 0.26 showed KinoZal.TV 0.1.3.10. The existing profile had
saved kinozal.me in domain0. Preserved the previous archive and
setting in title data and selected https://kinozal.cloudns.nz for
this test profile. Frame 0.52 confirmed that origin in the native
sign-in prompt. The owner account was entered via the PS5 keyboard,
using separate text and accept calls through PS5Upload MCP. The live
POST returned status=302 rc=0 authenticated=1, and movian-ps5.log
recorded sign-in at 1797307880. Only file names and sizes were
checked for the resulting 320-byte keyring and 24832-byte cookie jar.

Fully stopped PPSA99456 (app ID 40983) and relaunched into sandbox
_012. The keyring and cookie jar were still present. KinoZal opened
a category and listed release folders without a login prompt
(frame 0.91). An authenticated-only page after restart remains
unverified. Selecting a release returned HTTP error 80431068
(frame 0.94), and a later selection failed reopening the plugin
archive with errno 78 (frame 0.99). No torrent item reached playback.

The launch used standard app access with the explicit lift request
disabled for this title. The earlier P1b observation in Cycle 1
remains the available bind evidence.

## 2026-12-15 - Codex cycle 4, KinoZal primary mirror and v66 build

The owner ZIP and the M7 7.0.273 installed ZIP have the same SHA-256
(6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce).
Its 0.1.3.10 script initializes BASE_URL from the first mirror option.
The host now supplies the same default host used by native sign-in,
kinozal.cloudns.nz. The domain0 setting remains editable, and the
plugin's other mirror options remain selectable. The first option
uses a stable setting value so it follows subsequent domain0 edits.

An offline run of the unmodified owner ZIP with the packaged JS host
selected the primary HTTPS origin, a saved custom origin, and a saved
fallback. The native keyring and cookie fixture and JS mirror regression
passed in the full self-check and PPSA99456 build. Game category 0 and
the footer build ID remain in the package. Content version is 01.000.066.

Local build 6e1aa5c+dirty 2026-12-15 05:04. Eboot SHA-256
3980faccc8c8a04be7d201586d3f2e9f483c968c9ee8632a4fc14b826ed3b7cf.
ZIP SHA-256 45d1e9084a6bff87e76e328f0d2230b0a027acc27460af01f8732d8c807b3246.
Pre-rebuild eboot SHA-256
af4f60972d375ac7c59fa97b655483ebf0ec92346c515d8cd4b16307638fbd87.

PS5Upload engine status and recent events were read. Deployment and
on-screen confirmation await the orchestrator commit and clean v66
rebuild. The full folder carries the changed JS host and version metadata.
Owner-account sign-in, restart persistence and playback are still open.
The earlier P1b bind measurements are recorded in the Cycle 1 entry.

## 2026-12-15 - Codex cycle 3, KinoZal re-login time budget

Kept the pending archive-read and HTTPS mirror fixes. The native plugin
handler now counts the KinoZal re-login POST and page fetch together as HTTP
wait time. Previously, a re-login could consume the 300 ms script budget
before the page handler resumed. This follows from source inspection. The
owner's 0.1.3.10 ZIP again matched the WSL M7 7.0.273 installed package.

Full self-check and PPSA99456 build passed, along with the standalone WSL
KinoZal keyring and cookie test. The standalone test uses a mock HTTPS
response and does not exercise script timing. Local build ID
6e1aa5c+dirty 2026-12-15 05:00, eboot SHA-256
2dc71d1732607b76acc9f9a1e24103aaaefc0c21bdc5eefe27e483f63605854c.
Pre-rebuild eboot SHA-256
3168ca7a5434a60599a465bbd7bf1f02ebc0702eaa39f327dbd47101afae570f.

PS5Upload engine 13.1.38 reported no running game. Console checks were
read-only. A clean committed build is required before deploy. On-screen
build ID, owner-account sign-in and restart persistence remain unverified.

## 2026-12-15 - Codex cycle 2, KinoZal 0.1.3.10 mirror and keyring

Cycle 1's build passed before the executor stopped. Its pending source edits
were still present. The owner ZIP matches WSL M7 7.0.273's installed
kinozal.tv.zip (SHA-256 6c886427fefd964a42c5115ee80cb5ceb189d5d97cbea0724acee7624bca46ce).
The packaged JavaScript uses full URLs for the mirror options and POSTs to
the selected origin's takelogin.php. This is package inspection evidence.

The native selector accepts a full HTTPS mirror URL with the existing
hostname validation. The expanded host check removes the protocol option
and the cookie jar, then verifies that keyring restore POSTs to the saved
HTTPS origin. It checks cookie reuse on the next request, rejection of
HTTP and path-bearing origins, and compatibility with legacy settings.

Full self-check and PS5 packaging passed. Local build ID
6e1aa5c+dirty 2026-12-15 04:57. PPSA99456 eboot SHA-256
680a41960506d58a2146aa28d47d13411d7a47cf7df2530e7100601f30f8875d.
Deployment awaits the orchestrator commit and a clean rebuild so the
visible footer identifies the tested commit. PS5Upload reported no running
game. Console checks were read-only. Owner-account authentication,
delayed plugin reopening, restart persistence and playback remain
unverified for 0.1.3.10. The earlier bind results are recorded below.

## 2026-12-15 - Cycle 3, delayed plugin reads on PPSA99456

Clean aa5762d passed full self-check and build. PS5Upload job ae9cdd2c
completed with 8468439 bytes, readback on. Host eboot SHA-256
0ed49a0f98e2ff47e7297c9a309f51a28fcf8190a9306cb79e8ce7fd0ecaf23c.
RP Home 0.5 showed v65 aa5762d 2026-12-15 04:46. Klog identified PID 110.
In _005, movian-ps5.log recorded STPP 12000 and catalog count=2 at +10 s.
movian-dns.txt reported status=1 path=consumed, acknowledged=0.

Home > Plugins > Down > R3 opened KinoZal 0.1.7 with browse rows and
the login failure message (RP 0.9, uptime 15 s). Circle > R3 showed
archive read failed, reopen errno=2 (0.12, 21 s). The helper still
listed the 371761-byte ZIP in download0/plugins-v23. Local samples
also returned errno=2 for its manifest (0.24, 56 s). Returned Home
and stopped RP. No account used or new desktop behavior inferred.

Added startup handles for bundled assets and the title profile.
Plugin reads retry ENOENT relative to these directories. Full build
and standalone WSL kinozal_login passed including a renamed profile
with mirror settings and valid cookies restored without another POST.
This tests reads only. Catalog enumeration and writes still use paths.
After orchestrator commit, deploy clean and repeat early catalog then
both delayed R3 opens. Live authenticated restore remains unverified.

## 2026-12-15 - Cycle 2, timed plugin reopen on PPSA99456

Clean a1e5cba full build passed. PS5Upload job 216798ce sent 8467959
bytes, host eboot SHA-256
f5bed73050a80a7b83eca62586abc290c9fd6ed848692ee51ecda607627c7896.
RP 0.2 confirmed v65 a1e5cba 2026-12-15 04:42. STPP listened on 12000.
At 12 s the catalog was empty despite the ZIP in _002/download0.
After restart _003 listed both plugins. KinoZal opened, then both it
and Local samples failed to load their manifests (RP 0.16 and 0.19).
A frame request remained pending until restart (frame 8, hash 5fc6d546).

On _004, movian-ps5.log started at 1797306244, catalog count=2 at +2 s.
Home > Plugins > down > R3 then Circle > R3 produced two 15-row pages
at +3 and +5 s (RP 0.29 and 0.30). Circle > R3 at 14 s showed manifest
failure (0.32), absent from the log. Klog identified PPSA99456 PID 109.
Returned Home and stopped RP. No account or synthetic keyring used.
Successful authentication remains unverified. Timing alone does not
establish why reads fail. No new desktop behavior inferred.

Added path-free UI diagnostics for empty catalog stat failures and
plugin engine, archive read, ZIP or manifest failures with reopen errno.
Full self-check and build passed locally. Pending orchestrator commit
and clean redeploy. Repeat the early and delayed opens after commit.

## 2026-12-15 - Cycle 1, KinoZal automatic login attempt on PPSA99456

Full self-check and build passed at 04:35:31 from clean 73a1197 including
45ea305. PS5Upload job 656b8dc1 completed. The engine checksum differed,
so download c2533606 verified all 8467959 bytes by host SHA-256
964e72acb5d4977621533db71e22760b29cef594e52b43ad9810437d46a4ad7a.
Remote Play Home frame 0.4 showed v65 73a1197 2026-12-15 04:35.
movian-ps5.log recorded STPP on 12000. The previous binary was
4c5b94f7d04515ce08c72db2ef6e0defb49dd6a21b24b67aa9515e5362280a4b.

The active image initially lacked plugins-v23. M7 7.0.273 in WSL had
installedplugins/kinozal.tv.zip 0.1.3.10 with a full URL in domain0.
Used the console's 0.1.7 package and kinozal.me for the native test.
No desktop login was exercised. The standalone kinozal_login host test
passed including simulated successful restore.

Staged the cycle 9 synthetic keyring without httpcookies. Accept plugin
terms reported a setting write failure, so the selected setting was
seeded manually. After games_stop confirmed exit and games_launch,
Home > Plugins > KinoZal.TV > R3 opened without credential entry.
The active sandbox changed from PPSA99456_000 to PPSA99456_001.
download0/plugin-http.log showed login status=403 rc=0 authenticated=0,
auto-login restored=0 and page status=200. Remote Play frame 0.54 showed
the failed login and browse rows. No jar was created. This verifies the
restart attempt only. Successful live re-login still requires an accepted
account. Reopening with R3 showed Could not load plugin manifest (frame
0.63), preventing a retry-delay check. Investigate file access after the
first plugin page. Removed the fixture from the store and overwrote its
disabled copy with one byte. Removed temporary app0 staging files.

P1b evidence from the running title before deployment came from the same
_000 download0 mount. movian-dns.txt showed acknowledged=1 data_open=1
status=5. movian-bindmap-postlift.txt showed bind_errno=13 for UDP 42000
and TCP 40000 and 42000, 0 for TCP 12001, 12010 and 30000. Discovery
stays disabled. The rebuilt title reported status=1 path=consumed, so
these measurements belong to the preceding run.

## 2026-12-14 - Cycle 9, KinoZal keyring persistence and auto re-login (console check pending)

M7 reference: ~/.hts/showtime/settings/keyring stores plugin-<id> username/
password as clear JSON and the keyring lookup precedes the auth dialog; the
real KinoZal.TV.js only asks for credentials when logged==false. The native
app had no credential persistence, so an expired session forced manual entry.

Added app/src/plugin_keyring.hpp (bounded 320-byte Keyring POD, non-empty
control-free validation) and wired plugins.cpp: a successful kinozal_login
now saves credentials 0600 to KinoZal.TV.stores/keyring via the existing
tmp+rename writer, and the new kinozal_restore_session() runs from
request_http for KinoZal.TV URLs under the validated login origin. It skips
when the jar still holds unexpired uid/pass for the host, otherwise re-POSTs
the stored login and backs off 600 s after a failure. Credentials are erased
after use. plugins.hpp declares the restore entry point.

tests/kinozal_login.cpp now asserts the keyring is written 0600 with the
accepted pair, that removing the jar makes the next restore re-POST takelogin
(requests 2) and recreate the jar 0600, that fresh cookies and foreign origins
trigger no request, and that a missing keyring restores nothing. The host
test passed with MOVIAN_HOST_PLUGIN_HEADERS set; full movian-build.cmd
self-check+build PASS 09:32:41 local. SHA-256 for PPSA99456

- Tested eboot 01d21ba9088ef8d8b6fbb1ab45ea655269038dacb006a09108bbdc1d5a569e5b
- Tested ZIP 1c1238e9eb6d669fead89f8d637386355b6b5a63eb83d869f1849b0ea9edb19c

PS5Upload MCP only. Upload job d0be3346 completed; files_hash then reported
a stale eba2d685 for the deployed eboot, so the file was downloaded back
(job f61c1aeb) and hashed on the host: 8467959 bytes matching
01d21ba9, confirming the deploy. A retry upload was refused (ava1_refused_0)
and changed nothing. Launch returned 502; processes_list showed PID 138 and
movian-ps5.log a fresh playlist start with STPP listen=1, so the new build
boots on console. plugin-http.log still shows the earlier live KinoZal.TV
login (status=302 authenticated=1) and the 24832-byte session jar remains in
KinoZal.TV.stores.

The console-side auto re-login runtime check could not complete: a 320-byte
fixture keyring seed (sha256 22cdae0a) was staged and the session jar was to
be moved aside, but files_move was refused (fs_move_path_not_allowed) and the
sandbox download failed while the app was stopped. On relaunch (PID 139) the
PS5Upload helper stopped answering, ps5upctl elfldr health went absent and
the console stopped answering ping; two power_wake attempts over about five
minutes did not bring it back. Live-account re-login across a restart, the
console restore log lines and playback before transfer completion remain
unverified pending console power. Next step: after the owner restores console
access, seed the fixture keyring, move the session jar aside via the in-app
shell, trigger a KinoZal.TV request and confirm the auto-login log lines.

## 2026-12-14 - Cycle 8, RuTor redirect and legacy cookie expiry

Clean 56cb9db already had root-relative redirects and the ecd2d45
post-lift result (UDP 42000 and TCP 40000/42000 denied, discovery off).
WSL M7 7.0.273 installedplugins/rutorm.zip JS passes the torrent URL
to torrent:browse:. Desktop cookie date handling remains unobserved.

Standalone C++20 plugin_http_native failed to store a DD-Mon-YYYY
Expires cookie. Added that date format with the existing UTC validation.
Retest passed including expiry at the exact second and invalid leap day.
Full movian-build.cmd PASS 08:21:30 local, unzip -tq OK. SHA-256

- Prior eboot 8f47d70154979f51592d00de48b7ada72fe2673fc55ec6e87ff862a98ad3dd19
- Prior ZIP c60400957262bdf40610e66e2df912a1d3ae9938ea624e811309be774aea3fc5
- Tested eboot 49c8807641b8da17c9405980344f63c354a6cba5a11c24c9cf79488af2a72378
- Tested ZIP 4153459d0f34c56cbc0fb5c267855e68a2cc79aa578e94c8eb6ca07fb4db50cb

PS5Upload MCP only, PPSA99456 job 88a4209c. files_hash matched
8465431 bytes CRC32 952433899. Launch calls returned 502 and klog
gave no matching lines. processes_list confirmed PID 132, full stop,
PID 133. DNS ntoa=0. C7 fixture profile, installed RuTor.org and
Windows tests/console_rutor.py --session on controlled HTTPS.
RP session 31 Home L1 Up Up R3 opened /top, jar 24832 bytes. Repeated
after restart then Down Cross Cross Cross. All five session checks passed.
The one-second cookie expired. Only /download/0 received the legacy
Expires cookie ahead of the root cookie. The 302 rotated the root cookie
and /clip.torrent returned 447 bytes. movian-ps5.log rows 16/16/1.
RP 0.18 and in-app frame 1424 hash 3d9076b4 showed three files.

Down Cross selected shared/seeded.mp4. Tracker 200, 162 blocks served.
remote-diagnostics.log recorded first HEVC hardware frame 1920x1080
at 12766063 ms (torrent already complete), 11 verified pieces at
12766102, picture after automatic 3 s seek at 12767083 and stereo
PCM 48000 Hz at 12767085. Audio drain submitted 232063, dropped 56705.
RP 0.19 age 60 ms and in-app frame 2288 hash 0f9dd395 showed test bars.
E:\ps5-tools\logs\scope-c8 holds peer.out, eboot.bin and PNGs.

Restored fixture HTTP domain, removed staged CA, picker and domain0.
While stopped saved download0.dat.fixture-c8-0824 and restored original
download0.dat. PID 134 Home confirmed by RP 0.29 and frame 384 hash
965babab. RP stopped. List and Home copy calls returned 502 but downloads
showed the expected screens. Live account login, keyring restoration
and playback before transfer completion remain unverified in this run.

## 2026-12-14 - Cycle 7, RuTor root-relative 302 and padded cookies

Clean a86249a already included the redirect and ecd2d45 bind results
(UDP 42000 and TCP 40000/42000 denied, discovery stays off). WSL M7
7.0.273 installedplugins/rutorm.zip JS uses torrent:browse: with the
unescaped torrent URL. Desktop cookie parsing was not observed.

Native plugin_http_native failed on trailing spaces and tabs before
semicolons. Trim these from cookie pairs and attributes before validating
and storing. Standalone C++20 tests then passed including expiry and
path ordering. Full movian-build.cmd PASS 08:15:52 local, unzip -tq OK.
SHA-256 for PPSA99456

- Prior eboot 7f23fa4108da90eeb47fb9149456a4e24dfe95148d0ce28d1b0e2618e7b1b655
- Prior ZIP 92062eaf4091bff6e281644620b210907d8e86d44829568319417e1ad44bed89
- Tested eboot 8f47d70154979f51592d00de48b7ada72fe2673fc55ec6e87ff862a98ad3dd19
- Tested ZIP c2646b2bcdae04bcc6fe0a35d268d412081ae3bfdf16a2dd8e5530284a7ea0a8

PS5Upload MCP only. Jobs 85bd4cd3 and 494fa5b8 reported refusal (0).
files_hash matched local eboot 8465367 bytes CRC32 3974896887 and CA
1115 bytes CRC32 3568353925. Launch returned 502. processes_list
confirmed PID 129, full stop, PID 130. DNS ntoa=0. C6 fixture profile,
installed RuTor.org, Windows tests/console_rutor.py --session. RP 30
Home L1 Up Up R3 opened /top. Jar 24832 bytes mode 0600. Repeated after
restart then Down Cross Cross Cross. Server confirmed five session
matches including the padded /download cookie first only on /download/0,
expired cookie absent, rotated root cookie on /clip.torrent after 302
(447 bytes). movian-ps5.log rows 16/16/1. RP 0.25 showed three files.

Down Cross selected shared/seeded.mp4. Tracker 200, one peer, 162 blocks.
remote-diagnostics.log recorded 11 verified pieces at 12421315 ms,
first HEVC hardware frame 1920x1080 at 12421318 (already complete),
picture after automatic 3 s seek at 12422336 and stereo PCM 48000 Hz
at 12422339. Audio drain submitted 232319, dropped 56449. RP 0.29 age
63 ms and in-app frame 1408 hash 7641cfff showed moving test bars.
E:\ps5-tools\logs\scope-c7 holds peer.out, eboot.bin and movian-frame.png.

Restored HTTP fixture domain, removed staged CA, domain0 and picker.
While stopped saved download0.dat.fixture-c7-0818 and restored original
download0.dat. PID 131, klog named PPSA99456, RP stopped, home PNG
frame 664 hash 0c0b8cf5 confirmed Home. Live account login, keyring
restoration and live authenticated playback remain unverified.

## 2026-12-14 - Cycle 6, RuTor root-relative and sibling redirects on PPSA99456

Clean test/native-playback a423c4d included cd1d8c7 and the post-lift
test ecd2d45. UDP 42000 and TCP 40000/42000 were denied in that test,
so discovery remains off. Checked WSL showtime 7.0.273 installedplugins/
rutorm.zip RuTor.org.js lines 199, 646 and 875 for domain0 and the
torrent:browse: handoff. No desktop redirect trace. Native plugin_http
now resolves a sibling filename in the current directory and ignores
slashes in the previous query. The existing plugins.cpp loop handles both hops.

Standalone C++20 plugin_http_native passed after bounding the filename
scan to the trimmed header. Includes dot segment and scheme rejection.
Full movian-build.cmd self-check+build passed 08:10:44 local, unzip -tq OK.
SHA-256 for PPSA99456

- Prior eboot faaa638b901b8923765bc38a258509bd89d1dd58e7fa8602b6f224cee4a996c1
- Prior ZIP 7e46f23df86d687c7bd5f891e6a8543aa34826123f4ec2c7b9d2f89d0a974f73
- Tested eboot 7f23fa4108da90eeb47fb9149456a4e24dfe95148d0ce28d1b0e2618e7b1b655
- Tested ZIP 33aecf822740db9ca716b4e998915e20ead84a353eadf662258b4f53e6863f2d

PS5Upload MCP only. Jobs 2505f9a1 and 1973fb5d completed, eboot
8465255 bytes CRC32 170037199 matched. Stop and launch returned 502.
processes_list confirmed exits and PID 127 with C5 fixture profile.
movian-dns.txt ntoa=0. Windows tests/console_rutor.py --sibling served
controlled pages to installed RuTor.org. RP 29 Home L1 Up Up R3 Down
Cross Cross Cross. movian-ps5.log rows 16/16/1. Server checked /top
twice, /release/0, /download/0 (302 to /files/start), then 302 to
clip.torrent resolved as /files/clip.torrent (447 bytes). RP 0.11
showed three files. Down Cross selected shared/seeded.mp4.

Tracker 200, one peer, 162 blocks. Playback started at 1797232352.
remote-diagnostics.log first HEVC 1080p hardware frame at 12084879 ms,
11 pieces verified at 12084918, picture after automatic 3 s seek at
12085933 and stereo 48 kHz PCM at 12085935. Audio submitted 232831,
dropped 55937. RP 0.12 age 92 ms and in-app PNG frame 2528 hash
e3da99d8 showed bars at different positions. E:\ps5-tools\logs\sibling-c6
holds peer.out, peer.err, eboot.bin and movian-frame.png.

Removed picker, saved download0.dat.fixture-c6-0813 and restored original
download0.dat while stopped. PID 128, klog named PPSA99456, RP 0.18
showed Home. Stopped RP. Live site login, keyring restoration and
authenticated playback remain unverified.

## 2026-12-14 - RuTor HTTPS cookie order across restart and root-relative 302

Clean test/native-playback ca3529b already contained cd1d8c7 (302) and
ecd2d45 (post-lift UDP 42000 and TCP 40000/42000 denied). Discovery stays
off. Checked WSL showtime 7.0.273 installedplugins/rutorm.zip,
RuTor.org.js lines 199, 646 and 875 for domain0 and torrent:browse:.
Cookie order is a native decision, unverified on desktop. In
app/src/plugin_cookies.hpp send longer matching paths first, preserving
slot order on ties. A site-wide cookie previously preceded a later
same-name download cookie.

Standalone C++20 tests/plugin_http_native.cpp passed including expiry,
scope, ordering and redirects. Full movian-build.cmd self-check+build
passed at 08:05:01 local. unzip -tq passed. SHA-256 for PPSA99456

- Prior eboot d339f53b3f0a3919d3a3f4a66062b6e91ba885aa31ab9ec566d167673069ceb3
- Prior ZIP 3fc80efc94faede217bab91a4e46d968d623a1bd075aa66d18d5bcd3e8c48f0e
- Tested eboot faaa638b901b8923765bc38a258509bd89d1dd58e7fa8602b6f224cee4a996c1
- Tested ZIP 2583d61eed9f2b3ccfa3a8031ff0ca8e45d531c61da77e7ef9b42f91623991a5

PS5Upload MCP only. Job 089a5d1c reported refusal (0) but files_hash
matched 8465015 bytes and CRC32 726047289. Picker, test CA and domain0
jobs finished. Launches returned 502. processes_list confirmed PIDs
124, 125 and 126. klog named PPSA99456 and movian-dns.txt showed ntoa=0.

C4 fixture profile, RuTor.org 0.3.3.5, Windows tests/console_rutor.py
--session with a controlled HTTPS origin. RP 28 Home L1 Up Up R3
opened /top. Jar 24832 bytes mode 0600. Stopped PID 124, confirmed exit,
relaunched and repeated, then Down Cross Cross Cross. Five session
checks passed on /top twice, /release/0, /download/0 and /clip.torrent.
The one-second cookie was absent. Only /download/0 received both
same-name cookies, most specific first. Its 302 rotated the root cookie
and the root-relative GET returned 447 bytes. RP 0.13 showed three files.

Down Cross selected shared/seeded.mp4. movian-ps5.log showed 16/16/1
rows, tracker 200, one peer and playback at 1797232045. Logs and capture
in E:\ps5-tools\logs\scope-c5 include peer.out (162 blocks) and
movian-frame.png (frame 1296 hash e9f37ed3). RP 0.17 age 78 ms and
the PNG showed test bars at different positions. remote-diagnostics.log
recorded first 1080p HEVC hardware frame at 11777386 ms, 11 verified
pieces at 11777423, picture after automatic 3 s seek at 11778440 and
48 kHz stereo PCM at 11778442. Audio submitted 231807, dropped 56961.

Restored fixture HTTP domain, removed staged CA, picker and domain0.
Saved download0.dat.fixture-c5-0807 and restored original download0.dat
while stopped. RP 0.31 showed Home on PID 126. Stopped RP. Live account
login, keyring restoration and live authenticated playback remain open.

## 2026-12-14 - RuTor query-only redirects and playback on PPSA99456

Clean test/native-playback a81b473 included root-relative 302 support
(cd1d8c7) and the post-lift bind check (ecd2d45, UDP 42000 and TCP
40000/42000 denied). Added query-only Location handling in plugin_http.cpp
and .hpp. Keep the current path and replace its query. The four GETs
in plugins.cpp suffice for three hops. Checked desktop M7 7.0.273 WSL
installedplugins/rutorm.zip RuTor.org.js lines 199, 646 and 875 for the
domain setting and torrent:browse: handoff. No desktop redirect trace.
The redirect policy is a native choice.

Standalone C++20 tests/plugin_http_native.cpp passed including exact
capacity, rejected truncation and query replacement. Full movian-build.cmd
self-check+build passed at 07:59:39 local. unzip -tq passed. SHA-256

- Prior eboot de1c6de3e65ae6f45752eedeb2104304e575f319178a13a2714112c3f6798a11
- Prior ZIP bd5787dba83a209859fd271a7627f64e47e9ab8eb9201587dfe7ec43cca08062
- Tested eboot d339f53b3f0a3919d3a3f4a66062b6e91ba885aa31ab9ec566d167673069ceb3
- Tested ZIP aa926d527598ff969204a2632fb2dcaaa832fe3062c28e580b302d6ae8bb7188

PS5Upload MCP only. Jobs 7e5c4403 and 8d233586 completed. Eboot
8464839 bytes CRC32 1754884632 and picker CRC32 4179940924 matched.
Launch returned 502. processes_list confirmed PID 122, klog named
PPSA99456 and movian-dns.txt showed ntoa=0. Used C3 test profile,
RuTor.org 0.3.3.5 and tests/console_rutor.py --chain on the Windows
LAN host. Files under E:\ps5-tools\logs\query-c4 include peer.out,
peer.err, eboot.bin and movian-frame.png.

RP 27 from Home, L1 Up Up R3 Down Cross Cross Cross. movian-ps5.log
showed 16/16/1 rows. The server validated /top twice, /release/0,
then /download/0 to /next, query-only on /next and absolute same-origin
to /clip.torrent (three 302s then 447 bytes). RP 0.8 showed three files.
Down Cross played shared/seeded.mp4. Tracker 200, one peer, 162 blocks.
remote-diagnostics.log recorded first 1080p HEVC hardware frame at
11407881 ms, 11 verified pieces at 11407908, picture after automatic
3 s seek at 11408936 and 48 kHz stereo PCM at 11408938. Audio drain
submitted 233343 and dropped 55425. RP 0.10 age 65 ms and in-app
frame 2408 hash 7641cfff showed moving bars at different positions.

Confirmed picker removal despite shell 502. While stopped, saved
download0.dat.fixture-c4-0801 and restored the original download0.dat.
Relaunch needed a retry. PID 123 and RP 0.22 confirmed Home. Stopped RP.
Live authenticated playback and keyring restoration remain unverified.

## 2026-12-14 - RuTor chained descriptor redirects on PPSA99456

Clean test/native-playback ecd2d45 already included root-relative 302
support (cd1d8c7) and the post-lift bind result above port 39999.
Extended app/src/plugin_http.cpp and .hpp to accept absolute Location
with the same scheme and authority, including explicit port. The existing
four-request limit in plugins.cpp stays in place. tests/plugin_http_native.cpp
checks case, port, downgrade, userinfo and double-slash handling.
M7 7.0.273 WSL installedplugins/rutorm.zip RuTor.org.js lines 646 and
875 hand torrent:browse: to the player. Redirect policy is a native
choice. No desktop redirect trace or live authenticated site test.

Standalone C++20 plugin_http_native passed. Full movian-build.cmd
self-check and build exited 0 at 07:55:09 local. unzip -tq passed.
SHA-256 for build/app/PPSA99456/eboot.bin and build/app/PPSA99456.zip

- Prior eboot 4ec644f5473138f8e474c35d55ec2c7eb2a8820a1e390522d92cff261cf13312
- Prior ZIP 07389fa6e6e40d1d97384b0d0f19d5bac50464bfb634e2a4e97a47d24e1ebddd
- Tested eboot de1c6de3e65ae6f45752eedeb2104304e575f319178a13a2714112c3f6798a11
- Tested ZIP f2adb77e3360b421bb76fc53c46ee99787228f11c1a913e4e79a0a60a9922341

PS5Upload MCP only. Eboot job 87ed4aec reported refusal (0), but
files_hash matched local CRC32 771379704 and 8464775 bytes. Both
launches returned 502. processes_list confirmed PID 120, DNS ntoa=0,
no matching EXEC in sampled klog. Used the C2 test image, RuTor.org
0.3.3.5, picker CRC32 4179940924 and tests/console_rutor.py --chain
on the Windows LAN host. Evidence in E:\ps5-tools\logs\chain-c3.

RP 26 from Home, L1 Up Up R3 Down Cross Cross Cross. movian-ps5.log
showed 16/16/1 rows. peer.out recorded /top twice, /release/0,
then /download/0 (302 to /next), /next (302 to absolute same-origin
/clip.torrent), 447 descriptor bytes, tracker announce and 162 blocks.
RP 0.13 showed three files. Down Cross selected shared/seeded.mp4.
Tracker 200, one peer, playback at 1797231397. remote-diagnostics.log
recorded first 1080p HEVC hardware frame at 11129318 ms, all 11 pieces
verified at 11129352, picture after automatic 3 s seek at 11130338
and stereo 48 kHz PCM at 11130340. Audio drain submitted 232063,
dropped 56705. RP 0.17 age 73 ms and movian-frame.png (in-app frame
2944 hash e3da99d8) both showed moving test bars at different positions.

Removed picker, retained download0.dat.fixture-c3-0756 and restored
the original download0.dat while stopped. Focus PID 121 and RP 0.23
confirmed Home. Stopped RP. Authenticated plugin playback remains open.

## 2026-12-14 - Post-lift bind results and RuTor redirect replay

Clean test/native-playback from 3f1cf24. The 302 support was already in
cd1d8c7. Rechecked desktop M7 7.0.273 installedplugins/rutorm.zip,
RuTor.org.js lines 199, 646 and 875 for domain0 and torrent:browse:.
No new desktop session or live-site authentication test.

app/src/ui.cpp, ui.hpp and screen.cpp now repeat the startup socket
matrix after acknowledgement and successful data access. PS5Upload MCP,
PPSA99456 PID 118, fresh profile. Under PPSA99456_000/download0,
movian-dns.txt showed ntoa=0, acknowledged=1 data_open=1 status=5.
Compared movian-bindmap.txt with movian-bindmap-postlift.txt. Both
reported socket_errno=0 and bind_errno=13 for UDP 42000, TCP 40000
and TCP 42000. TCP 30000 stayed free. TCP 12000 changed from 0 to 48
after STPP started on 12000 per movian-stpp-port.txt. Kept direct STPP
and left UDP discovery off. Other high ports remain untested.

Standalone C++20 plugin_http_native passed. Full movian-build.cmd
self-check+build passed at 07:50:10 local. unzip -tq passed. SHA-256

- Prior eboot ff31c9eb0a55bf5e295fd45dc1c65578e050050ad86e8b1dcb1259ee2d6b1088
- Prior ZIP b02371091c86c7dbc6ad727b693b9b930ad8b3225756c364c355ab7091cbed18
- Tested eboot 4ec644f5473138f8e474c35d55ec2c7eb2a8820a1e390522d92cff261cf13312
- Tested ZIP 60e473fe3ca5640856fbeb35e22d4039596216d8bb2859c92efb5c3107d66475

Eboot job completed, 8464711 bytes CRC32 168671966 matched. tosaccepted
job reported refusal but CRC32 matched 2212294583. Launch replies and
the PID 118 stop returned 502. processes_list confirmed both launches
and exit between them. No matching EXEC in sampled klog.

RuTor.org 0.3.3.5 CRC32 1363014311, controlled LAN origin, Windows
tests/console_rutor.py --redirect and picker CRC32 4179940924.
RP 25, Home L1 Up Up R3 Down Cross Cross Cross. Frame 0.16 showed
three files. Down Cross selected shared/seeded.mp4. Evidence under
E:\ps5-tools\logs\bind-c2 includes both maps, DNS, eboot and peer.out
(/top twice, /release/0, /download/0 302, /clip.torrent 447 bytes,
verified tracker announce and 162 blocks). movian-ps5.log reported
tracker 200, one peer and playback at 1797231119. remote-diagnostics.log
recorded first HEVC hardware frame at 10851552 ms, 11 verified pieces
at 10851603, picture after seek to 3 s at 10852575 and 48 kHz stereo
PCM at 10852577. Audio drain submitted 233087 and dropped 55681.
RP 0.20 age 70 ms showed color bars during playback. In-app frame 2488
f978a0ce (download.png) showed 19% verified. Frame 3152 e527c57f
(movian-frame.png) and RP 0.26 showed the final 1080p picture at 0:05.

Removed staged settings and picker, retained download0.dat.fixture-c2-0751
beside the restored original image in /user/download/PPSA99456.
PID 119 showed Home (RP 0.37), consumed status 1, no post-lift file
and STPP 12000. Stopped RP. Live authenticated playback remains open.

## 2026-12-14 - RuTor HTTPS session survived restart and rotated on 302

Phase 3/4, SPEC 2/3. Clean test/native-playback from 3a84f3a. The
root-relative redirect was already committed in cd1d8c7. This run adds
per-plugin HTTPS cookie storage for page requests, KinoZal login and
each descriptor GET in plugins.cpp and plugin_cookies.hpp. The jar in
plugins-v23/<id>.stores/httpcookies holds up to 16 cookies, scoped to
the issuing authority and path. Max-Age and standard GMT Expires are
supported. Session cookies get a 30-day fallback by design. Parent-domain
sharing, keyring persistence and authenticated live-site login remain open.

Desktop reference, M7 7.0.273 in WSL. Checked the field names in
~/.hts/showtime/settings/httpcookies (name, domain, path, value, expire)
and installedplugins/rutorm.zip RuTor.org.js lines 199 and 872-875
(domain0 and torrent:browse:). KinoZal's installed script calls
popup.getAuthCredentials. No new desktop login or expiry test.

Standalone C++20 plugin_http_native passed, including redirect rejection,
path and origin checks, deletion, expiry and leap dates. Host kinozal_login
with the kit headers passed the mock login, disk reload and mode checks.
The PS5 linker lacked strptime/timegm. Replaced those with UTC parsing.
Full movian-build.cmd self-check+build passed 07:41:53 and again 07:45:17
after changing cookie file creation from 0666 to 0600. unzip -tq passed.
SHA-256 for build/app/PPSA99456/eboot.bin and build/app/PPSA99456.zip

- Prior eboot 865704f0f74c5a507c1dfd955878e9de22a40eecb530b440e8c400f2f19b36c2
- Prior ZIP 0c79a993cdb46892cb89adc14e94148581f0fd216a4b4cd5e81d33812f0c41b1
- First eboot 2d324a6030c7ff574aa9b0906eb58a211669d182536ae9d5548ef5e6e9f46148
- First ZIP 8e08fe70155428d297ead03ee96594e098d66ae7168bc11ee7edfd4709caff6d
- Final eboot ff31c9eb0a55bf5e295fd45dc1c65578e050050ad86e8b1dcb1259ee2d6b1088
- Final ZIP 3859b0f66f2ebfde815dd457f879aa8983b8075ea1b6525dc0ca809a575ff790

PPSA99456 via PS5Upload MCP. Repeated the earlier picker recipe with
unmodified RuTor.org 0.3.3.5 (CRC32 1363014311), HTTPS domain0 on
192.168.10.115 port 48645, tests/console_rutor.py --session <cert> <key>.
Only the public movian-rutor-ca.pem went to app0. plugin_http.cpp loads it
for the four exact fixture GET routes. The host checks a fresh random
cookie and replaces it on the 302. Evidence in E:\ps5-tools\logs\rutor-session
(first.out, first.png, peer.out, movian-frame.png) and sandbox download0.

- First build, PIDs 113 then 114. RP 0.69 and frame 1408 hash a4a90a53
  showed playback. First hardware frame at 10374093 ms preceded piece
  completion at 10374137. Final upload jobs_wait reported refusal (0)
  but files_hash matched 8464455 bytes and CRC32 1471924329. Launch
  returned 502. processes_list and RP confirmed PID 115, then no app
  after games_stop, then PID 116 on relaunch. DNS ntoa=0. No matching
  EXEC in the klog sample.
- Final build, RP 24. Home L1 Up Up R3 opened /top (0.101). stat showed
  24832 bytes mode 0600. After restart repeat then Down Cross, Cross,
  Cross. peer.out confirmed five cookie matches on /top twice, /release/0,
  /download/0 (302), and /clip.torrent (447 bytes, rotated cookie).
  RP 0.107 showed three files. Down Cross selected shared/seeded.mp4.
  Tracker 200, one peer, 162 blocks. movian-ps5.log recorded playback at
  1797230760. RP 0.110 age 71 ms and frame 712 hash 9ec05819 both showed
  color bars. remote-diagnostics.log recorded 11 verified pieces at
  10492389 ms, HEVC hardware 1920x1080 at 10492396, picture after automatic
  seek to 3 s at 10493399 and stereo PCM 48000 Hz at 10493401. Audio
  drain submitted 231551, dropped 57217. No claim of uninterrupted sound.
- Cleanup issue. Cross on Uninstall closed PID 116 without removing the
  plugin. Relaunched PID 117, removed staged ZIP, settings, torrent, picker
  and CA via MCP and stopped RP. The helper could not move the mode 0600
  fixture jar for deletion. Its only cookie expires after 600 seconds.
  Investigate uninstall separately. Next P1 test is a live authenticated
  descriptor or live magnet, beyond this controlled HTTPS origin.

## 2026-12-14 - Base32 plugin magnets and RuTor 302 playback

Phase 3/4, SPEC 2/3, test/native-playback from a9a2f95. Clean starting
tree. The redirect was already in cd1d8c7. app/src/torrent.cpp now decodes
32-symbol Base32 BTIH into the existing hex form and stops parsing at
fragments. tests/torrent_multi_peer.cpp checks both cases, invalid length,
invalid alphabet and fragments. tests/console_magnet.py adds --base32.

Desktop M7 7.0.273, profile and cache backup /tmp/m7-c3b32. Opened the
bare Base32 magnet for the controlled multi-piece metadata. navigator and
MAGNET in ~/.cache/movian/log/movian-0.log at 07:27:51.010-011 showed
the Base32 hash. Local observer on 127.0.0.1:48649 reported matched True
for the announced 20 bytes (a5563dc336978e0e2195a4ee313a7e6259b4df75).
Desktop closed. No changes to the peer protocol or tracker implementation.

Standalone C++20 plugin_http_native passed. Full movian-build.cmd
self-check+build passed 07:29:02, unzip -tq passed. SHA-256 follows.

- Prior eboot 210ce50907f77686a73498a6944c42a05e5f5c7bfc8e85adf1263a5d8b913ca0
- Prior ZIP da792c4a3a7d0f342878e9cccb80890103027a144e6e43e72b3fd4b1f80a71fc
- Tested eboot 865704f0f74c5a507c1dfd955878e9de22a40eecb530b440e8c400f2f19b36c2
- Tested ZIP e4da12681ea35550a8ae64e6974fa6f63bba590b1bd1074aa4a5373d46b6cb83

PPSA99456 via PS5Upload MCP, RP 23. jobs_wait reported ava1_refused_0
for eboot but files_hash matched 8460055 bytes CRC32 3165738644. First
launch returned 502. Focus and frames confirmed PID 109, DNS ntoa=0.
No matching EXEC in klog. Evidence in E:\ps5-tools\logs\c3b32 and
sandbox download0.

- Repeated the RuTor.org 0.3.3.5 LAN recipe below with console_rutor.py
  --redirect. peer.out shows /top twice, /release/0, /download/0 302,
  /clip.torrent 447 bytes and 162 blocks. RP 0.27 showed three files.
  Down Cross played shared/seeded.mp4 at 1797229827 in movian-ps5.log.
  RP 0.29 age 75 ms and in-app frame 2456 hash 632049f9 (redirect.png)
  showed color bars. remote-diagnostics.log recorded first HW HEVC frame
  at 9559257 ms, 11 verified pieces at 9559291, picture after seek to
  3 s at 9560276 and 48 kHz stereo PCM at 9560279.
- Removed override and picker. Ran console_magnet.py with the shared
  request, wrapped-magnet-test.zip, hevc-test.mp4 and --browse --base32.
  Copied ZIP into plugins-v23 and confirmed stop then relaunch, PID 110.
  Home L1 Up Up Up R3 Cross opened torrent:browse:magnet: via Magnet test.
  mag.out shows two verified announces, damaged then valid metadata and
  162 blocks. RP 0.46 showed three files. Down Cross played seeded.mp4
  at 1797229876 per movian-ps5.log. RP 0.48 age 59 ms and in-app frame
  1104 hash 6eff83b3 (movian-frame.png) showed HW HEVC 1920x1080 at 0:01.
  Removed temporary plugin and descriptor, stopped RP. Live-site magnet
  selection and authenticated descriptor retrieval across restart remain open.

## 2026-12-14 - Wrapped plugin magnets and RuTor redirect regression

Phase 3/4, SPEC 2/3 on test/native-playback from cd1d8c7. The redirect
already landed in that commit. The UI now uses one plugin URL parser for
selection, counts and background fetch. Bare magnets and magnets inside
torrent:, torrent:browse: and torrent:video: reach the tracker resolver.
Local file routes still fall through. Reference M7 7.0.273 evidence below
(/tmp/m7-c9.6SceYn, navigator and MAGNET at 23:59:24.199) covers bare
magnets. Installed rutorm.zip RuTor.org.js line 646 uses torrent:browse:
for downloads. Wrapped magnet behavior on desktop remains unverified.

Standalone C++20 plugin_http_native passed redirects and all four magnet
forms. Full movian-build.cmd self-check+build passed 07:20:33, unzip -tq OK.
SHA-256 before and after the build follows.

- Prior eboot 4ee9b0ce74f02b1167b334dff46fafe2c3399e7e17639b3c739a26dfd7603981
- Prior ZIP 8dcdd13946c4ca59f655caa807460f9c54af767a46e1f3e844ee2c1109c31a18
- Tested eboot 210ce50907f77686a73498a6944c42a05e5f5c7bfc8e85adf1263a5d8b913ca0
- Tested ZIP f2ac32f449d8376c4029981693b4834fc0a0e0fa4945c63765712acc1d4698fc

PS5Upload MCP only, PPSA99456. jobs_wait reported ava1_refused_0 for
the eboot, picker and magnet ZIP. Installed eboot 8459047 bytes CRC32
3776556281 matched the host. Both launches returned 502 but focus and
fresh frames confirmed new PIDs. DNS ntoa=0, no useful EXEC in klog.
Evidence under E:\ps5-tools\logs\c2wrap and sandbox download0.

- PID 102, RP 22. Repeated the RuTor.org 0.3.3.5 LAN recipe below with
  console_rutor.py --redirect. peer.out shows /top twice, /release/0,
  /download/0 302, /clip.torrent 447 bytes and 162 blocks. RP 0.34 showed
  three files. Down Cross played shared/seeded.mp4 at 1797229350.
  remote-diagnostics.log recorded HEVC 1920x1080 and 48 kHz stereo PCM
  at 9082387 ms, 11 verified pieces at 9082419 and picture after seek
  to 3 s at 9083423. RP 0.39 age 67 ms and frame 3096 dd6c3317
  (redirect.png) showed color bars. Removed LAN override and picker.
- PID 103. Ran tests/console_magnet.py build/movian-shared-test.request
  wrapped-magnet-test.zip app/assets/hevc-test.mp4 --browse on Windows.
  Copied ZIP into plugins-v23 before launch. Home L1 Up Up Up R3 Cross
  selected torrent:browse:magnet: via Magnet test. mag.out shows damaged
  then correct metadata, two verified announces and all 162 blocks.
  RP 0.61 showed three files. Down Cross played seeded.mp4, verified
  download in movian-ps5.log at 1797229444. Frame 1768 6d573061
  (movian-frame.png) showed HW HEVC at 0:01 and RP 0.66 age 74 ms
  showed playback ended at 0:05. Removed temporary plugin and its
  descriptor, stopped RP. Controlled tracker only. Next P1 checks remain
  a live site's magnet and authenticated descriptor across restart.

## 2026-12-14 - RuTor 302 playback and live search, stream and seek on PPSA99456

Phase 3/4, SPEC 2/3, test/native-playback from 94a058b. This closes the
pending redirect test below. The two runs exercise different server paths.

### Controlled redirect, PID 99

The working-tree plugin_http.cpp/.hpp and plugins.cpp accept only single
root-relative Location targets and recompute session headers per request.
The limit is four GETs total (three redirects). Standalone C++20
tests/plugin_http_native.cpp passed including rejection cases. Full
movian-build.cmd self-check+build passed at 07:08:47 local.

On Windows, tests/console_rutor.py --redirect with the staged picker request
(CRC32 4179940924) and unmodified RuTor.org 0.3.3.5 used the LAN domain
from the earlier fixture below. RP 19 from Home, L1 Up Up R3, Down Cross,
Cross, Cross, Down Cross. E:\ps5-tools\logs\redirect1\peer.out recorded
/top twice, /release/0, /download/0 302, /clip.torrent 447 bytes,
verified tracker announce and all 162 blocks. Under PPSA99456_000/download0,
movian-ps5.log at 1797228633 reported three files, one video, largest row 2.
Tracker 200, one peer, shared/seeded.mp4 playing at 1797228644.
remote-diagnostics.log recorded first HEVC hardware frame 1920x1080 at
8376811 ms, 11 pieces verified at 8376825, picture after automatic seek
to 3 s at 8377796, stereo PCM 48000 Hz at 8377805. Audio drain reported
218751 submitted and 70017 dropped. Diagnostics disabled at 1797228655.
RP 0.74 (67 ms old) and in-app frame 2792 hash e3da99d8 both showed
color bars. Local capture in logs/redirect1/redirect.png.

### Live RuTor, PID 100

Backed up WSL profile and cache in /tmp/m7-redirect1. M7 7.0.273
~/.cache/movian/log/movian-0.log recorded opening RuTor.org:search:Big Buck Bunny
at 07:11:49.995 and HTTP-4 GET /search/0/0/000/0/Big+Buck+Bunny then
200 at 07:11:50.095. Desktop closed. Installed rutorm.zip RuTor.org.js
lines 313, 402 and function search show that the plugin handles spaces.
app/src/ui.cpp now opens the keyboard for search rows and appends the
query to the route. node tests/plugin_rows.js with that ZIP passed the
20-result search and browse checks. Full build passed at 07:12:52.

Removed the LAN domain override and test descriptor before relaunch.
RP 21 with keyboard enabled, L1 Up Up R3, Cross, rp_keyboard text then
accept in separate calls. Big Buck Bunny returned five folders on rutor.info.
Down Down Cross opened the 1080p release, Cross fetched one MKV, Cross
started playback. movian-ps5.log recorded depths 2/3 with 5/10 rows,
one remote torrent, one video at 1797228897, 8388608 bytes RAM allocated,
playing before completion at 1797228913. Some peers timed out or refused
connections. Tracker 12 returned 200 with one peer. On exit the cache
reported 20 workers and 35 verified pieces.

RP 0.48 (79 ms old) and in-app frame 7208 hash 70fe6a3c showed the opening
landscape (logs/redirect1/live/movian-frame.png). HUD showed HW H.264
1920x1080. Paused at 0:21, Right reached 0:25. rp_input r2=1 showed
1:26 before the picture caught up at 1:23 (0.60). Resumed, l2=1 returned
to the title sequence at 0:27 (0.70). Circle returned to the file list
(0.75), then rp_stop. No live PCM measurement or audible check. Next P1
checks are a real plugin magnet and authenticated descriptor across restart.

### Deployment evidence

PS5Upload MCP only. jobs_wait reported ava1_refused_0 even for a new
temporary copy. A shell copy and lifecycle calls also intermittently returned
502. Verified installed eboot size and CRC32 after each upload, focus,
fresh logs, DNS ntoa=0 and both screens. klog -n 16384 had no useful EXEC
line. Both ZIPs passed unzip -tq. SHA-256 values follow.

- Previous ZIP ee7efeb7e8866e1c32dc229427fc3af8cb29b1478a26d327b2d5c963d5dc782b
- Previous and redirect eboot 025d8ed357208fa233371625a608fdf544acc656d1e2794b1ec887c6756d4abc (8458551 bytes, CRC32 1101844115)
- Redirect ZIP d1b6dd4d5fee6572e2e6957cfa4a76d64d94b4f29da8d137d3ef8827c5a84a83
- Search eboot 4ee9b0ce74f02b1167b334dff46fafe2c3399e7e17639b3c739a26dfd7603981 (8458919 bytes, CRC32 1327729606)
- Search ZIP 14bf099d4835f962b63a1a51c827c622fa397761e24ae3f64fac4e6d4a4184a1

## 2026-12-14 - Development mode, game category, Remote Play and bind() evidence

Owner decision 2026-12-14 06:21: speed first, game app category (see AGENTS.md "Development mode"). param.json now applicationCategoryType 0, contentBadgeType 1 (the starter kit lint accepts only (0,1) or (65536,2)), gameIntent launchActivity, attribute 0x62000000, attribute3 0x80040. Full self-check+build exit 0 (06:26 and 06:33). Deployed to /data/homebrew/PPSA99456 via PS5Upload upload_dir, then games_unregister (no source delete) and games_register for PPSA99456 only. Console app.db after re-register: tbl_contentinfo viewCategory=game, categoryType=0, contentBadgeType=1; installed param.json read back with category 0.

Remote Play: rp_start then rp_frame (1280x720, session 18) shows the Movian Plugins page, not black. Frame saved on the box as /workspace/movian-rp-game-category.jpg (laptop copy C:\Users\local.dulin.adm\ps5-evidence). No playback frame captured yet; pending.

bind(): the STPP listener on 0.0.0.0:42000 still fails with errno 13 in the game category. Diagnostic bind-matrix added in app/src/ui.cpp (06:33 build) shows: TCP 0.0.0.0 ephemeral port bind 0 (OK), TCP 127.0.0.1 ephemeral 0 (OK), UDP ephemeral 0 (OK), TCP 8080 errno 48 (EADDRINUSE, so policy allows it), TCP 42001 errno 13, UDP 42000 errno 13. So bind() works now in general; fixed ports 42000/42001 are refused, so this is a port-specific policy, not the media category. Next: try STPP on another port (ephemeral or 8080 range) and map the allowed range.
Note: the 06:33 eboot upload_file reported "console refused the transfer (0)" yet the log shows the new bind-matrix lines, so the new build ran; re-verify the hash before trusting it.

## 2026-12-14 - RuTor root-relative 302 redirect support, host-verified

Phase 3, SPEC section 2, test/native-playback from 3b00d2a, five uncommitted
files. torrent_redirect() in app/src/plugin_http.cpp follows only root-relative
Location targets on 301/302/303/307/308 and rejects absolute,
protocol-relative, duplicate, oversized or control-char targets. fetch_torrent()
in app/src/plugins.cpp retries up to 4 hops re-attaching session headers.
libhttp auto-redirect is disabled at plugin_http.cpp:192 so the 302 status
reaches the loop instead of being followed blindly.

Full self-check+build exit 0, started 03:28:12 and finished 03:28:59 local.
The eboot is byte-identical across the 01:12, 02:11 and 03:28 builds, so the
working-tree changes were already in the saved 01:12 package. The native
plugin_http test compiled standalone and passed with NATIVE_PLUGIN_HTTP_PASS,
including the new torrent_redirect asserts at the top of main() in
tests/plugin_http_native.cpp. Console end-to-end with the console_rutor.py
--redirect fixture is pending; no on-console redirect evidence yet.

A fourth full self-check+build at 04:52:40–04:53:12 local again exited 0 and
reproduced the same eboot 0099155b…, 8448551 bytes. The native plugin_http
test compiled standalone again and printed its pass line (NATIVE_TEST_PASS).
The ZIP is the same 7271240 bytes but rebuilds with a fresh hash because the
archive entries carry build timestamps; only the eboot is compared byte for
byte.

A fifth full self-check+build at 05:00:52–05:01:24 local again exited 0 with
`state=PASS, mode=self-check+build` and reproduced the same eboot
0099155b…, 8448551 bytes. The native plugin_http test compiled standalone
again and printed its pass line "Native HTTP initialization/retry, stage
errors, response reset and resource cleanup passed" with exit 0, covering the
new torrent_redirect asserts at the top of main(). The ZIP repacked to
cd7c860a…, same 7271240 bytes. No console action in this run; the console
end-to-end redirect check stays pending.

- Tested eboot 0099155b2d499fabb127ab18fec4a69f4927e9c9a3e2aa50b41cbaffa9d3cafc, 8448551 bytes
- Tested ZIP cd7c860ac3d74bd241ef4969618d41fec2c1ed641fa58549d6f1f7d0f65b817d, 7271240 bytes (05:00 build)
- Tested ZIP dc3db629b4822a5b79b775d3621df7f10d9dcb441a369bc301c713d31d61146e, 7271240 bytes (04:52 build)
- Prior tested ZIP 89746be10de5c117509fa597d7fd13b98b01972c91e6f3a4a0afb5e4cb98c621, 7271240 bytes

## 2026-12-14 - RuTor category through hardware playback on a LAN fixture

Phase 3/4, SPEC sections 2 and 3, test/native-playback from f985a02.
Unmodified RuTor.org 0.3.3.5 ran its real routes on PPSA99456. The site,
tracker and peer were controlled. Public-site playback still needs a
cleared release. No login, DHT, manual seek or uncached seek claim.

WSL showtime 7.0.273, profile and cache backup /tmp/m7-c10-ref.
~/.cache/movian/log/movian-0.log at 00:05:55.274 recorded opening
RuTor.org:category:/top:Top, HTTP-4 GET /top at .359 and 200 at .404.
Desktop closed. No desktop playback observed. Installed rutorm.zip
RuTor.org.js lines 292-399, 484-537, 772-798 and 832-876 explain
the two Top requests and category release fields. Earlier attempts
missed the second GET and hit a null regex match on incomplete details.
No torrent protocol changes. Existing reference TorrServer MatriX.151
server/go.mod and tsynik/torrent v1.2.34 connection.go, tracker/http.go.

On Windows run python -B tests/console_rutor.py --prepare from a staging
directory with the absolute script path. Upload movian-picker-test.request
to the title folder separately. Run again without --prepare on 192.168.10.115.
Use RuTor domain0 http://192.168.10.115:48645 and test tosaccepted=1.
app/src/ui.cpp checks the exact staged descriptor, plugin cache path,
file count and selected clip before starting timed diagnostics on Cross.
The route and media selection use the controller.

Offline plugin_rows.js passed 20 releases, console_shared.py passed.
Full self-check+build exit 0 at 00:07:19. ZIP integrity and archived
eboot verified. SHA-256 values follow.

- Prior eboot 72d1ec3c9769fd052313626fc14396d9b14512e8dbd1dac78e1af78a0bba141f
- Prior ZIP 7f54ed63d61a15d452c859436ec5a963c2f283a16d5284cd1ed8647415d1ed35
- Tested eboot 9126b4e9219751bb667a745928008ff2aa5398338f828f98485d0745715a4ad1
- Tested ZIP 81fa782220dfd655246c42a4e64cf53ea6657f91c7dbe3b65b546e1a065c7a36
- RuTor ZIP 4b511db85aba3f81933d59270c16ea912134c4e764b739f2efd21dd91521a531

Five uploads finished, CRC32 matched for eboot 8447815 bytes 3922292146,
request 4179940924, plugin 1363014311, domain0 455293122 and tosaccepted
2212294583. Copied temporary plugin and settings into plugins-v23.
Focus 16407, klog EXEC /app0/eboot.bin, DNS ntoa=0. RP 16 from Home
L1 Up Up R3, Down Cross, Cross, Cross, Down Cross. Under sandbox
PPSA99456_015/download0 movian-ps5.log showed depth 1/2/3 rows 16/16/1,
one remote torrent at 1797203418, three files and largest row 2 at
1797203423, tracker 200 one peer and playing shared/seeded.mp4 at
1797203430. E:\ps5-tools\logs\c10-peer.out recorded /top twice,
 /release/0, /download/0 (447 bytes), verified announce for
2c78cbda5d3ed7020a73de701b549d792a45db6a and 162 distinct blocks.
Fresh remote-diagnostics.log events follow.

    27436763 first hardware frame codec=hevc a=1920 b=1080 frames=1
    27436763 torrent complete at first frame codec=hevc a=0 b=0 frames=1
    27436777 verified pieces=11 bytes=2640741
    27437797 torrent picture after seek codec=hevc a=3 b=0 frames=33
    27437807 stereo PCM codec=hevc a=1 b=48000 frames=1024
    27442075 hardware drain codec=hevc a=-541478725 b=0 frames=212
    27443077 drain submitted=251519 nonzero=251458 dropped=37249 result=0

First frame preceded completion by 14 ms. Automatic seek after completion.
RP frame 0.44 black, 55 ms old. No visual or audible confirmation.
Diagnostics disabled at 1797203441. Stopped RP, removed staged files
and temporary plugin, descriptor and settings, checked both directories.
Normal relaunch focus 24599, _016 playlist start 1797203457. STPP bind 13 persists.

## 2026-12-14 - Plugin magnet picker to hardware playback and seek

Phase 3, SPEC section 2, test/native-playback from d6211b8.
tests/console_magnet.py now accepts the packaged clip after the ZIP.
It verifies the second announce against the same magnet hash, checks the
shared file layout against the piece hashes and serves the blocks with a
one-second pause after 32 blocks. In app/src/ui.cpp the exact opt-in
magnet fixture arms file diagnostics and the existing automatic seek on
Cross for its cached descriptor. Normal plugin playback is unchanged.

WSL showtime 7.0.273, profile and cache backed up in /tmp/m7-c9.6SceYn,
desktop closed. At 23:59:24.199 ~/.cache/movian/log/movian-0.log showed
navigator and MAGNET opening the controlled URI. Local observer recorded
no announce this run. No desktop playback claim. Installed rutorm.zip
RuTor.org.js emits torrent:browse: links. Offline node tests/plugin_rows.js
passed 20 releases. Reference remains TorrServer MatriX.151 server/go.mod,
tsynik/torrent v1.2.34 connection.go and tracker/http.go.

Host python3 -B tests/console_shared.py passed. On the Windows LAN host
run tests/console_magnet.py build/movian-shared-test.request
movian-magnet-test.zip app/assets/hevc-test.mp4 with checkout paths.
Full self-check+build exit 0 at 00:01:14 and 00:03:11. Final unzip test
passed and archived eboot matched. SHA-256 values follow.

- Prior eboot 6f30299209dcb24ae5078d9f4e74f108540be25e62c1f230d3d2ed970c69bcad
- Prior ZIP 659fcc38cb59d0d96804aa9d64ca8158b0b70acfa61aec2f7ebf6b16ca292df7
- Tested eboot 72d1ec3c9769fd052313626fc14396d9b14512e8dbd1dac78e1af78a0bba141f
- Tested ZIP 9a9fd3d9fe2f824a72989cd9ec5fd2794efe04c7bcbe7247b51eb4ec23d6feee

PPSA99456 uploads done. Final eboot 8447399 bytes CRC32 3539129411,
temporary plugin 692 bytes CRC32 3142469798 matched. Focus 40983,
klog createApp PPSA99456 and EXEC /app0/eboot.bin, DNS ntoa=0.
Under /mnt/sandbox/PPSA99456_010/download0 movian-ps5.log at 1797203010
showed queued magnet, two peers and three files, largest row 2. RP 15
Down Cross at 1797203024 led to tracker 200 one peer, RAM 2654208 bytes,
playing shared/seeded.mp4 and verified download. E:\ps5-tools\logs\c9-peer.out
shows damaged then valid a5563dc336978e0e2195a4ee313a7e6259b4df75,
left 16384 then 2640797, 162 distinct blocks. remote-diagnostics.log

    27031317 first hardware frame codec=hevc a=1920 b=1080 frames=1
    27031317 torrent complete at first frame codec=hevc a=0 b=0 frames=1
    27031342 verified pieces=11 bytes=2640741
    27032360 torrent picture after seek codec=hevc a=3 b=0 frames=32
    27036596 hardware drain codec=hevc a=-541478725 b=0 frames=211
    27037588 audio drain submitted=249727 nonzero=249667 dropped=39041 result=0

First frame preceded completion by 25 ms. Seek was automatic after
completion. PCM was stereo 48 kHz with drops. RP frame 0.6 black,
65 ms old. No visual or audible confirmation. Stopped RP, removed ZIP
(errno 2), left synthetic descriptor cached. Normal relaunch focus 49175,
_011 at 1797203051 without probe. STPP bind 13 persists.

The test injected the route result. Next verify real-site controller
selection through hardware output. Uncached seek priority, magnet DHT,
UDP/HTTPS discovery and authenticated site playback remain open.

## 2026-12-13 - Plugin magnet to file list on PPSA99456

Phase 3, SPEC section 2, test/native-playback from 26470c2. In
app/src/ui.cpp plugin magnet items now queue the background torrent job.
app/src/torrent_peer.cpp and torrent.hpp preserve the responding tracker
as announce outside the unchanged SHA-1 verified info dictionary.
app/src/plugins.cpp atomically caches the parsed descriptor for the
existing file picker. The 1 MiB limit includes the tracker wrapper.
Only the successful tracker is retained.

WSL showtime 7.0.273, profile and cache backed up, desktop closed.
At 23:53:32.176 ~/.cache/movian/log/movian-0.log recorded navigator
and MAGNET opening the synthetic magnet. /tmp/m7-c8.G86kfT/result
recorded left=16384, compact=1, event=started. No desktop peer transfer
or file picker observed. Installed rutorm.zip RuTor.org.js emits
torrent:browse: and the offline test passed 20 releases. Protocol
references remain TorrServer MatriX.151 server/go.mod and tsynik/torrent
v1.2.34 connection.go and tracker/http.go.

Full self-check+build PASS exit 0 at 23:55:43 local. ZIP test passed
and archived eboot matched. SHA-256 values follow.

- Prior eboot 0832b78d81beb586ef30bf8aeb7d2169c8a7ba9d4ed6b8fe5f0ff3277bcd45d5
- Prior ZIP bf5d4e12ee79ee3e7d6e0da01770b2ea6a0b01922759468ec8a28c7a1a8303ad
- Tested eboot 6f30299209dcb24ae5078d9f4e74f108540be25e62c1f230d3d2ed970c69bcad
- Tested ZIP 68907007fd5f103009f6b847d36ce1d29ec8c9ed0fed7cce49925ec7cf55a008

Ran tests/console_magnet.py build/movian-shared-test.request movian-magnet-test.zip
on the LAN host. Both uploads done, eboot 8447191 bytes CRC32 2059544482,
separate API v2 ZIP 692 bytes CRC32 3624668796. PID 138 app 16407,
DNS ntoa=0. /mnt/sandbox/PPSA99456_007/download0/movian-ps5.log recorded

    1797202588 movian-magnet-test plugin queued magnet
    v52 tracker=1 status=200 rc=0 peers=2
    1797202588 v59 opened torrent file list
    1797202588 Torrent files=3 video_candidates=1 largest_row=2

E:\ps5-tools\logs\c8-peer.out verified announce and two 33169-byte
responses, damaged then valid a5563dc336978e0e2195a4ee313a7e6259b4df75.
plugins-v23/movian-magnet-test.torrent had the expected announce header,
33226 bytes and CRC32 4248323734 matching an independently built descriptor.
Removed the temporary checksum copy. Helper refused sandbox removal so the
synthetic cache remains. RP session 13 frame 0.3 black, 64 ms old, stopped.
Removed test ZIP, confirmed errno 2. Normal relaunch PID 139 focus 24599,
klog createApp PPSA99456 and EXEC /app0/eboot.bin, _008 at 1797202651
without another probe. STPP bind still reports 13.

The fixture queued a plugin route result directly. Controller selection,
real-site magnet playback and seeking remain unverified. Next select row
2 and verify a fresh announce, piece reads and playback from this cache.
Magnet DHT and UDP/HTTPS discovery remain open.

## 2026-12-13 - Magnet HTTP tracker discovery on PPSA99456

Phase 3, SPEC section 2, test/native-playback from 7e9ce90.
In app/src/torrent.cpp, torrent.hpp and torrent_peer.cpp an empty peer
address selects magnet tr parameters. Decode each once, reuse descriptor
tracker validation and try up to three trackers and four peers total.
Only SHA-1 verified metainfo reaches the parser. app/src/ui.cpp exercises
this through the separate movian-magnet-test.request. Plugin selection
still shows the hash. Next hand verified metadata to the asynchronous
plugin file list and retain a usable descriptor for playback. Magnet DHT,
UDP/HTTPS magnet announces, real plugin playback and seeking remain open.

WSL showtime 7.0.273, profile and cache backed up, desktop closed.
Opened the synthetic three-piece magnet with a percent-encoded loopback
HTTP tracker. ~/.cache/movian/log/movian-0.log recorded MAGNET opening.
The local listener in /tmp/m7-cycle7.2pGNMW/observe.py recorded left=16384,
compact=1 and event=started in result before metadata was available.
No desktop peer transfer observed. Existing protocol references are
TorrServer MatriX.151 server/go.mod and tsynik/torrent v1.2.34
tracker/http.go, peer_protocol/handshake.go and connection.go.

Full self-check+build PASS exit 0 at 23:50:22 local, including
tests/torrent_multi_peer.cpp encoded query, duplicate, malformed and
fragment cases. Installed rutorm.zip offline rows passed (20 releases).
ZIP integrity and archived eboot verified, no request packaged. SHA-256

- Prior eboot 304ceae83615f75abc3adc9bcceb67910866e2569f98eac9567887e7e0d4e331
- Prior ZIP 7723b8a8e191976d2a93d2ff6947349cc243c517b62984984b576d144e3eadad
- Tested eboot 0832b78d81beb586ef30bf8aeb7d2169c8a7ba9d4ed6b8fe5f0ff3277bcd45d5
- Tested ZIP f4e754f95c3c0685aa03b7390b9af0a8e98630e5a5888d5f6cda7d72f8918383

Both jobs done, eboot 8446871 bytes CRC32 4278394126, request CRC32
178315405. PID 136, /mnt/sandbox/PPSA99456_005/download0/movian-ps5.log
at 1797202263 passed both direct tests, then recorded

    v52 tracker=1 status=200 rc=0 peers=2
    1797202263 magnet tracker discovery and verified file list passed

tests/console_magnet.py with build/movian-shared-test.request recorded
the expected binary hash and M7 announce fields, then two 33169-byte
exchanges in E:\ps5-tools\logs\c7-peer.out. Port 48647 served a damaged
tail, 48648 served a5563dc336978e0e2195a4ee313a7e6259b4df75. Title checked
three files with shared/seeded.mp4 in row 2 (2640741 bytes). DNS ntoa=0,
klog createApp PPSA99456 and EXEC /app0/eboot.bin. CLI listed title,
focus_app_id 23. RP session 11 frame 0.7 black, 72 ms old, stream stopped.
Removed request, confirmed errno 2 and normal relaunch in _006 at
1797202294, PID 137 app 8215, without another magnet test.

## 2026-12-13 - Multi-piece magnet metadata on PPSA99456

Phase 3, SPEC section 2, test/native-playback from 57cc2f7.
The direct-peer resolver now accepts info dictionaries up to 1 MiB
minus the eight-byte descriptor wrapper. app/src/torrent.cpp, torrent.hpp
and torrent_peer.cpp request one 16 KiB piece at a time, validate the
index, total and exact payload length, then check the full SHA-1 before
parsing. The six-second exchange deadline still applies to all pieces.

WSL showtime 7.0.273, profile and cache backed up, desktop closed.
Direct open of the synthetic magnet at 23:41:24.739 produced navigator
and MAGNET opening events for a5563dc336978e0e2195a4ee313a7e6259b4df75
in ~/.cache/movian/log/movian-0.log. No desktop peer resolution observed.
Protocol reference remains TorrServer MatriX.151 server/go.mod,
tsynik/torrent v1.2.34 connection.go requestMetadataPiece, as in the
single-piece test. Installed RuTor.org.js uses torrent:browse: at lines
646 and 875. This test does not exercise that route.

Host full self-check+build passed 23:43:48 local exit 0. Installed
rutorm.zip offline test passed (20 releases). unzip -tq passed, archived
eboot matched and no request shipped. SHA-256 values follow.

- Prior eboot c208f27322881c86b4cf927fd06e2634244bccc421aead3bfc990fc24e63ec44
- Prior ZIP 52a8cb9b2878586d2b546771070511b2386e04cc30b337e6e7dd16dc617f5f66
- Tested eboot 304ceae83615f75abc3adc9bcceb67910866e2569f98eac9567887e7e0d4e331
- Tested ZIP 569a342bdff5cb10faf3a62c6e984499d6ba6586e9340778f881735be92ff4b1

Both uploads done. Eboot 8445303 bytes CRC32 2473485926, separate
movian-magnet-test.request CRC32 178315405. PID 133 timed out with
zero accepts on a firewall-blocked interpreter. Retried unchanged with
the already allowed Windows Python running tests/console_magnet.py
against build/movian-shared-test.request. E:\ps5-tools\logs\m6-peer.out
records four connections from the console. Two 390-byte responses and
two 33169-byte responses, extension IDs 7 and 1, pieces 0, 1, 2 with
401 bytes last. The damaged tail hashed to 24d3020a08acd4bb3cac95a60b16f47ef502c3a8.
The valid reply returned three files with shared/seeded.mp4 in row 2
(2640741 bytes). PID 134 app 49175, app/src/ui.cpp opt-in check,
under /mnt/sandbox/PPSA99456_003/download0/movian-ps5.log

    1797201930 magnet single-piece rejection and file list passed
    1797201930 magnet three-piece rejection and file list passed

DNS ntoa=0, CLI klog createApp PPSA99456 and EXEC /app0/eboot.bin.
RP 10 frame 0.1 black, 80 ms old, stream stopped. Removed request,
confirmed ENOENT and relaunched normally PID 135 app 57367 at
1797201965 in sandbox _004. Plugin magnets still show only the hash.
Next test peer discovery and verified file-list handoff from selection.
Live release playback, PCM and seek remain open.

## 2026-12-13 - Live RuTor category to torrent file list on PPSA99456

Phase 3/4, SPEC sections 2 and 3. Branch test/native-playback from abf3c58.
The unmodified RuTor.org 0.3.3.5 plugin reached a live film release and
opened its one-file video descriptor with the controller. No LAN fixture
or domain override. Next test playback of a cleared video from a live
release with fresh decoder, PCM and seek evidence. No peer transfer,
playback, magnet or authenticated fetch claim in this test.

WSL M7 showtime 7.0.273, profile and cache backed up before launch.
~/.cache/movian/log/movian-0.log recorded RuTor.org:category:/top:Top
at 23:33:05.612, GET /top and HTTP 200 at 23:33:05.709. Desktop closed.
Desktop release selection was not observed. Installed RuTor.org.js lines
484-540, 772-798 and 832-876 implement category, list and torrent handoff.
Replaying the live response in the native JS host showed BASE_URL
prepended to a scheme-relative download link. WSL GET returned 404
(9 bytes) for that path and 200 application/x-bittorrent (14720 bytes)
for the download host. app/assets/plugins/host.js repairs only this
plugin's exact rutor.info double-host browse pattern with a numeric ID.
tests/plugin_rows.js checks isolation, query preservation and valid links.
app/src/ui.cpp counts HTTP(S) torrent links and nonempty video candidates
by extension, with a one-based largest row or zero. Browse keeps row 1.

Host node tests/plugin_rows.js ~/.hts/showtime/installedplugins/rutorm.zip
passed, including 20 offline releases. Full self-check+build exit 0 at
23:34:21 and 23:36:56 local. unzip -tq passed. SHA-256 values follow.

- Prior eboot 7e65ca9e4a8c4c793324aeabeea7ff202a6277f68dae3b8a4cdf132e3dd7f316
- Prior ZIP b196b067db5b4bf3d878ee19376aa420ba6ea05515ed05283a7cc856f36bb803
- Both tested eboots c208f27322881c86b4cf927fd06e2634244bccc421aead3bfc990fc24e63ec44
- Before repair ZIP 87be074609039726ed4f5b033cf53355acbea5fc03bc2ec43eda73113fcda681
- Final ZIP 6890c1006a29f78aad06c9119ea7a77757a81b4ff4119e2d7f47b16764ad02af
- Final host.js 9ea5b3dc26dba5429fedc859a6ebd645045cd2c20fe9dccf9cf25d6bc1a8db02

All upload jobs done. CRC32 eboot 1055422635 (8444503 bytes), host.js
3010016574, same rutorm.zip as previous test 1363014311 and temporary
tosaccepted 2212294583. Staged plugin and test setting in plugins-v23.
PID 129 RP 5 from Home L1 Up Up R3, Down Cross for Top, Cross on first
release then Cross on first link. /download0/movian-ps5.log reported
Could not fetch torrent descriptor at 1797201327. After host.js update
PID 130 RP 6 repeated this sequence. Depth 3 had four rows and one
remote torrent. At 1797201451 the file list opened with eight files,
zero video candidates and a 14720-byte RuTor.org.torrent.

PID 131 app 24599, same plugin entry then Down four times and Cross
for /kino, Cross for first release, Cross for descriptor. plugin-http.log
HTTP 200 sizes 258717, 95600 and 43403. Descriptor size 490452 bytes.
movian-ps5.log recorded

    1797201480 Plugin page depth=3 rows=9 selected=1 remote_torrents=1
    1797201486 v59 opened torrent file list
    1797201486 Torrent files=1 video_candidates=1 largest_row=1

CLI klog EXEC /app0/eboot.bin. RP frame 0.16 black, 49 ms old.
Stopped RP. Removed staging files and temporary plugin, descriptor
and setting (FTP DELE after helper refused sandbox rm). Verified clean
directories. Final relaunch PID 132 app 32791, playlist start 1797201526,
DNS ntoa=0 under /mnt/sandbox/PPSA99456_001/download0.

## 2026-12-13 - RuTor controller pagination and LAN playback start

Phase 3/4, SPEC section 2, test/native-playback from dcd1c91.
app/src/ui.cpp resets selection on successful route replacement and
keeps it on same-route refresh. Page logs now give depth, count and
one-based row instead of plugin-supplied titles.

WSL M7 7.0.273, profile and cache backed up, RuTor.org:start opened
at 23:26:37 in ~/.cache/movian/log/movian-0.log, desktop closed.
RuTor.org.js 0.3.3.5 lines 292-399, 484-522, 604-646 and 801-829
define these routes. The focus rule addresses our native row limit.
Desktop focus after pagination was not observed.

Host checks passed with node tests/plugin_rows.js against installed
rutorm.zip, python3 -B tests/console_shared.py and unzip -tq.
Full self-check+build exit 0 at 23:27:55 local. SHA-256 values follow.

- Prior eboot 868f1e96644c72c6c24a18cd20e93244bba3bdba0af74cd1625c88e00cc253c5
- Prior ZIP 59449d510fc3a2671b90e96460f97c33797c97751391b857eecb3d8e7f0cd6fa
- Tested eboot 7e65ca9e4a8c4c793324aeabeea7ff202a6277f68dae3b8a4cdf132e3dd7f316
- Tested ZIP d18cd2d9c1d4210fb0381697198dd8db3d3a3db0f79719f93f841809b2023738
- Unmodified rutorm.zip 4b511db85aba3f81933d59270c16ea912134c4e764b739f2efd21dd91521a531

PPSA99456 PID 126 app 57367. Four uploads done with matching CRC32
(eboot 8444231 bytes 4132505057, ZIP 1363014311, temporary domain0
455293122 and tosaccepted 2212294583). Staged in title folder, copied
plugin and test-only settings to /download0/plugins-v23 via helper.
No existing RuTor installation. LAN fixture and requests.log retained
in E:\ps5-tools\logs\rutor-dcd1c91. Generated 40 releases at /top,
served details and the shared descriptor from 192.168.10.115:48645.

RP session 4 from Home, L1, Up twice, R3 opened RuTor. Down Cross
opened Top (depth 2, 16 rows). Circle, Up twice, Cross opened the
next start page (15 rows after native separator filtering). Down Cross
requested /release/1. Circle, Up twice, Cross advanced from row 15.
Previously row 15 would still be in bounds. /download0/movian-ps5.log
recorded 1797200993 Plugin page depth=1 rows=16 selected=1. Cross
requested /release/14 (261 bytes, depth 2, five rows). Cross fetched
/download/14 (442 bytes) and opened the file list at 1797200999.
After processes_list, sent the previous tracker-shared.elf via PS5Upload.
Down Cross produced the following at 1797201007.

    v52 tracker=1 status=200 rc=0 peers=1
    playing shared/seeded.mp4
    v59 peer playback started before download completed
    v59 direct peer verified download

DNS ntoa=0, access disabled, CLI klog inconclusive. RP frames black,
later captures HTTP 429. Decoder diagnostics were stale. No frame,
audio or seek claim. Stopped RP, removed all temporary RuTor files
and verified both directories clean. Relaunch PID 128 app 23 at
1797201046. Next test live-site category to release playback with
fresh decoder diagnostics. Magnet and authenticated HTTPS remain open.

## 2026-12-13 - Remote torrent:video: plugin playback on PPSA99456

Phase 3/4, SPEC section 2, test/native-playback from 759d624.
app/src/ui.cpp preserves the URI through the plugin worker, fetches the
HTTP(S) descriptor and shares the local video selector. A replaced
plugin descriptor invalidates completed stream reuse at that path.

WSL showtime 7.0.273, profile and cache backed up before launch.
~/.cache/movian/log/movian-0.log recorded RuTor.org:start at 23:22:08.
On a separate direct open of torrent:video:http://127.0.0.1:48645/shared.torrent
at 23:22:23, M7 sent GET and initialized media settings at 23:22:24 for
torrentfile://2c78cbda5d3ed7020a73de701b549d792a45db6a/seeded.mp4.
Desktop closed. This establishes selection with one video among text files.

Host peer check python3 -B tests/console_shared.py passed with that hash.
python3 -B tests/console_inline.py --remote-video generated the temporary
API v2 plugin. Full self-check+build exit 0 at 23:23:35 local, ZIP tested.
SHA-256 values follow.

- Prior eboot b81eee9a10f883160dafd516feeb26c5d5a84d46481f4dfdbef175ad544b078d
- Prior ZIP 532eff56de898c525d81d5aaa205af06ac48445ef49c886619a5bcafab795764
- Tested eboot 868f1e96644c72c6c24a18cd20e93244bba3bdba0af74cd1625c88e00cc253c5
- Tested ZIP 11d9e4011bd2df81061252b66aa1988d24a85ef83913c946af6477756d5c829e
- Plugin fc4a387756294ef2aa7b383d7b113926a45cf630bd3b3e909360acbc109f2d20

Both uploads done, CRC32 3732433417 and 1324214104 matched. Used the
same tracker-shared.elf as the local video test and a one-shot server
at 192.168.10.115:48645 (GET /shared.torrent 200, 442 bytes). Focus
40983, syslog createApp PPSA99456 and PID 124 EXEC /app0/eboot.bin.
CLI klog inconclusive. DNS ntoa=0. /download0/movian-ps5.log at
1797200666 showed the plugin queued video fetch, tracker 200, one peer,
playing shared/seeded.mp4 and playback before download completion.
Diagnostics TCP bind error 13, /download0/remote-diagnostics.log recorded

    24672448 [peer] verified pieces=1 bytes=262107
    24672699 [decoder] first hardware frame codec=hevc a=1920 b=1080 frames=1
    24673169 [peer] verified pieces=11 bytes=2640741
    24673734 [decoder] torrent picture after seek codec=hevc a=3 b=0 frames=33
    24678060 [decoder] hardware drain codec=hevc a=-541478725 b=0 frames=212
    24679047 [audio] drain submitted=254079 nonzero=254016 dropped=34689 result=0

RP frame 0.5 black, age 61 ms. Audio drops remain. Stopped stream and
title, removed temporary ZIP, verified absence and relaunched PID 125
app 49175 at 1797200701 without probe. Startup injected the plugin item
into the asynchronous job. Next verify actual RuTor category and release
selection via controller. Live site playback, HTTPS and login remain open.

## 2026-12-13 - Paged plugin release lists on PPSA99456

Phase 3/4, SPEC section 2, test/native-playback from 09e6f82. In
app/assets/plugins/host.js a route emitting over 16 rows now gets a
Next page link. Replaying the route skips previously shown rows and
retains a bounded window. An async paginator follows the last window.
Replay can repeat HTTP requests and assumes stable ordering.

WSL showtime 7.0.273, backed up ~/.hts and ~/.cache/movian beforehand.
The navigator in ~/.cache/movian/log/movian-0.log opened RuTor.org:start
at 23:15:56. Desktop closed. No desktop release selection observed.
Installed rutorm.zip 0.3.3.5, RuTor.org.js lines 292-399, 604-646 and
801-829 append categories, release folders and torrent:browse: links.
The 16-row limit is specific to our native host.

Run node tests/plugin_rows.js ~/.hts/showtime/installedplugins/rutorm.zip
for offline replay with isolated settings and generated HTML. The real
plugin emitted 36 rows including 20 distinct release folders. Opening
the last one produced the expected torrent:browse: download link.
scripts/self-check.sh runs the standalone boundary and async cases.
Full self-check+build exit 0 at 23:19:03 local, ZIP integrity passed.

SHA-256 before and after the build

- Prior eboot a6788c037d1f827831277b0707e874677a48a73d3af78cbc39926e38c2d3d250
- Prior ZIP 85b726d67f0e6d12854ba482dab3ddc7cdfa7c4f7e8e35bd8d5764b893a02a3b
- Tested eboot b81eee9a10f883160dafd516feeb26c5d5a84d46481f4dfdbef175ad544b078d
- Tested ZIP 61e4b698e8e0b2e7400f30961211d96c657c062714711d871d9599e4351b187a
- host.js 2356e0b7122eb689fdf3a469ed1b99c53ff6b51cd0b6524a8b457e397dc4747b
- Fixture 383c0ab76763c6c34b8117624af387dd8f04b31ec17ac3a2e1a18587f890d013

With the shared fixture present, python3 -B tests/console_inline.py --paged
produces build/movian-paged-test.zip. Uploaded eboot, assets/plugins/host.js
and this temporary ZIP to the test title. All three jobs done, CRC32
309068094, 1817090394 and 191075808 respectively matched local files.
Focus app 24599, syslog createApp PPSA99456 and PID 121 EXEC /app0/eboot.bin.
CLI klog inconclusive. DNS ntoa=0, access disabled. The app/src/ui.cpp
startup probe verified 31 folder URLs in order across two continuations
and imported the inline descriptor. /download0/movian-ps5.log recorded

    1797200377 v59 opened torrent file list
    1797200377 movian-paged-test plugin route imported 3 rows, shared/seeded.mp4

Remote Play frame 0.3 black, 57 ms old. Stopped stream and title,
removed fixture ZIP, verified absence and relaunched PID 122 app 32791
at 1797200408 without probe. Next verify live RuTor navigation via
controller, release selection, descriptor fetch and playback. The
offline plugin test and console fixture do not establish that flow.

## 2026-12-13 - Remote plugin torrent browse fixture passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from 04c9a05. Existing
DHT edits were present in this build. This test covers a direct HTTP
item emitted by an API v2 plugin, without a plugin-side fetch or base64
redirect. app/src/ui.cpp routes remote torrent: and torrent:browse:
items to the plugin worker. app/src/plugins.cpp and plugins.hpp fetch
up to 1 MiB, require HTTP 200 and validate before replacing the plugin
descriptor. The existing KinoZal.TV same-origin session cookie rule
is shared with plugin HTTP. No persistent login claim.

WSL showtime 7.0.273, installed rutorm.zip 0.3.3.5, RuTor.org.js
lines 646, 875 and 984 emit torrent:browse: items. The desktop
navigator logged RuTor.org:start at 23:09:58. A separate direct open
of torrent:browse:http://127.0.0.1:48645/shared.torrent produced GET
200 at 23:12:25 and info hash 2c78cbda5d3ed7020a73de701b549d792a45db6a
in ~/.cache/movian/log/movian-0.log. Desktop closed after each run.

Run python3 -B tests/console_inline.py --remote with the console_shared.py
fixture, stage build/movian-remote-test.zip separately in /app0 and serve
the descriptor as in tests/console_metainfo.py. This run used a one-shot
PowerShell server on 192.168.10.115:48645. The startup probe calls the
plugin route, URI parser, fetch and file-list functions directly. It
does not exercise the controller or asynchronous job dispatch.

Full self-check+build passed 23:12:23 local, exit 0. ZIP integrity and
archived eboot checked. SHA-256 values follow.

- Prior eboot 514a9da345d8956a80d38beda25190932caa4b5778ef0fd1f399067b7df332d9
- Prior ZIP 3e64c0836a209cc0ecb1ea607c1be0db4c4c8498e74173ea9fdb919ed9d52dbf
- Tested eboot a6788c037d1f827831277b0707e874677a48a73d3af78cbc39926e38c2d3d250
- Tested ZIP 0e7c8309265d2aee09b440011b18fac6fddf9b4bb97aad4d0807fe659d0c432d
- Plugin ZIP 4dc0e2543c0620a4557fe911d2693a4912cf7be47763af42526d777c42ae889e

Both transfers done. Installed eboot 8442871 bytes CRC32 19998909,
plugin 643 bytes CRC32 4191941859. Focus PID 119 app 8215, syslog
createApp PPSA99456 and <119> EXEC /app0/eboot.bin. CLI klog inconclusive.
DNS ntoa=0, access disabled. Server saw GET /shared.torrent from
192.168.10.238 at 23:13:05, HTTP 200. /download0/movian-ps5.log recorded

    1797199987 v59 opened torrent file list
    1797199987 movian-remote-test plugin route imported 3 rows, shared/seeded.mp4

Helper xxd readback of plugins-v23/movian-remote-test.torrent matched
all 442 bytes and the desktop info hash via tests/console_inline.py
build/remote-119.torrent. Remote Play frame 0.3 was black at 67 ms.
Stopped stream, removed fixture ZIP, verified absence and stopped title.
Relaunch PID 120 app 16407 at 1797200025 without probe. Cache remains.

Next verify real RuTor release selection through the UI and playback.
HTTPS, authenticated fetching, redirects, remote torrent:video: and
magnet playback remain unverified.

## 2026-12-13 - Controlled magnet metadata passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from 1192d29.
app/src/torrent.cpp, torrent.hpp and torrent_peer.cpp implement a
single BEP 9 piece (up to 16384 bytes) with BEP 10 negotiation and
SHA-1 verification before parsing. app/src/ui.cpp exercises it on
startup only with a separate movian-magnet-test.request in /app0.
This direct peer test covers a hex BTIH and in-memory file list.
Normal plugin magnet navigation still displays the hash. Multi-piece
metadata, peer discovery from magnets and magnet playback remain open.
Next controlled discovery test is IPv4 DHT with a private control.

Reference [TorrServer MatriX.151 pin](PORT_LOG.md#2026-12-12--controlled-http-tracker)
and [tsynik/torrent v1.2.34 connection.go](https://github.com/tsynik/torrent/blob/v1.2.34/connection.go)
(requestMetadataPiece and peer extension IDs). No desktop parity claim.

Run python3 -B tests/console_shared.py in WSL (loopback passed).
On Windows run tests/console_magnet.py with build/movian-shared-test.request
as argument before launch. The listener on 192.168.10.115:48645 checked
both handshakes and requests from 192.168.10.238, using extension IDs 7
and 1. E:\ps5-tools\logs\magnet14.out records two 390-byte responses.
Changing seeded.mp4 to edited.mp4 produced SHA-1
261f5f4a1adb4e4acfa938002c02d6f7685023ed. The second response matched
the magnet. File sizes checked in order were 37, 2640741 and 19 bytes.
Under /download0, movian-ps5.log recorded

    1797167777 magnet rejected first, verified 2c78cbda5d3ed7020a73de701b549d792a45db6a shared/a.txt seeded.mp4 z.txt

Full self-check+build passed 14:15:01 local, exit 0. ZIP integrity
and archived eboot checked. SHA-256 values follow.

- Prior eboot 8705cb687d9ec4c58e8a50e783b488a96d704a6add9987181d2b6fd507541325
- Prior ZIP 797861db2942cf2b3c7442d1e4b92c75a12c02085d4a4908065a2fb6f7689f93
- Tested eboot ed01470365b094318676642377fab01551fa4f8ed969e8a4c1961842e30d2cf3
- Tested ZIP d879bbef39011fef4cbd9e84144a8f105d4524aa082b80028e2eccbeffd78340

Both eboot jobs reported refusal (0). Installed size 8439639 and CRC32
2859182637 matched. Independent download to logs\cycle14-readback
matched the tested SHA-256. Request job done (6 bytes, CRC32 178315405).
Both launches returned HTTP 502. Focus confirmed PID 122 app 40983,
syslog createApp PPSA99456 and <122> EXEC /app0/eboot.bin. CLI klog
inconclusive. DNS ntoa=0, access disabled, STPP bind still 13.
Removed request, verified absence and stopped title. PID 123 app 49175
restarted at 1797167816 without the probe.
Remote Play repeatedly reported in_use after cooldown. rp_frame returned
404 no_session. No screenshot or visual confirmation was available.

## 2026-12-13 - HTTP-fetched plugin metainfo passed on PPSA99456

SPEC section 2, test/native-playback from ecc5a5f. app/src/ui.cpp
runs the optional movian-fetch-test:open route from a separate ZIP.
The API v2 plugin fetches binary metainfo via movian/http and base64
encodes response.bytes for the existing inline redirect. This covers
direct route execution. Controller navigation and direct HTTP torrent
URI handling remain unverified. Next test controlled magnet resolution.

Run python3 -B tests/console_shared.py (loopback passed), then
python3 -B tests/console_inline.py --fetch. Upload build/movian-fetch-test.zip
alongside eboot.bin. On Windows run tests/console_metainfo.py with
build/movian-shared-test.request as its argument before launching.
Full self-check+build passed at 14:10:04 local, exit 0. ZIP integrity
passed and archived eboot matched. SHA-256 values follow.

- Prior eboot 722c7a85d0332ea33249b96b553f36bdc4a46e7c164d3caddd98ee3f7973db23
- Prior ZIP 12bff076550d138043edc4e5cbd5e50bd89c88049b9d6eca23c317f859b4ba04
- Tested eboot 8705cb687d9ec4c58e8a50e783b488a96d704a6add9987181d2b6fd507541325
- Tested ZIP fa3642ca2c811a4d767c8a06e42aa9fdec5e5d6979a988f61332ec5e8c83b9f6
- Plugin ZIP d209e78f78832ce4a8de01848a79837cceb27a84edbbda2316d3897c8131a726

Both jobs done. Remote sizes and CRC32 matched for eboot (8434887,
1334478191) and plugin (828, 1451060064). CLI klog inconclusive.
Syslog showed createApp PPSA99456 and EXEC /app0/eboot.bin, PID 120,
app ID 24599. DNS ntoa=0, access disabled. Server saw one GET
/shared.torrent from 192.168.10.238 at 14:10:49. Under /download0,
plugin-http.log and movian-ps5.log recorded

    v52 movian-fetch-test HTTP status=200 rc=0 bytes=442 ms=3
    1797167451 movian-fetch-test plugin route imported 3 rows, shared/seeded.mp4

plugins-v23/movian-fetch-test.torrent was absent before launch, then
mtime 1797167451. Reconstructed via helper xxd and checked with
python3 -B tests/console_inline.py build/fetch-120.torrent. All 442 bytes
matched, including info SHA-1 2c78cbda5d3ed7020a73de701b549d792a45db6a.
Remote Play 43 frame 0.4 was black at 148 ms. UI appearance unverified.
Stopped stream, removed plugin ZIP and confirmed absence. Cache remains.
Both launches and intervening stop returned HTTP 502. Focus confirmed
exit between runs and PID 121 restarted without the probe at 1797167498.

## 2026-12-13 - Inline plugin metainfo passed on PPSA99456

SPEC section 2, test/native-playback from 711dc8c. In app/src/ui.cpp
the optional /app0/movian-inline-test.zip runs the API v2 plugin route
movian-inline-test:open without installing the plugin. The existing
host.js handles its torrent:browse:data:application/x-bittorrent;base64,
redirect. The probe checks the torrent-file item and opens the cached list.
This tests route execution directly, without controller navigation.
Next test fetched plugin metainfo separately.

Ran python3 -B tests/console_shared.py (loopback peer passed), then
python3 -B tests/console_inline.py to generate the separate ZIP.
Full self-check+build exit 0 at 14:05:51 local. ZIP integrity and
archived eboot checked. SHA-256 values for this cycle follow.

- Prior eboot 0d36eb6e71837e1fad550b7e4313e7159028268129bd4e68c3e340e2b0aed447
- Prior ZIP 928eecd8b97eaa88b578b3a25d56d5fcbf4ba8737bd3a9adb34ec6817a019884
- Tested eboot 722c7a85d0332ea33249b96b553f36bdc4a46e7c164d3caddd98ee3f7973db23
- Tested ZIP 953d3b212b8faf0cd7c6ce9e688a0939ec34798b7f0e5b69523232aaf163e2ba
- Plugin ZIP b78d732c9f28d6f2b221a0366a67007062e7c8fbce049002ccc498a4c2be2b17

Both jobs done. Remote sizes and CRC32 matched for eboot (8434823,
3243928728) and plugin (1197, 267498565). Empty CLI klog. Syslog showed
createApp PPSA99456 and EXEC /app0/eboot.bin PID 118, focus 8215.
DNS ntoa=0, access disabled. In /download0/movian-ps5.log the entry was

    1797167189 inline plugin route imported 3 rows, shared/seeded.mp4

Cache absent before launch, mtime 1797167189 after. Reconstructed
/download0/plugins-v23/movian-inline-test.torrent from helper xxd.
python3 -B tests/console_inline.py build/inline-118.torrent matched
all 442 bytes and info SHA-1 2c78cbda5d3ed7020a73de701b549d792a45db6a.
Remote Play 42 frame 0.11 was black at 124 ms, UI appearance unverified.
Stopped stream and removed the separate ZIP. Helper refused sandbox
deletion so the 442-byte cache remains. Despite a launch HTTP 502,
PID 119 started at 1797167239 without the probe, focus 16407.

## 2026-12-13 - Local torrent:video: playback passed on PPSA99456

SPEC section 2, test/native-playback from 2eb78b2. In app/src/ui.cpp
torrent:video: selects the largest nonempty video by player extension
and uses the same local/cache/tracker action as Cross. Phase 3 supplies
the selection rule. M7 7.0.273 strings establish the scheme only. This
test covered one video among text files, directly through the URI handler.
Multiple videos, /download0 and plugin dispatch remain unverified.
Next check plugin-delivered inline metainfo against a known info hash.

Host peer check python3 -B tests/console_shared.py passed for info hash
2c78cbda5d3ed7020a73de701b549d792a45db6a. Upload the generated
build/movian-shared-test.request separately as movian-video-test.torrent
and start the existing tests/console_http_tracker.c MOVIAN_SHARED peer.
Same MatriX.151 server/go.mod and tsynik/torrent v1.2.34
[references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Full self-check+build passed at 14:01:21 local, exit 0. ZIP integrity
passed and archived and staged binaries matched the built eboot. SHA-256 follows.

- Prior eboot d163d5e8c909334248b284f1082d7fc699f3e28d26701c92594fc499b4be043e
- Prior ZIP 5a049cf4daf4e394e621e16c727568fdf419a604b2df2746f399e96e1fb448b5
- Tested eboot 0d36eb6e71837e1fad550b7e4313e7159028268129bd4e68c3e340e2b0aed447
- Tested ZIP f0c27cbaabe46a62c85b96868b72bee8a117f87b6493d31b9cd66ae9b9e41ca0
- Peer b35816f434535fb9ae0e5ce2e987cff11ba18cd9978994cb4957afd9c2a12202

Both upload jobs done. Console length and CRC32 matched for eboot
(8433975, 3455775930) and descriptor (442, 1215869284). CLI klog empty.
Syslog confirmed createApp PPSA99456 and EXEC /app0/eboot.bin for PID 116
(focus 57367). At 1797166925 torrent:video:/app0/movian-video-test.torrent
started shared/seeded.mp4 row 2 of 3. Tracker HTTP 200, one peer, RAM
2654208 bytes, DNS ntoa=0, access disabled. TCP bind error 13 left
diagnostics on file. The existing diagnostic seek also ran.

    4352503 [peer] verified pieces=1 bytes=262107
    4352640 [decoder] first hardware frame codec=hevc a=1920 b=1080 frames=1
    4353221 [peer] verified pieces=11 bytes=2640741
    4353626 [decoder] torrent picture after seek codec=hevc a=3 b=0 frames=32
    4357886 [decoder] hardware drain codec=hevc a=-541478725 b=0 frames=211
    4358889 [audio] drain submitted=250495 nonzero=250436 dropped=38273 result=0

Remote Play session 41 frame 0.8 was black at 134 ms age. Picture and
audible quality unverified. Stopped the stream, removed only the test
descriptor, confirmed absence and relaunched without the probe at
1797166961 (PID 117, focus 23). E:\ps5-tools\logs\torrent-video-c11
holds build log, binary, descriptor, peer, app and decoder logs, DNS,
frame.png, meta, launch lines and control.txt.

## 2026-12-13 - torrent:browse: file list passed on PPSA99456

SPEC section 2, test/native-playback from 0a0c8f0. In app/src/ui.cpp the
local URI handler accepts the browse prefix before applying the existing
descriptor path checks. The separate startup fixture exercised that handler
directly with `torrent:browse:/app0/movian-browse-test.torrent`. M7 7.0.273
strings confirm the scheme only. Plugin invocation and /download0 remain
untested here. Next test the `torrent:video:` action separately.

Host peer check `python3 -B tests/console_shared.py` passed with info hash
2c78cbda5d3ed7020a73de701b549d792a45db6a. Use build/movian-shared-test.request
as the separately uploaded browse fixture. Same MatriX.151 server/go.mod
and tsynik/torrent v1.2.34 [references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Full self-check+build passed at 13:57:04 local, exit 0. ZIP integrity passed
and archived and staged binaries matched the built eboot. SHA-256 values follow.

- Prior eboot 03a7ea0fb1c7ac450a2af25d0caf2c47d4f895c4b8e424bbcef4d7bf331c6e08
- Prior ZIP 16b0ec78a6a9411c1026317259d97744468bffb40cb3fbd5d89e68830978ab15
- Tested eboot d163d5e8c909334248b284f1082d7fc699f3e28d26701c92594fc499b4be043e
- Tested ZIP b233cbc91320a2402646fb048d4cfa9d13b28cbf3facbfc3ce2d1dbdf23079ff

Both upload jobs finished with readback. Console lengths and CRC32 matched
the eboot (8433063 bytes, 1021965197) and fixture (442 bytes, 1215869284).
Stop and launch calls returned 502. Process checks confirmed both exits.
CLI klog lacked launch lines. Syslog confirmed createApp PPSA99456 and
EXEC /app0/eboot.bin for PID 113 (focus 40983) and PID 114 (focus 49175).

At 1797166665 movian-ps5.log reported `torrent:browse: list matched 3 rows, selected=1`.
The probe checked the descriptor path, BitTorrent view, shared title and ordered
shared/a.txt (37), shared/seeded.mp4 (2640741), shared/z.txt (19).
Down, Down, Down, Up selected 2, 3, 1, 3 with matching sizes at 1797166679-80.
Remote Play session 40 frame 0.3 was black at 155 ms age. Visible highlight
remains unverified. DNS ntoa=0, access disabled, existing STPP bind error 13.
Stopped the stream, removed only the browse fixture, verified absence and
confirmed normal startup without the probe at 1797166706.
Evidence under E:\ps5-tools\logs\torrent-browse-c10 includes build log,
binary, fixture, selection.txt, dns.txt, launch-lines.txt, frame.png,
meta.txt and control.txt.

## 2026-12-13 - Plain torrent URI list on PPSA99456

SPEC section 2, test/native-playback from e5f3928. app/src/ui.cpp now routes
plain torrent: plugin links to local .torrent descriptors under /app0 or
/download0. The opt-in probe calls the same handler directly with
`torrent:/app0/movian-uri-test.torrent`. Only this URI was exercised.
M7 7.0.273 strings establish the scheme only. Same MatriX.151 server/go.mod
and tsynik/torrent v1.2.34 [fixture references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Run `python3 -B tests/console_shared.py` (peer check passed, info hash
2c78cbda5d3ed7020a73de701b549d792a45db6a) and upload
build/movian-shared-test.request separately under the probe filename.

Full self-check+build passed 13:53:11 local, exit 0. ZIP integrity and
archived/staged eboot equality passed. SHA-256 values follow.

- Prior eboot 78d8c7f9b172a5714b9071d14939eae9633d020ce1e0c94b8d0b81247aa806c5
- Prior ZIP 51718f06546b14c54da6de9d561d26e3395cdc273fb59120a1f4a794ca4bbb52
- Tested eboot 03a7ea0fb1c7ac450a2af25d0caf2c47d4f895c4b8e424bbcef4d7bf331c6e08
- Tested ZIP f8b289b39beeeeb5d13a4da018a83f0e3452a944f8ad1f637d51a29618021c2f

Both uploads completed with readback. Console CRC32 matched for eboot
(8432807 bytes, 3946667936) and descriptor (442 bytes, 1215869284).
Launch returned 502. Focus app 24599 and PID 111 confirmed launch.
CLI klog lacked launch lines. Syslog showed createApp PPSA99456 and
<111> EXEC /app0/eboot.bin. DNS ntoa=0, access disabled.

At 1797166424 movian-ps5.log reported `torrent: list matched 3 rows, selected=1`
after checking the descriptor path, BitTorrent view, shared title and ordered
shared/a.txt (37), shared/seeded.mp4 (2640741), shared/z.txt (19).
Down, Down, Down, Up selected 2, 3, 1, 3 with matching sizes at 1797166437-39.
Remote Play session 39 frame 0.7 was black at 148 ms age. Visible highlight,
plugin invocation and /download0 remain unverified. Stopped the stream,
confirmed process exit after stop 502, removed only the fixture and verified
its absence. Normal relaunch PID 112, focus 32791 at 1797166471 had no probe.
Existing STPP bind error 13 unchanged.

Evidence in E:\ps5-tools\logs\torrent-uri-c9 includes binary, fixture, build log,
log.txt, dns.txt, syslog.txt, frame.png, meta.txt and control.txt.
Next test `torrent:browse:` separately.

## Remote Play black screen during playback

PS5 blocks Remote Play video output for media-player scenes, so a black Remote Play screen during playback is expected and is not a Movian video-rendering bug. Verify video and audio playback with on-console logs, decoder/renderer stats (hardware frames, PCM frames, drops) or an HDMI capture card with HDCP disabled, rather than treating a black Remote Play frame as a failure.

## 2026-12-13 - Local torrent list and controller selection passed on PPSA99456

SPEC section 2, local .torrent variant, test/native-playback from 3a48a06.
Run `python3 -B tests/console_shared.py` and supply build/movian-shared-test.request
separately as /app0/movian-list-test.torrent. The host peer check passed with
info hash 2c78cbda5d3ed7020a73de701b549d792a45db6a. This uses the existing
[MatriX.151 server/go.mod and tsynik/torrent v1.2.34 fixture references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
No peer is needed on PS5. The opt-in app/src/ui.cpp check opens the local
path through play_path and checks the BitTorrent view, title, initial row,
ordered paths and sizes before any input.

Full self-check+build passed at 13:49:09 local, exit 0. ZIP integrity and
staged and archived eboot equality passed. SHA-256 values follow.

- Prior eboot 768cbab7b825d0a9487897aeb40c5f11b3a386f7c1842894d7b0356f9413b82c
- Prior ZIP 5cab2a3a856fee8d92bc260bdc6ed65c68a3f0237b779f4a73d916c266b84b78
- Tested eboot 78d8c7f9b172a5714b9071d14939eae9633d020ce1e0c94b8d0b81247aa806c5
- Tested ZIP 5706a3cd1b8db52efa7eb8b9513a772cdfd196da73bef79b9b54f65538493678

Both stops returned 502 but processes_list confirmed exit each time.
After ava1_refused_0 with matching CRC, retry b827a4af-6cb4-47b1-8568-964cb0e099a7
completed with readback (8432151 bytes, CRC32 2645184390). Descriptor
4df778d3-d8a9-4de9-a0f8-01bdf16924ec completed (442 bytes, CRC32 1215869284).
Focus PID 109 app 8215. CLI klog lacked launch lines. Syslog confirmed
createApp PPSA99456 and PID 109 EXEC /app0/eboot.bin.

At 1797166190 movian-ps5.log reported `local torrent list matched 3 rows, selected=1`.
Under shared/ the rows were a.txt (37), seeded.mp4 (2640741), z.txt (19).
Remote Play Down, Down, Down, Up, Up produced rows 2, 3, 1, 3, 2 with
matching byte counts at 1797166201-03. Session 38 frame 0.6 was black
at 147 ms age. Visible highlight and manual file discovery remain unverified.
Stopped stream, removed fixture, verified listing and relaunched PID 110
app 16407. No list probe after 1797166226 startup. DNS ntoa=0, access
disabled, existing STPP bind error 13 unchanged.

Evidence in E:\ps5-tools\logs\local-torrent-c8 includes eboot.bin, descriptor,
movian-build.log, log.txt, dns.txt, klog.txt, syslog.txt, frame.png, meta.txt
and control.txt. Next test the plain `torrent:` URI separately.

## 2026-12-13 - HTTPS remote size and seek on PPSA99456

SPEC section 3, test/native-playback from cae8b66. Run
`tests/console_http_range.py --append-free hevc-test.mp4 server.pem server.key`
with the packaged clip and a certificate for IP SAN 192.168.10.115.
The server appends an empty MP4 free box in memory. Supply the public CA
as /app0/movian-range-ca.pem and exactly `HTTPS+8` plus LF as
/app0/movian-range-test.request. In app/src/screen.cpp this marker adds
a required eight-byte comparison beyond local EOF before hardware seek.
The existing HTTP and HTTPS markers skip this additional check.

Full self-check+build passed at 13:43:49 local, exit 0. ZIP integrity and
eboot equality passed. SHA-256 for build/app/PPSA99456/eboot.bin and ZIP

- Prior eboot c85e5e7b2157f71aa631fae6d39be1211b17f2249366c4190703af5386227b8c
- Prior ZIP e63356bfe5d751c71648bff4009a8bcdddf163edb3d32d25bd3662344c837ec3
- Tested eboot 768cbab7b825d0a9487897aeb40c5f11b3a386f7c1842894d7b0356f9413b82c
- Tested ZIP 96762aec9fea337e5831ebaf0593124872ae21f9edad75331849eb08705f84a8

First upload reported ava1_refused_0 despite matching CRC. Retry
c9f5492d-efa0-4321-8ab4-4cac71351338 completed with readback, 8431431
bytes and console CRC32 2834516485. Focus PID 107 app 57367. CLI klog
lacked launch lines. Syslog confirmed createApp PPSA99456 and PID 107 EXEC.
Remote Play session 37 frame 0.3 was black at 150 ms age. Stream stopped.

All 45 HTTPS requests returned 206. Three 4096-byte slices matched.
The probe logged local=2640741 remote=2640749 free_match=1. Requests
4 and 6 both fetched 2640741-2640748, first for comparison and again
through AVIO. Local and HTTPS hardware seeks each decoded 167 frames
at 1920x1080 and returned hash 04e71679 at 3000000 us. Removed marker
and CA, verified listing and relaunched PID 108 app 23. Control logged
ntoa=0 with access disabled and no range, tail or seek entries.

Evidence in E:\ps5-tools\logs\size-tls-c7 includes eboot.bin, movian-build.log,
server.log, movian-dns.txt, hevc-test-decode.log, movian-ps5.log, launch.txt,
klog.txt, frame.png and control.txt. UI URL playback, audio and HDMI remain
unverified by this probe. Next check the outstanding native torrent tests.

## 2026-12-13 - HTTP remote size discovery on PPSA99456

SPEC section 3, test/native-playback from 07bf3f4. app/src/plugin_http.cpp
and plugin_http.hpp parse a single matching Content-Range with a bounded
64-bit total. app/src/screen.cpp feeds that first total to AVIO and checks
subsequent responses against it. The opt-in probe still uses the local clip
for byte and frame comparisons. tests/plugin_http_native.cpp covers 5 GB,
overflow, unknown size, duplicate fields, invalid totals and wrong offsets.

Full self-check+build passed at 13:38:27 local, exit 0. ZIP integrity passed.
SHA-256 values for build/app/PPSA99456/eboot.bin and its folder ZIP follow.

- Prior eboot 4a8031759a52bbd845473b91929a817db21cfec5c35986d4f8e29792b8c5e25b
- Prior ZIP 1e24e02271c862fbfc8f08d1ddf6ea5530d411b1eb26fca583915c3a6d954170
- Tested eboot c85e5e7b2157f71aa631fae6d39be1211b17f2249366c4190703af5386227b8c
- Tested ZIP 00bc8ed2fbfc27422816eb18b1620c3fd477dccff2ce771df4d74f163f90a09d

Append an empty MP4 free box (hex 0000000866726565) to a PC copy of
assets/hevc-test.mp4. Serve that copy via tests/console_http_range.py on
192.168.10.115 and supply PPSA99456 plus LF as /app0/movian-range-test.request.
First upload reported ava1_refused_0 despite matching CRC. Retry
a662d2b8-35af-45e6-8906-64d31fbc8c4d completed with readback, 8431031
bytes and console CRC32 4067706633. Focus PID 105 app 40983. CLI klog
lacked launch lines. Syslog confirmed createApp PPSA99456 and PID 105 EXEC.
Remote Play session 36 frame 0.6 was black at 143 ms age. Stream stopped.

All 44 HTTP requests returned 206. All three 4096-byte comparisons matched
and reported 2640749 bytes. AVIO fetched 2640741-2640748 beyond local EOF.
Local and HTTP each decoded 167 hardware frames at 1920x1080 and produced
hash 04e71679 at 3000000 us. Removed the marker and verified the listing.
Control launch PID 106 app 49175 logged ntoa=0, access disabled, no probe.

Evidence in E:\ps5-tools\logs\size-c6 includes movian-build.log, eboot.bin,
remote.mp4, server.log, movian-dns.txt, hevc-test-decode.log, launch.txt,
klog.txt, frame.png and control.txt. Next repeat unequal sizes over HTTPS.
UI URL playback, audio and HDMI remain unverified here.

## 2026-12-13 - HTTPS seek matched local HEVC pixels on PPSA99456

SPEC section 3, [M7 progressive Range](M7_CAPABILITIES.md), test/native-playback
from 294b556. Run tests/console_http_range.py on 192.168.10.115 with the
packaged hevc-test.mp4, server PEM and key as positional arguments. Use
the controlled retracker certificate recipe below with IP SAN 192.168.10.115.
Supply the public CA as /app0/movian-range-ca.pem and exactly `HTTPS\n`
(six bytes, LF) as /app0/movian-range-test.request. Keep keys on the PC.
screen.cpp retains the old HTTP marker. plugin_http.cpp loads the range
CA only for a bodyless GET with a single Range header at the exact HTTPS
fixture URL in plugin_http.hpp. TLS options unchanged.

Full self-check+build passed at 13:34:04 local, exit 0, including
tests/plugin_http_native.cpp missing CA cleanup and URL suffix isolation.
ZIP integrity passed. SHA-256 values follow.

- Prior eboot d0343d5905937d8c8203323708e5bc9305671d8ddfc58cfaa6b9f4186f56832c
- Prior ZIP a29bfd8ffe5412594dca1d314fbd377f64f64ca0ff294ea8edc25761166b43ac
- Tested eboot 4a8031759a52bbd845473b91929a817db21cfec5c35986d4f8e29792b8c5e25b
- Tested ZIP 6c845eb1019d40c5f0aef4fcf7b4bd13c867dcedc41c975da0d3056f280fe74e

Stop returned 502 but PID 102 exited. Upload 11cd08e3-d2ff-4bfe-991d-54b47efd4fd6
completed, 8430679 bytes and CRC32 702733846 matched on console. Both
launches returned 502. Focus confirmed PID 103 app 24599 for the test.
CLI klog lacked launch lines. Syslog showed createApp PPSA99456 and
PID 103 EXEC /app0/eboot.bin. Remote Play session 35 frame 0.4 was
black at 149 ms age. Stream stopped.

All 43 HTTPS GETs returned 206. The first three matched the packaged
4096-byte slices and Content-Range at offsets 0, 2097152 and 65536.
AVIO requested 1146880-1212415 then 10641-76176. Hardware seek returned
0. Local and HTTPS each decoded 167 frames at 1920x1080 and published
hash=04e71679 at pts_us=3000000. Removed marker and CA, verified listing,
then confirmed PID 104 app 32791 had no probe entries. DNS ntoa=0,
access disabled, direct STPP bind errno 13.

Evidence in E:\ps5-tools\logs\https-seek-c5 includes movian-build.log,
eboot.bin, seek.txt, movian-dns.txt, hevc-test-decode.log, launch.txt,
klog.txt, frame.png and control.txt. Next verify remote size discovery
without assuming local length. UI URL playback, audio and HDMI remain
unverified by this probe.

## 2026-12-13 - HTTP AVIO seek matched local HEVC pixels on PPSA99456

SPEC section 3, HTTP progressive range reads, test/native-playback from
254e7c3. Run tests/console_http_range.py on 192.168.10.115 with the
packaged assets/hevc-test.mp4 as its argument and supply the separate
10-byte /app0/movian-range-test.request described below. After the three
byte checks, app/src/screen.cpp opens the local clip and then the HTTP
fixture through avdec and network RangeSource. Each run advances to
2.5 s, seeks to 3 s and hashes the published picture using the same
32-bit multiply/XOR recurrence over all pixel words. This synchronous
test uses the local clip length, no audio sink and no UI URL entry.

Full self-check+build passed at 13:29:02 local, exit 0. ZIP integrity passed.

- Prior eboot SHA-256 e2613dc387ef3c3ab7d3e9a2261c28f02f8d6e206fc824b5674f0840b0c27b26
- Prior ZIP SHA-256 06edab679eb3fd2e20cee38ff62140560d998aa389db0233c83c19476d1c0573
- Tested eboot SHA-256 d0343d5905937d8c8203323708e5bc9305671d8ddfc58cfaa6b9f4186f56832c
- Tested ZIP SHA-256 a92bd6bf1a9f8a01828d382c00e46bcdb52c53488ffa3782ca2092423a9a9dc9

Initial HTTP run hit 416 and stopped at 0.4 s. Capping each GET at
64 KiB fixed it. Shorter runs reused buffered bytes. With 32 KiB AVIO
and 2.5 s of prior playback, seek.txt shows 40 player GETs after the
three checks, all 206. Bytes 1146880-1212415 were followed by
10641-76176. Host ffprobe found the sole keyframe at byte 10641,
PTS 0. Both 1920x1080 HEVC hardware runs reported 167 frames,
pts_us=3000000 and hash=04e71679. HTTP input seek returned 0.

PID 100 exited before upload 718566da-3079-413b-b535-8137cf671b49
completed. Local and remote eboot measured 8429991 bytes, CRC32
1152262640. Launch returned 502 but PID 101 focused as app 8215.
CLI klog was empty. Syslog showed createApp PPSA99456 and PID 101
EXEC /app0/eboot.bin. Remote Play session 34 frame 0.75 was black
at 136 ms age. Stream stopped. After marker deletion, directory listing
confirmed absence and PID 102 focused as app 16407 with no probe entries.
DNS ntoa=0, access disabled. Direct STPP bind still reported errno 13.

Evidence in E:\ps5-tools\logs\http-seek-c4 includes movian-build.log,
eboot.bin, seek.txt, movian-dns.txt, hevc-test-decode.log, launch.txt,
klog.txt, frame.png and control.txt. Next repeat with HTTPS. General URL
playback, remote size discovery and HDMI output remain unverified here.

## 2026-12-13 - Native HTTP range reads passed on PPSA99456

SPEC section 3, HTTP transport portion of progressive reads, branch
test/native-playback from ae569e0. Run tests/console_http_range.py with
the built assets/hevc-test.mp4 path on 192.168.10.115. Supply exactly
`PPSA99456\n` (LF) in /app0/movian-range-test.request separately.
After first flip, app/src/screen.cpp compares three native GETs against
the bundled file, including the fixture's exact Content-Range header.
This synchronous probe runs only with the marker.

Full self-check+build passed at 13:18:24 local, exit 0. ZIP integrity passed.

- Prior eboot SHA-256 38aea76e0a3511baf5273e6762b2d5623bcf63403f6c7bf348e885e8666737c7
- Prior ZIP SHA-256 4a6383c86e94a856a072cfdc2d5b7d7db70b70be45ad7cf704f64fb5da50067f
- Tested eboot SHA-256 e2613dc387ef3c3ab7d3e9a2261c28f02f8d6e206fc824b5674f0840b0c27b26
- Tested ZIP SHA-256 6a906abaac81c719fbfa0ca7ad30384e418ec02ce93c1c285648fa40f5302568

Stop returned 502 but PID 95 exited and focus returned to the shell.
Upload b5ec2725-8e91-4147-ae24-9e806404ef81 completed with readback.
Both copies measured 8428135 bytes, CRC32 3482670335. Marker job
876bdf66-79bd-4d4e-aabb-ce83d6924098 reported ava1_refused_0 despite
an exact 10-byte console readback. PID 96 focused as app 32791.
The server logged bytes 0-4095, 2097152-2101247 and 65536-69631
in order. All three movian-dns.txt records showed
`rc=0 status=206 bytes=4096 header=1 match=1`. After marker removal
and restart, PID 97 focused as app 40983 with no range entries.
Both runs showed ntoa=0, access disabled and STPP bind errno 13.

CLI klog was empty. Syslog showed createApp PPSA99456 and EXEC /app0/eboot.bin.
Remote Play session 33 frame 0.6 was black at 108 ms age. Stream stopped.
Evidence in E:\ps5-tools\logs\http-range-c3 includes build.log, eboot.bin,
server.log, probe.txt, control.txt, launch.txt, klog.txt and frame.png.
Next connect ranged reads to player AVIO and compare the frame after a
seek against local playback. HTTPS media reads also remain unverified.

## 2026-12-13 - STPP numeric endpoints passed on PPSA99456

SPEC section 3, test/native-playback from f081cc4. The December 12 test
covered an interior change and invalid writes. tests/stpp_outbound.py
now checks pushes for both valid limits and restores the original in
a finally block. In MOVIAN_STPP_MODE=num, set MOVIAN_STPP_BOUND_ACK to
a fresh path prefix and create .1 and .8 markers after independent
readback of each limit. MOVIAN_STPP_RESTORE releases the interior hold.

Full self-check+build passed at 13:12:58 local (exit 0), Python compilation
and ZIP integrity passed. No title code changed.

- Prior ZIP SHA-256 d51f291a0c63278016a33b0f75e36172845acda3f7b62a2b813de1267a8ee5d9
- Tested ZIP SHA-256 aef079d44c9b09f351410893cc983a36b45ecac489b61fd83ce8c911088c8aee
- Prior and tested eboot SHA-256 38aea76e0a3511baf5273e6762b2d5623bcf63403f6c7bf348e885e8666737c7

Stopped PID 93 and confirmed exit. Upload 9e54548f-b5fc-4dd8-bde5-23e0a236addd
completed with readback. Console and local CRC32 4174958905 matched
for 8427143 bytes. Both launch replies were HTTP 502. CLI klog missed
the launch lines. Syslog confirmed createApp PPSA99456 and EXEC /app0/eboot.bin
for PIDs 94 and 95, focused app IDs 16407 and 24599 respectively.

PID 94 logged ntoa=0, access disabled, bind errno 13 and outbound
192.168.10.115:42111 at settings:bittorrent. STPP pushed connection counts
4 -> 1 -> 8 -> 7 -> 4. Invalid indices -1, 8 and 2147483647 left 7 intact.
FTP reads at 1, 8 and 7 matched the entire original settings.txt with
only torrent_connections replaced. Client exited 0. The restored file
matched the original byte for byte and again after restarting as PID 95.
No request remained and the new DNS log had no outbound entry.

Remote Play session 32 frame 0.3 was black at 148 ms age. Visual confirmation
remains open. Stream stopped. E:\ps5-tools\logs\stpp-num-bounds contains
build.log, eboot.bin, verify.py, client.log, verification.log, restart.log,
launch.txt, klog.txt and frame.png. Next check SPEC section 3
discovered server selection and connection field prefill against WSL.

## 2026-12-13 - STPP independent boolean pushes passed on PPSA99456

SPEC section 3, test/native-playback from 3400ba6. Following the
[M7 settings observation](REMOTE_CONTROL_STPP.md), app/src/ui.cpp and
app/src/stpp.{cpp,hpp} support a second session to the same endpoint
only when the one-shot bridge request ends with an extra dual line
(LF terminated). The default remains one connection. tests/stpp_server.cpp
checks that the observer survives writer disconnect. Full self-check+build
passed at 13:08:46 local, exit 0. ZIP integrity passed.

- Prior ZIP SHA-256 bb42d0c54a759e32f71b9c457c4635ef3b1fbb5b9179402f7a5029c704650208
- Tested ZIP SHA-256 a71096d9040cb8687b139b5d0d9c31e00408e250623c8eef44509cfc1eee4711
- Prior and tested eboot SHA-256 38aea76e0a3511baf5273e6762b2d5623bcf63403f6c7bf348e885e8666737c7

Title already stopped. Upload df84f55d-fda6-40df-a33f-ca33c7a3d496
completed with readback, size 8427143 and CRC32 4174958905 matched.
Both launches returned HTTP 502. Klog recorded PID 92 EXEC /app0/eboot.bin,
focus 23. DNS ntoa=0, access disabled, listener bind errno 13.
FTP 2121 staged the one-shot request in /download0. movian-dns.txt
recorded two outbound connections to 192.168.10.115:42111 and settings:general.

MOVIAN_STPP_MODE=bool-dual tests/stpp_outbound.py checked matching v3
instance IDs on separate WebSockets. Both subscribed to Show filename
extensions (refs 4 and 21). Only client 1 wrote. Both received 1, 0, 1
without resubscribing. Independent FTP reads of settings.txt matched
the expected file with only show_extensions changed and then the original
SHA-256 after restore and restart. Stopped PID 92 and confirmed exit.
PID 93 had focus 8215, fresh logs, no pending request and no redial
during the five-second observation. Client printed PASS and RELEASE.

Remote Play session 31 frame 0.11 was black at 147 ms age, leaving visual
confirmation open. Stream stopped. E:\ps5-tools\logs\stpp-dual-verified
contains final.log, eboot.bin, klog.txt, dns92.txt, client.log, verify.py,
verification.log, restart.log and frame.png. Next check both numeric
bounds through the shared settings backend.

## 2026-12-13 - STPP individual plugin OpenURL and Back passed on PPSA99456

SPEC section 3, test/native-playback from 7112707. Following the
[M7 navigation observation](REMOTE_CONTROL_STPP.md), app/src/ui_stpp.inc
now publishes a loaded plugin's service URL and route title separately
from the catalog. Nested routes retain the service ID to keep private
item URLs out of page logs. tests/ui_stpp.cpp checked the loaded child,
both Back actions and the local log. scripts/test-ui-stpp.sh and the
08:31:19 local full self-check+build exited 0. ZIP integrity passed.

- Prior eboot SHA-256 c0a96f69177cc91bb6be2d4e406386e9fc38d3eefb362100df6fc641f27f2aae
- Prior ZIP SHA-256 acae325ba0152c934c3ad30797e4d6923f427d26e6017252ddc579a5ad498d8e
- Tested eboot SHA-256 95745831a42ed7435bcb0ac758ff9f7df6b4c1cc750396f7c3537ba69508234c
- Tested ZIP SHA-256 f04bd04bb7309765eb8e8a111f7d98ba1ec9a5901f2bf55df996698b0d2c51d8

Stopped PID 119. Upload 8dcc921d-4c33-4bc1-a8ce-5db7ead82083 completed
with readback. Installed size 8426855 and CRC32 3991500727 matched.
CLI klog was empty. Syslog confirmed createApp PPSA99456 and PID 120
EXEC /app0/eboot.bin, focus 57367. DNS ntoa=0, title access disabled,
listener bind errno 13. FTP 2121 staged the offline API v2 stpp-nav.zip
in /download0/plugins-v23 and the one-shot bridge request in /download0.

MOVIAN_STPP_MODE=plugin tests/stpp_outbound.py accepted the title on
192.168.10.115:42111. It checked installed=1 before OpenURL. The remote
model title and movian-ps5.log both read STPP Navigation. The existing
currentpage/url subscription and movian-dns.txt agreed in order on
page:home, movian:plugins, movian:plugin:stpp-nav, movian:plugins,
page:home. Client exited 0 after release. Session 30 frame 0.4 was
black at 149 ms age, leaving visual confirmation open. Stopped the
stream, byte-checked and removed only the fixture ZIP, verified the
original directory listing and relaunched. PID 121 had focus 23 with
no outbound connection or pending request.

Evidence in E:\ps5-tools\logs\stpp-cycle11 includes the fixture, binary,
host.log, build.log, launch.txt, klog.txt, client.log, both title logs
and frame.png. Next check boolean pushes with an independent subscriber
during a change and restore.

## 2026-12-13 - STPP live page references and selection pushes passed on PPSA99456

SPEC section 3, test/native-playback from a238e02. Added MOVIAN_STPP_MODE=properties
to tests/stpp_outbound.py using the existing title and the page model in
[the M7 observations](REMOTE_CONTROL_STPP.md). Full self-check+build passed
at 08:24:42 local, exit 0. ZIP integrity passed. SHA-256 follows.

- Prior ZIP 0584d92684069003cc6bb12e8075f83d1231dc2d4ec72cd8cc89e51c3c4c3bf6
- Tested ZIP 2c4212f9329c2617ecc204efb2f5a5b0fb00f5c3755428a97d14e63112c8728c
- Prior and tested eboot c0a96f69177cc91bb6be2d4e406386e9fc38d3eefb362100df6fc641f27f2aae

Stopped PID 117. After one refused transfer, upload 031fd14f-eed3-4d96-a285-ef2ca29605da
completed with readback. Size 8426519 and CRC32 4194859521 matched.
CLI klog was empty. Syslog confirmed createApp PPSA99456 and PID 118
EXEC /app0/eboot.bin, focus 40983. DNS ntoa=0, title access disabled,
listener bind errno 13. FTP 2121 supplied the one-shot bridge request
in /download0. The title consumed it and connected to 192.168.10.115:42111.

movian-dns.txt and currentpage/url both reported page:home then
settings:languages. The selected navigators/current/pages export (1)
resolved to the same URL. Its model/nodes exported Language (2) and
Time format (3) by metadata/title. Subscription 4 initially selected 2.
Down pushed 3 and Up pushed 2 on that same subscription without polling,
resubscribing or activating a setting. Client exited 0 after release.

Evidence in E:\ps5-tools\logs\stpp-cycle10 includes client.log, dns118.txt,
launch.txt, klog.txt, eboot.bin and frame.png. After MCP 429 the HTTP
Remote Play frame (session 29, 0.7, age 153 ms) was black. Screen output
remains unverified. Stopped the stream. Despite launch HTTP 502, control
PID 119 had focus 49175 and fresh logs with no outbound connection.
Next verify OpenURL and Back for an individual plugin against the local
page log. The earlier navigation test opened the plugin catalog.

## 2026-12-13 - STPP v3 identity across live bridge reconnects passed on PPSA99456

SPEC section 3, test/native-playback from b6d066e. The [file test](PORT_LOG.md#2026-12-12--stpp-v3-handshakes)
used an isolated server. This run used the title's live property server.
app/src/stpp.cpp keeps its instance ID when redialing the same paired
endpoint. tests/stpp_server.cpp checks modern to native reconnect and
a different ID after an explicit stop. Full self-check+build passed at
08:19:07 local, exit 0. ZIP integrity passed. SHA-256 follows.

- Prior eboot b136c638614a4f9f48cd97e42bc77a697db6f5f1c7306de3b4cdb5d838dda5ed
- Prior ZIP 2e3329c7d5d9494f0f3f7d3d805635027be6606c1c903497d2324b54d95cd9b4
- Tested eboot c0a96f69177cc91bb6be2d4e406386e9fc38d3eefb362100df6fc641f27f2aae
- Tested ZIP 84b3b1111466969373306f4da3f7d333521a10c7f40bbd263ffd05ced4b054a9

Stopped PID 115. Upload cbad2c5f-6d0e-4953-a9d7-6d1186b56dbc completed,
8426519 bytes and CRC32 4194859521 matched. CLI klog empty. Syslog showed
createApp PPSA99456 and PID 116 EXEC /app0/eboot.bin, focus 24599.
Helper upload refused the sandbox request path. FTP 2121 supplied the
one-shot movian-stpp-bridge.request in /download0. It was consumed.
movian-dns.txt logged outbound connected=1 to 192.168.10.115:42111.

The first viewer timed out without its skin resources. Used the unmodified
[WSL M7 7.0.273 binary](STPP_V60_NATIVE.md) with matching SHA-256 under
build/stpp4/m7, its usr/share/showtime mapped by proot and a disposable
profile. After a busy relay port, ran tests/console_stpp.py --relay-port
43441 --viewer 42000 with the Windows relay forwarding two sequential
title sockets to WSL loopback. M7 sent an unmasked hello then a 26-byte
subscription. The modern websocket-client sent a masked hello. Both
received v3 with the same nonzero instance ID. SHA-256 of that ID was
51c550ba66999cf3f689de86b36048c88446e8383f4e1d3afdaaf4e64e177523.

Evidence in E:\ps5-tools\logs\stpp-cycle9 (relay.py, relay.log, client.log,
dns116.txt, klog.txt, eboot.bin) and build/stpp4/cycle9/viewer2.log.
Remote Play frame 0.4 was black at 146 ms. Stopped the stream and viewer.
Control PID 117, focus 32791, logged ntoa=0, title access disabled and
no outbound connection. Direct listener still failed with bind errno 13.
The fixture ended after hello without forwarding subscriptions. Next
resolve exported page children and verify a pushed change without polling.

## 2026-12-13 - Controlled STPP discovery and selection passed on PPSA99456

SPEC section 3, test/native-playback from 05967dc. app/src/stpp.{hpp,cpp}
and ui.cpp implement a five-second nonblocking scan for the first enabled
v3 peer. Based on [M7 7.0.273 captures](REMOTE_CONTROL_STPP.md#discovery-and-transport)
and [receiver analysis](STPP_ARTIFACT_FINDINGS.md#discovery). Local network
Triangle sends an 88-byte request to 239.255.255.250 UDP 42000. Cross selects
the sender IPv4 address with the advertised big-endian HTTP port. Selection
is in memory only. Non-ASCII name bytes display as question marks.

Full self-check+build passed at 08:12:28 local, exit 0. tests/stpp_server.cpp
checks URL assembly, a full 32-byte name and rejection of short/long packets,
bad magic/version, self ID, disabled service and port zero. ZIP integrity
passed. SHA-256 follows.

- Prior eboot a55652df84424c636be6c5c0b6275bfc5f547cbcba6193db3d745a0d88903a52
- Prior ZIP 66d78d21af862f756683c10b1a017a70493b084b62143cfa3724032d5959f92f
- Tested eboot b136c638614a4f9f48cd97e42bc77a697db6f5f1c7306de3b4cdb5d838dda5ed
- Tested ZIP 18ac41c5d14d4a57eba4173532640d32a92842acb476321d25bb6e006dc38869

Stopped PID 114. First upload reported refusal despite matching checksum.
Retry 4fd9866b-dfdd-4995-abb6-8af90f068b57 completed, 8426167 bytes,
CRC32 1707814393 matched. CLI klog was empty. Syslog recorded createApp
PPSA99456 and PID 115 EXEC /app0/eboot.bin, focus 16407. DNS ntoa=0,
title access disabled, direct STPP listener bind still errno 13.

Remote Play session 27 sent Right, Cross, Triangle, then Cross. The Windows
fixture received an 88-byte v3 request from UDP 62504 with flags 1 and
sent an 88-byte unicast reply from UDP 42000 with flags 2, name Cycle Eight
and port bytes AD A8. Repeated Triangle after the peer exited. Excerpts
from /mnt/sandbox/PPSA99456_000/download0/movian-ps5.log follow.

    1797145985 movian-ps5 playlist start
    1797146017 STPP discovery sent
    1797146017 STPP discovery received 88 bytes v3
    1797146025 STPP Local network selected port=44456
    1797146035 STPP discovery sent
    1797146040 No Movian peer found. Triangle to retry

E:\ps5-tools\logs\discovery-cycle8 holds the binary, peer.ps1, peer.txt
and CLI logs. Frame 0.17 was black at 146 ms old. UI appearance and live
IP text remain visually unverified. Sent Circle and stopped the stream.
Next test the native WSL and modern WebSocket v3 clients against the same
server and compare instance identity. Discovery alone opens no TCP session.

## 2026-12-13 - 19.1 GB Matroska hardware playback and two seeks passed on PPSA99456

SPEC section 2, test/native-playback from e10079a. In app/src/paths.hpp
and ui.cpp the optional /app0/movian-feature-test.request is a copy of the
supplied single-file torrent (47050 bytes, CRC32 739773222, media length
19100857385). torrent_peer.cpp pins the whole descriptor before discovery.
With progressive playback on and remote diagnostics off, the fixture uses
RAM and TCP/UDP trackers for this job and captures file diagnostics for up
to 180 seconds. Remove the request before normal startup. avdec.cpp reports
the first new PCM conversion after each successful torrent seek.
See [TorrServer MatriX.151 and peer reference](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Both full self-check+build runs exited 0 (08:03:51 and 08:06:10 local).
ZIP integrity passed with no packaged request. SHA-256 follows.

- Prior eboot ed2c2b2df3fdc15df44c78dec0501ae8f61308eebf4a4b05559da95868e1805a
- Prior ZIP 26ad3a28e9284742aa390e5b79bfaf37e3001669868cf1550354cf608a5b12fa
- First eboot b971dbac079105b689b062c9fc1c562e91a682d673e567f6ce2d622e888a09a7
- First ZIP a46161734795ba4d94cd70d91de3861e4f998392a6fe8fd42c67b956455dd1c0
- Tested eboot a55652df84424c636be6c5c0b6275bfc5f547cbcba6193db3d745a0d88903a52
- Tested ZIP b3deb933b3a72c13d403dd4bcaaa504cea225bc46c9d10cd01c7acb9787091e9

PID 112 started H.264 playback. The 600 s attempt read consecutive offsets
and had no seek completion before stop (19 pieces verified). Retested with
a shorter forward step. The first replacement job reported refusal despite
matching CRC32. Retry completed, 8423719 bytes, CRC32 3766489369.
Syslog confirmed createApp PPSA99456 and EXEC /app0/eboot.bin PID 113,
focus 23, DNS ntoa=0, access disabled. Tracker 2 returned HTTP 200 and
three candidates. Playback started at 1797145603 before download completed.
The two slots held at most 16777216 bytes while cumulative verified bytes
reached 67108864. Selected remote-diagnostics.log lines follow.

    4282046 [cache] ram bytes=16777216 result=0
    4282046 [cache] capacity=16777216 piece=8388608 slots=2 ahead=2 preload=2
    4294402 [decoder] first hardware frame codec=h264 a=1920 b=804 frames=1
    4308716 [decoder] input seek complete codec=h264 a=20 b=0 frames=0
    4325264 [buffer] verified bytes ready offset=14571824 wait_ms=16547
    4325311 [decoder] stereo PCM codec=h264 a=6 b=48000 frames=1536
    4325370 [decoder] torrent picture after seek codec=h264 a=20 b=16 frames=74
    4337539 [feature] seek from=23 to=1
    4337555 [decoder] input seek complete codec=h264 a=1 b=0 frames=0
    4346864 [buffer] verified bytes ready offset=6658 wait_ms=9308
    4346893 [decoder] stereo PCM codec=h264 a=6 b=48000 frames=1536
    4346922 [decoder] torrent picture after seek codec=h264 a=1 b=0 frames=244

First returned picture timestamps were 16 s and 0 s. This verifies decoder
output, not exact-frame positioning, TV output, audibility or uninterrupted
playback. Remote Play session 26 frames 0.3 and 0.11 were black (146 and
138 ms old). E:\ps5-tools\logs\feature-cycle7 holds binaries, log excerpts,
klog and syslog evidence. Removed only the copied request, verified ENOENT,
then restarted normally at 1797145666, PID 114 focus 8215. Direct STPP
bind still reports errno 13. Next check SPEC section 3 Movian STPP
discovery with a controlled 88-byte advertisement.

## 2026-12-13 - Five torrent diagnostic categories passed on PPSA99456

SPEC section 2, test/native-playback from 7c6711c. app/src/diagnostics.{hpp,cpp}
filters categories independently. torrent_peer.cpp and torrent_stream.cpp
report verified publication and completed file I/O. ui.cpp enables all five
for the seeded upload fixture on internal storage for 12 seconds. Disk and
download tracing default off. No saved profile change or category UI.
See [TorrServer MatriX.151 and pinned peer reference](PORT_LOG.md#2026-12-12--controlled-http-tracker).

tests/diagnostics.cpp checked each category in isolation. scripts/self-check.sh
links diagnostics for the cache test. Reused the validated MOVIAN_UPLOAD peer.
python3 -B tests/console_playback.py --upload accepted 65536 matching bytes
and rejected a flipped byte. Full self-check+build exit 0 at 07:57:20 local.
ZIP integrity passed with no packaged request. SHA-256 follows.

- Prior eboot c80a112423e5860795493475da5315bf1b023f01e1f8fc46013b8134b0acc935
- Prior ZIP d523ae19dd715f956ef5def89dbb5ba8b2afe855942fc830082db58bed4c4543
- Tested eboot ed2c2b2df3fdc15df44c78dec0501ae8f61308eebf4a4b05559da95868e1805a
- Tested ZIP 1eae5996fe0ca41cf9a0b80f335e88cfa19676009a7dc0c171bbb159a3bf47b5
- upload.elf 551b8ce09261453e3714282da579137eded125aac637aeb1b0b73077ea92a1a9
- movian-upload-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

Eboot initially refused despite matching CRC32, retry done (8422807 bytes,
CRC32 1152357701). Request deployed as movian-torrent-diagnostics.request
(357 bytes, CRC32 3427277584). Syslog confirmed createApp PPSA99456,
EXEC /app0/eboot.bin and peer PID 109 exit 0. Title PID 110 focus 40983,
DNS ntoa=0, access disabled. TCP bind errno 13 selected file fallback.
The private loopback run logged no tracker URL or credentials.

    3769900 [tracker] announce=1 status=200 result=0 candidates=1
    3769901 [connection] unchoked active=1
    3769903 [disk] write offset=0 bytes=262144
    3769903 [download] verified piece=0 bytes=262144
    3769905 [disk] read offset=262143 bytes=1
    3769905 [cache] piece=0 offset=262143 result=published waiting=0 read_bytes=1 match=1 ram=0 payload=262144
    3772507 [upload] upload bytes=65536 elapsed_ms=2403 per_second=27272 blocks=4

Diagnostics stopped at 1797145090. E:\ps5-tools\logs\diagnostics-cycle6
holds staged files, log tails, klog, syslog excerpts and metadata for black
Remote Play frame 0.4 (session 24, 131 ms). Removed request, confirmed
ENOENT. Both launches and the cleanup stop returned 502. Confirmed exit
via processes and normal restart PID 111 focus 49175 at 1797145112 without
the fixture. Next test is the supplied 19.1 GB Matroska playback and seeks.

## 2026-12-13 - Two-peer torrent statistics passed on PPSA99456

SPEC section 2, test/native-playback from 65ec8ac. In app/src/torrent.cpp,
torrent.hpp, torrent_peer.cpp and torrent_stream.cpp, rolling-cache diagnostics
report the latest successful tracker's swarm counts (-1 if unavailable),
known endpoints, sessions active after unchoke, resident verified bytes and
verified payload bits/s. Periodic rates cover the reporting window. The
final rate includes discovery and worker shutdown. This checks HTTP and
the final rate only. UDP swarm counts and UI presentation remain unverified.
See [TorrServer MatriX.151 server/go.mod and tsynik/torrent v1.2.34
tracker/http.go and peer_protocol/handshake.go](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Built tests/console_http_tracker.c with cc and prospero-clang using
-O2 -Wall -Wextra -Werror -DMOVIAN_CACHE_PEERS. python3 -B
tests/console_playback.py --peers verified complementary pieces and rejection
of wrong parity for ef264bd06c6a735e6f6a4e112e810ab94bb29cb3.
tests/torrent_multi_peer.cpp checks absent counts and explicit zero with
counts on either side of peers. Full self-check+build passed 07:51:08 local
exit 0. ZIP integrity passed without a packaged request. SHA-256 follows.

- Prior eboot ca38ea4fcedc87540381b01b77c5ef674a5cb0c89dbde74a116da19d0cc8bf71
- Prior ZIP 608c304e349d9bd4ee359033c0e4242f4f5a6a1c0a46ddf479565e02fe4362b4
- Tested eboot c80a112423e5860795493475da5315bf1b023f01e1f8fc46013b8134b0acc935
- Tested ZIP 105af3e516280722d128d1bed4eae14e713f905102752655a9b756babf197534
- Peer fade495c40188e921a735bdb99fc5f78ed1b1983ca605ed46483e51d9bb765f9

Eboot job done (8421111 bytes, CRC32 2965621051). Uploaded the generated
movian-playback-test.request as movian-cache-peers-test.request. Initial
refusal despite matching CRC32, retry done (357 bytes, CRC32 3427277584).
Peer PID 106, title PID 107 focus 24599, DNS ntoa=0, access disabled.
TCP bind errno 13 selected file diagnostics. HTTP 200 returned 7 complete
and 3 incomplete with two compact endpoints. Both supplied 262144 bytes
each into eight RAM slots of 262144 bytes each.

    3411506 [cache] capacity=2097152 piece=262144 slots=8 ahead=8 preload=2
    3411507 [peer] unchoked active=1
    3411507 [peer] unchoked active=2
    3411509 [peer] verified piece=0 peer=127.0.0.1:48642 bytes=262144
    3411510 [peer] verified piece=1 peer=127.0.0.1:48643 bytes=262144
    3411557 [torrent] seeders=7 leechers=3 known=2 active=0 cached_bytes=524288
    3411557 [torrent] verified_bytes=524288 elapsed_ms=51 bitrate_bps=82241254
    3411557 [cache] cache peers offset=262143 bytes=2 match=1
    3411573 [cache] unmap bytes=2097152 rc=0

Integer division of 524288 * 8000 by 51 matches 82241254 bps. This is
a short loopback session, unsuitable for estimating sustained throughput.
E:\ps5-tools\logs\stats-cycle5 holds binaries, request, log tails, empty
klog, syslog with EXEC and frame metadata. Remote Play session 23 frame
0.9 was black at 144 ms age. Confirmed request ENOENT after removal.
Normal relaunch PID 108 focus 32791 skipped the fixture at 1797144761.
Next check category-specific torrent diagnostics including disk I/O.

## 2026-12-13 - Shared-piece playback and copy passed on PPSA99456

SPEC section 2, test/native-playback from e8c9839. In app/src/torrent.cpp,
torrent.hpp, torrent_peer.cpp and ui.cpp the contiguous reader now tracks
the selected index and offset, announces the full torrent size, verifies
whole pieces and appends only the selected range. Multi-file peer support
is limited to 64 entries, 96 MiB total and 4 MiB pieces. The copy and
automatic row selection are fixture-only. Manual browsing and a general
copy command remain unverified. Same [TorrServer MatriX.151 and tsynik/torrent
v1.2.34 references](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Run python3 -B tests/console_shared.py to generate the private descriptor
and check the peer byte for byte. Compile tests/console_http_tracker.c with
prospero-clang -O2 -DMOVIAN_SHARED -Ibuild. Supply movian-shared-test.request
separately and start the loopback peer before launch. The info hash was
2c78cbda5d3ed7020a73de701b549d792a45db6a. Row 2 of 3 was the packaged
HEVC MP4 between 37 A bytes and 19 Z bytes. Full self-check+build passed
07:46:09 local, exit 0. ZIP integrity passed, no request packaged. SHA-256 follows.

- Prior eboot ac1d74eb317b0dcf035c8318f34a8e712362560ffa47840e1de8751300c2c337
- Prior ZIP 4f64a7515bfbd3d53d2e4380edeb886fea1b7dc072c2ec46bea849baab66855f
- Tested eboot ca38ea4fcedc87540381b01b77c5ef674a5cb0c89dbde74a116da19d0cc8bf71
- Tested ZIP bf9e06de73aff1b679b8018b5dd2b296283d1f8af34ebd811492b8b7fe12fa53
- Peer b35816f434535fb9ae0e5ce2e987cff11ba18cd9978994cb4957afd9c2a12202
- MP4 4c4a57dc74356da108eeef9c9fd0cadb49086a610f47a87da6d0e58b8c1217f8

Eboot job reported refusal despite matching CRC32. Retry finished done
(8419959 bytes, CRC32 378679610). Descriptor job done (442 bytes, CRC32
1215869284). PID 104 focus 8215, DNS ntoa=0, access disabled, HTTP 200,
one peer. TCP bind errno 13 left diagnostics on file. The helper could
not read PID 102's private copy. PID 104 reopened and matched that file,
then wrote, reopened and compared a fresh copy to the asset through EOF.

    3097016 [peer] verified pieces=1 bytes=262107
    3097149 [decoder] first hardware frame codec=hevc a=1920 b=1080 frames=1
    3097150 [decoder] torrent complete at first frame codec=hevc a=0 b=0 frames=1
    3097731 [peer] verified pieces=11 bytes=2640741
    3097749 [torrent] shared file index=1 copy_match=1 bytes=2640741
    3102423 [decoder] hardware drain codec=hevc a=-541478725 b=0 frames=211
    3103414 [audio] drain submitted=252287 nonzero=252227 dropped=36481 result=0

E:\ps5-tools\logs\shared-cycle4 holds both builds, peer, descriptor,
final log tails, empty klog, syslog createApp/EXEC and black Remote Play
capture. MCP session 22 frame 0.6 was black at 148 ms age. Picture quality
and gapless audio are unverified. Confirmed ENOENT for copy and request.
Normal relaunch PID 105 focus 16407 at 1797144437 skipped the fixture.
Next check torrent statistics against a controlled tracker and two peers.

## 2026-12-13 - Uncached seek priority passed on PPSA99456

SPEC section 2, test/native-playback from a244ff5. The earlier seek and
eviction test observed peer requests 0, 1, 8, 0. This test isolates
VerifiedFile scheduling when all pieces are available. After publishing
synthetic piece 0, the reader seeks 37 bytes into piece 8. The scheduler
must reserve 8 before either later piece without waiting for 8 to finish.
This checks claim order only. It does not measure network delivery time
or preemption of outstanding requests. No engine or settings changes.

app/src/torrent.hpp and torrent_stream.cpp share the check between
tests/torrent_piece_cache.cpp and app/src/ui.cpp. Supply the private
seeded.mp4 loopback descriptor as movian-seek-priority-test.request.
Full self-check and build passed at 07:37:23 local, exit 0. Host order
was 8, 9, 10. ZIP integrity passed with no packaged request. SHA-256 follows.

- Previous eboot b3f8dce3fd33a1a0cbd1f6fb63a6f1a25b7ece3cd9b7d4a91698ab95d2351e0f
- Previous ZIP 0cb3da390f1b2c5914b4d061839148677aa73f2aec037133c8ab891b5e8d419e
- Tested eboot ac1d74eb317b0dcf035c8318f34a8e712362560ffa47840e1de8751300c2c337
- Tested ZIP 7d1242398a015d7837faa9cd9245f70ed4ce97b75f2c9189f94ce8123ca0a08e

Both uploads completed with matching CRC32 (8417927 bytes 716140767,
357 bytes 3427277584). PID 99, focus 49175, DNS ntoa=0, access disabled.
TCP bind error 13 left diagnostics on file. The eight-slot RAM cache
released 2097152 bytes with rc=0 immediately after the claims.

    2564223 [cache] seek offset=2097189 waiting=1 claimed=1 order=8,9,10
    1797143873 seek priority probe passed

E:\ps5-tools\logs\priority-cycle3 holds the binary, descriptor, sandbox
log tails, empty klog, syslog createApp and EXEC excerpt and black frame
0.4 (session 20, age 157 ms) from the HTTP frame endpoint after MCP 429.
Removed the request, confirmed errno 2 and verified ordinary startup at
1797143939 on PID 100, focus 57367, without a new probe.
Next check multi-file playback and copy across a shared first piece.

## 2026-12-13 - Clear cache fixture passed on PPSA99456

SPEC section 2, test/native-playback from 7f4127a. The M7 7.0.273
[Clear cache action](NETWORK_V59.md) informed this isolated test.
app/src/torrent.hpp, torrent_stream.cpp and ui.cpp expose a separate
movian-clear-cache-test.request for the private loopback descriptor.
tests/torrent_piece_cache.cpp runs the same check. This exercises
VerifiedFile::reset on an owned internal cache. The Settings action,
active transfers and orphan cleanup remain unverified. No engine changes.

Full self-check and build passed at 07:33:20 local, exit 0. ZIP integrity
passed with no packaged request. SHA-256 values follow.

- Previous eboot ac1c6684bdb1f84565aeeb9e5a11f8e8cbca173f37720ea6da549793e5c91509
- Previous ZIP c4676f0a5160e1948bcdceba8b197bd6f85e82e0d07bee5383eb6a5d1628b9c1
- Tested eboot b3f8dce3fd33a1a0cbd1f6fb63a6f1a25b7ece3cd9b7d4a91698ab95d2351e0f
- Tested ZIP 4f9179aeed7e664795662367a140f9a4b4dbcf4657ac2faf32303d178637630f

Both uploads completed with matching CRC32 (8416695 bytes 2883045562,
357 bytes 3427277584). PID 97, focus 32791, DNS ntoa=0, access disabled.
Syslog confirmed createApp and EXEC. Klog lacked those markers. Diagnostics
fell back to file after bind error 13. Both internal files unlinked on open.
The probe read four bytes back before reset, reopened with zero bytes and
no readable piece, and compared the unrelated file including its length.

    2329953 [cache] clear populated=1 released=1 reopened_empty=1 unrelated_intact=1 cleanup=1
    1797143638 clear cache probe passed

Evidence in E:\ps5-tools\logs\clear-cycle2 includes sandbox log tails
and black Remote Play frame 0.4 (session 16, 142 ms old). Helper stat
confirmed the marker and then the removed request absent (errno 2).
Normal relaunch PID 98, focus 40983, start 1797143671 skipped the probe.
Next check SPEC section 2 deadline priority against the existing seek test.

## 2026-12-13 - Controlled torrent cache budgets passed on PPSA99456

SPEC section 2, test/native-playback from b683325. The [WSL M7 7.0.273
controls](NETWORK_V59.md) describe maximum usage of available space.
The shared VerifiedFile probe in app/src/torrent_stream.cpp uses a supplied
snapshot. No external engine code changed. See the [TorrServer MatriX.151
and tsynik/torrent v1.2.34 references](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Host self-check and full build passed at 07:29:03 local, exit 0. The host
also checked unknown space refusal and cleanup. ZIP integrity passed and
no request was packaged. Evidence in E:\ps5-tools\logs\budgets-cycle1.
SHA-256 values

- Pre-cycle eboot 0cf09bad9f12a0d14c95793f7057eca8761b570f52e26faad64d33407df0c731
- Pre-cycle ZIP 39cb330cd343c5472c9da21d0d874b0b0eaaaa85f7021776fe1d47bfd9eb15d5
- Final eboot ac1c6684bdb1f84565aeeb9e5a11f8e8cbca173f37720ea6da549793e5c91509
- Final ZIP 32ebf90b75f6553caf1f6558cff358c4ffa26ad126ac454267d7d78536da63ce

The first build crashed at statvfs (PID 90, return offset 0xd8629).
The directory _fstatfs trial returned no usable measurement (PID 94).
Neither API is called in the final build. The fixture supplies 32 MiB
free and checks the full window before allocation. Live volume discovery,
saved percentage settings and aggregate memory across simultaneous
transfers remain open. The 64 MiB cap applies to one PS5 RAM cache.

Final upload completed, 8415015 bytes, console CRC32 1484956033 matched.
The separate movian-budgets-test.request used the 357-byte private
loopback descriptor from tracker-list-cycle29. Both launch replies were
HTTP 502. Syslog confirmed createApp and EXEC, klog was empty. PID 95,
focus 16407, playlist start 1797143363, sandbox PPSA99456_000.
DNS ntoa=0, access disabled, diagnostics file fallback after bind error 13.
The final-remote-diagnostics.log and final-movian-ps5.log tails show

- 16 MiB window, three 8 MiB pieces, mapped=16777216, eviction_and_retention=1
- 128 MiB request, mapped=67108864, cap_mib=64, within=1. Both unmaps returned 0.
- 49% refused with no payload, 50% accepted, internal file unlinked on open,
  used=16777216, within=1. At 1797143364 the title logged budgets probe passed.

Remote Play frame 0.1 (session 15, 159 ms old, 1280x720) was black.
After removal of the request (stat errno 2), PID 96, focus 24599,
playlist start 1797143415 had only the STPP bind error 13 and no new
probe. Next independent fixture is SPEC section 2 clear cache.

## 2026-12-13 - Bundled default tracker list passed

SPEC section 2 "Bundled default tracker list", test/native-playback from
dd5a4b5 plus this change. `probe_default_trackers()` loads the bundled
list once (eight HTTP, four UDP, wss excluded), checks the absent custom
path, writes a two-line list, checks that replace takes precedence and a
following add stays at two, then removes only the file it created. The
seeded launch returns before `start_torrent_download`. Host self-check
printed "Bundled default trackers: eight HTTP and four UDP loaded once;
custom list takes precedence". Full self-check+build passed
2026-12-13T02:57:43 local, exit 0, mode self-check+build. Evidence is in
E:\ps5-tools\logs\tracker-list-cycle29. SHA-256

- previous eboot.bin fc13681ce33c2217edd448329a3177438288cb9a3fba9cb3615729d05726d2cf
- eboot.bin 778d2452c0c9352dee81a5a833208ac709e564b798e0eea9a68d3f4c2e547ebf
- PPSA99456.zip f87c530d892de65792d5636a6dbf455eea2aa4297da20a073e28ceb5a25c0fc6
- movian-tracker-list-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

The new eboot is 8412135 bytes, decimal CRC32 3776500886, and the
deployed `/data/homebrew/PPSA99456/eboot.bin` files_hash matched that
CRC32. The request is 357 bytes. settings.txt stayed
torrent_cache_path=0, torrent_cache_mib=0, torrent_read_ahead=100,
torrent_preload=-1, remote_diagnostics=0. DNS reported ntoa=0. The
consumed jail marker was removed with FTP DELE before launch;
files_delete and helper rm refused the sandbox path. It was absent at
launch. klog was empty.

Probe launch pid 254, focus 49175 (0xC017), sandbox
/mnt/sandbox/PPSA99456_090, kstuff.elf pid 83, Lapy payload.elf pid 246.
Playlist start 1797127132. remote-diagnostics.log recorded trackers
bundled http=8 udp=4 total=12 once=1 match=1, trackers path absent=1
match=1, and trackers custom total=2 http=1 udp=1 precedence=1 once=1
removed=1. movian-ps5.log recorded default tracker probe passed. After
that playlist start the log has no announce, no piece=0, and no
effective trackers line. Jail reported enabled=1 dropped=1
acknowledged=1 data_open=1 status=5. files_stat of
/data/movian/trackers.txt and /data/movian/movian-custom-trackers.txt
returned errno 2. Syslog has createApp PPSA99456, rootPath
/mnt/sandbox/PPSA99456_090, and EXEC /app0/eboot.bin for pid 254. The
Remote Play frame was black, 1280x720.

The request was deleted and files_stat returned errno 2. The control
relaunch is left running as pid 255, focus 57367 (0xE017), sandbox
/mnt/sandbox/PPSA99456_091. Its playlist start 1797127269 is newer than
the probe start. The only line after it is the STPP bind error 13. That
launch has no default tracker probe line and no new trackers bundled
line. Its jail line is enabled=0 dropped=0 acknowledged=0 data_open=0
status=1 path=consumed. settings.txt is unchanged.

Next open check is the SPEC section 2 row "Free-space percentage,
per-torrent cache size and active-memory limit".

## 2026-12-13 - 32 MiB cache budget, read-ahead and preload passed

SPEC section 2 "PS5 cache size, read-ahead and preload", test/native-playback
from d82820f plus this change. `probe_cache_budget()` opens a 32 MiB RAM
cache with 8 MiB pieces, 50% read-ahead and 75% preload, then returns
before `start_torrent_download`. Host self-check still printed "Custom
cache: configured budget, startup preload, read-ahead range and retained
history passed". Full self-check+build passed 2026-12-13T02:04:54 local,
exit 0, mode self-check+build. Evidence is in
E:\ps5-tools\logs\cache-budget-cycle27. SHA-256

- previous eboot.bin db37b6539b072fd529539487c4baeefa2242d1de42c8a40d9481144b5d3e8dd3
- eboot.bin fc13681ce33c2217edd448329a3177438288cb9a3fba9cb3615729d05726d2cf
- PPSA99456.zip 2e55f03a30d36b6b1b35b6df210e37a64ee66b7f024c9fef88e8babe994bd1ee
- movian-cache-budget-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

The new eboot is 8409175 bytes, decimal CRC32 2483126160, and the
deployed `/data/homebrew/PPSA99456/eboot.bin` files_hash matched that
CRC32. The request is 357 bytes. settings.txt stayed
torrent_cache_path=0, torrent_cache_mib=0, torrent_read_ahead=100,
torrent_preload=-1, remote_diagnostics=0. DNS reported ntoa=0. download0
and /mnt/usb0 through /mnt/usb3 had no name starting with .movian-cache-.

Probe launch pid 252, focus 32791 (0x8017), sandbox
/mnt/sandbox/PPSA99456_089, kstuff.elf pid 83. Playlist start 1797124002.
remote-diagnostics.log recorded ram bytes=33554432 result=0,
capacity=33554432 piece=8388608 slots=4 ahead=2 preload=3, budget startup
piece=0 can_start=0, piece=1 can_start=0, piece=2 can_start=1, budget
startup extra=0, budget playback claim=3, budget playback extra=0, budget
forward claim=4, budget retained=1 evicted=1, and unmap bytes=33554432
rc=0. movian-ps5.log recorded v52 torrent RAM allocate bytes=33554432
rc=0 and cache budget probe passed. After that playlist start the log
has no announce, no piece=0 offset=, and no storage mode= line. Syslog
has rootPath /mnt/sandbox/PPSA99456_089 and EXEC /app0/eboot.bin for pid
252. The Remote Play frame was black, 1280x720.

The request was deleted and files_stat returned errno 2. The control
relaunch is left running as pid 253, focus 40983 (0xA017), same sandbox.
Its playlist start 1797124143 is newer than the probe start. The only
line after it is the STPP bind error 13. That launch has no budget line
and no cache budget probe line.

Connection limit, requests, block timeout, and retracker add, replace
and remove already passed on 2026-12-12. Next open check is the SPEC
section 2 row "Bundled default tracker list".

## 2026-12-13 - USB cache location passed on a writable exfat

SPEC section 2 USB cache location, test/native-playback from 9f9e2b7.
No source edit. The host tracker line kept from host.txt is
"Verified 2640741 bytes info hash ef264bd06c6a735e6f6a4e112e810ab94bb29cb3".
Full self-check+build passed 01:16:27 local, exit 0, including
"Storage cache: explicit internal and USB, unavailable USB and cleanup passed".
The eboot SHA-256 still matched the staged binary, so
/data/homebrew/PPSA99456/eboot.bin stayed in place: size 8407303,
decimal CRC32 767965172. The zip hash change is packaging only.
Evidence is in E:\ps5-tools\logs\usb-cache-cycle22. SHA-256

- eboot.bin db37b6539b072fd529539487c4baeefa2242d1de42c8a40d9481144b5d3e8dd3
- PPSA99456.zip b5c748f10562accf49b9908d4f7b81ba9cbd24ce31dbfb3aa25d4010d8cbb090
- tracker.elf 6705a29a4a3121e38f7b7bfd2e2353445318ead6e32057beb313a4186f5f6b55
- movian-cache-usb-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

The request is 357 bytes, decimal CRC32 3427277584. The 67108864-byte
image at /data/movian-usb-probe.exfat was mounted writable exfatfs at
/mnt/usb0 before launch. DNS ntoa=0 and settings.txt kept
torrent_cache_path=0.

Passing launch pid 250, focus 16407 (0x4017), sandbox
/mnt/sandbox/PPSA99456_089, Lapy daemon pid 246, tracker pid 249
exit_value=0. Jail reported enabled=1 dropped=1 acknowledged=1
data_open=1 status=5. USB held the file: start cache=2, storage mode=2
path=/mnt/usb0/.movian-cache-18f0a850429891ab unlinked=0 errno=0, the
same v52 torrent storage open line, piece=0 offset=262143
result=published waiting=0 read_bytes=1 match=1 ram=0 payload=262144,
workers_started=1 verified=1. files_stat of that path, before the probe
unlinked it, was size 262144. download0 had no name starting with
.movian-cache-. Syslog has createApp PPSA99456, rootPath
/mnt/sandbox/PPSA99456_089, EXEC /app0/eboot.bin and pid=249
exit_value=0. Playlist start 1797121313.

The cycle 19 USB line was the consumed-marker launch (errno=2) and is
not this pass. Cycle 24 stopped pid 245 after the marker was already
gone and before the helper launch, and this run remounted the exfat
first.

The cache file, the USB request, the mount and the image were removed.
The request stat is ENOENT. /mnt/usb0 is the placeholder again: mode
0555, size 0, dev 2264989442. The control relaunch is left running as
pid 251, focus 24599 (0x6017). Its playlist start 1797121407 is newer
than the USB start. The only line after it is the STPP bind error 13.
That line has no storage mode=2 and no piece=0. settings.txt still has
torrent_cache_path=0.

Next open check is the SPEC section 2 row "PS5 cache size, read-ahead
and preload".

## 2026-12-13 - Cache location RAM and internal passed; USB mounts are 0555

SPEC section 2 cache location, test/native-playback from e06713e.
The same deployed eboot covered RAM, internal storage and USB.
Uncommitted paths: app/src/torrent.hpp VerifiedFile::payload_location,
app/src/torrent_stream.cpp VerifiedFile::allocate, app/src/torrent_peer.cpp
serve_cache, app/src/ui.cpp start_seeded_playback_test and
tests/console_http_tracker.c match_or_close. The host tracker printed
"Verified 2640741 bytes info hash ef264bd06c6a735e6f6a4e112e810ab94bb29cb3".
Full self-check+build had already passed for this binary; build-status.json
is in the evidence directory. Deployed eboot size 8407303, decimal CRC32
767965172. SHA-256

- eboot.bin db37b6539b072fd529539487c4baeefa2242d1de42c8a40d9481144b5d3e8dd3
- PPSA99456.zip d78b8fc0dccf5ba56b60b9afc88eafa1b1270f7338ae158c5a972fc0cb48637e
- tracker-rerun.elf 6705a29a4a3121e38f7b7bfd2e2353445318ead6e32057beb313a4186f5f6b55
- movian-playback-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

The request is 357 bytes, decimal CRC32 3427277584. Evidence is in
E:\ps5-tools\logs\cache-location-cycle19. DNS ntoa=0 on every pass and
settings.txt kept torrent_cache_path=0.

RAM pid 241, focus 32791 (0x8017), sandbox _086, peer pid 240
exit_value=0. RAM holds a 2097152-byte flexible mapping: start cache=0,
ram bytes=2097152 result=0, piece=0 ram=1 payload=2097152, workers_started=1
verified=1, and no storage mode= line. The earlier ram-syslog exit_value=d
is not the acceptance peer.

Internal pid 243, focus 49175 (0xc017), sandbox _087, peer pid 242
exit_value=0. Internal holds the unlinked /download0 fd at payload 262144:
start cache=1, storage mode=1 path=/download0/.movian-cache-18f0a4bfb4b7293f
unlinked=1 errno=0, piece=0 ram=0 match=1 payload=262144, workers_started=1
verified=1. No download0 name starting with .movian-cache- remained.
Syslog has createApp PPSA99456, rootPath /mnt/sandbox/PPSA99456_087, EXEC
/app0/eboot.bin and pid=242 exit_value=0.

USB pid 244, focus 57367 (0xe017), sandbox _088. USB created no payload
because /mnt/usb0, /mnt/usb1, /mnt/usb2 and /mnt/usb3 are mode 0555.
Diagnostics recorded start cache=2, storage mode=2 path=- unlinked=0
errno=2, and no piece=0 or ram bytes= line. movian-ps5.log says
"Could not open a writable USB torrent cache". Syslog has createApp
PPSA99456 and EXEC /app0/eboot.bin. download0 and /mnt/usb0 through
/mnt/usb3 have no name starting with .movian-cache-. Removed only
/data/homebrew/PPSA99456/movian-cache-usb-test.request and confirmed
ENOENT, after the same removal of the internal request. eboot.bin,
assets, sce_module, sce_sys and etahen-jailbreak-test.request stayed.

The control relaunch is left running as pid 245, focus 23 (0x0017),
sandbox _089. Its playlist start 1797117822 is newer than the USB start
1797117700. The only line after it is the STPP bind error 13. That line
has no storage mode= and no piece=0. settings.txt still has
torrent_cache_path=0.

Next open check is a writable filesystem at /mnt/usb0, /mnt/usb1,
/mnt/usb2, or /mnt/usb3 so the same USB request can show path, payload
size, and ram=0.

## 2026-12-12 - Upload speed to a throttled peer passed on PPSA99456

SPEC section 2 upload speed, test/native-playback from 7a13bdb.
The measured rate is against the test peer that sleeps 100 ms between
2048-byte reads. Cycle 17 had already run this test and the title was
still up from that run, so closing it out needed no source edit.
app/src/torrent.hpp, app/src/torrent_peer.cpp, app/src/ui.cpp,
tests/console_http_tracker.c and tests/console_playback.py carried the
uncommitted upload probe. The host tracker accepted 65536 matching
upload bytes and rejected a flipped byte for descriptor
ef264bd06c6a735e6f6a4e112e810ab94bb29cb3. Full self-check+build passed
23:06:27 local, exit 0. Deployed and staged eboot matched size
8406551 with decimal CRC32 2763133342 (hex a4b2119e); descriptor
357 bytes, decimal CRC32 3427277584. SHA-256

- build/app/PPSA99456/eboot.bin 01f7ac3f38f36ac662346eb8daa4710bae711f57b4aee0bf24aac25439796de1
- build/app/PPSA99456.zip 9be9ee78361c86e2706a7032aaba6a1a660f4268c94198661d6c4045c166e368
- build/upload.elf 551b8ce09261453e3714282da579137eded125aac637aeb1b0b73077ea92a1a9
- build/tracker-upload-host 799a108d080267f3df3d9ab67a6aab076f7885018d385c3c95f844e19922f538
- build/movian-upload-test.request 00eacceb9f1d9bffa0da57505c618ac37ce52e005c9057e67f16d8903fa6cea7

The live zip re-hash equals the 23:08 package above, not the older
hashes-post zip 549d11ad34506a407573d8150b4d14aea52bdfa83f58ab9e0669305a34524e72;
the eboot hash is unchanged, so the zip drift is fine. PID 234, focus
8215 (0x2017), sandbox _082. Syslog confirmed TitleId PPSA99456, EXEC
/app0/eboot.bin and payload PID 233 exit_value=0. CLI klog empty. DNS
ntoa=0. STPP and diagnostics bind error 13 with file fallback are
expected. File diagnostics recorded announce=1 status=200 candidates=1
at 33048787 ms, then v52 upload bytes=65536 elapsed_ms=2403
per_second=27272 blocks=4 at 33051415 ms, inside the 1500..7000 ms
client gate, with the peer gate 2400..8000 ms satisfied by peer exit 0.
Discovery ended trackers=1 candidates=1 workers_started=1 verified=1
and RAM unmap bytes=2097152 rc=0. Remote Play frame 0.3 black, age
160 ms. Staged files and logs in E:\ps5-tools\logs\upload-cycle17.

Removed only /data/homebrew/PPSA99456/movian-upload-test.request and
confirmed ENOENT, leaving eboot.bin, assets, sce_module, sce_sys and the
older etahen-jailbreak-test.request in place. The control relaunch came
up as PID 235, focus 16407, in sandbox _083; its playlist start
1797114259 is newer than 1797113249 and no upload bytes= line follows
it. That launch is left running.

Next open check is the SPEC section 2 cache directory and the PS5 cache
location (RAM, internal storage and USB).

## 2026-12-12 - Withholding-peer block timeout passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from 9d4fe62.
See [WSL M7 7.0.273](M7_CAPABILITIES.md) and [TorrServer MatriX.151 /
tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Only tests/console_http_tracker.c and tests/console_playback.py changed
besides this record. The title SHA-256 stayed unchanged.

Compile tests/console_http_tracker.c with -DMOVIAN_BLOCK_TIMEOUT -O2
-Wall -Wextra -Werror using cc for build/tracker-timeout-host and
prospero-clang for build/timeout.elf. Run python3 tests/console_playback.py
--block-timeout. The peer accepted one tracker connection, then one peer
that withheld piece zero: early close at 0 s was rejected (exit 22), late
close at 11 s was rejected (23) and nine-second EOF was accepted (0) with
descriptor ef264bd06c6a735e6f6a4e112e810ab94bb29cb3, which the driver
rewrote as build/movian-cache-piece-test.request (357 bytes, CRC32
3427277584). The default tracker rebuild with --retracker private
verified 2640741 bytes. timeout.elf rebuilt deterministically.

Full self-check+build passed 22:16:44 local, exit 0. All upload jobs done,
matching sizes and decimal CRC32 for eboot 8404503/3484222473, descriptor
357/3427277584, S 1/543223747 and C 1/1037565863. SHA-256

- build/app/PPSA99456/eboot.bin 59a4547e841ffaef0ae53eb2977bc40e938e48e4db17851e577763ac5287942f
- build/app/PPSA99456.zip 404173a4c904f800fdbdab52edf8635b924a9d26ab40da45a1233f333f5f6083
- build/timeout.elf a2e2e0729bf23285a9c9f24f113724adfe5c9fe0a1f25376acf610fd0ab23790

PID 230, focus 49175, sandbox _079. Syslog confirmed createApp, EXEC
/app0/eboot.bin and peer PID 229 exit_value=0. DNS ntoa=0. File
diagnostics recorded requests=8 block_timeout_ms=9000 retrackers=3
trackers=1, private=1, announce=1 status=200 candidates=1 at 30303149 ms
and piece zero result=block transfer waiting=1 read_bytes=0 match=0 at
30312154 ms with no piece published. movian-ps5.log for start 1797110504
recorded window=8 verified=0 reason=block transfer, then the smaller-window
retry ending errno 61, workers verified=0 and "No torrent peer supplied a
verified piece" at 1797110513. CLI klog empty. No Remote Play session was
open, so no frame was taken. Staged files and sandbox logs in
E:\ps5-tools\logs\timeout-cycle15.

Removed both request files after confirming the C profile: launch PID 231
in _080 wrote no movian-policy-test.txt (ENOENT), and the post-pass retry
lines were connect failures only. Verified the installed directory, then a
normal playlist restart 1797111059 in _081, PID 232, focus 23, with no
block-timeout torrent lines. Next check is upload speed against a
throttled test peer.

## 2026-12-12 - Sliding request window refill passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from 3644c4b.
[WSL M7 7.0.273](M7_CAPABILITIES.md) and [TorrServer MatriX.151 /
tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Only tests/console_http_tracker.c and tests/console_playback.py changed
besides this record. The title SHA-256 stayed unchanged.

Repeat the eight-request build and policy S procedure below, naming the
new peer build/refill.elf. After eight initial requests and 500 ms of
silence, the peer sends block zero and requires offset 131072, length
16384 before releasing block one. It rejects additional input for 500 ms
after that refill. Each of the next seven replies requires the next
sequential request before continuing. Only the first refill has the
extra silence check. Host --window rejected initial overflow (exit 19)
and double refill (21), then matched 262144 bytes (0). Ordinary
--retracker private matched 2640741 bytes.

Full self-check+build passed 22:00:12 local, exit 0. ZIP integrity passed.
All upload jobs done, matching sizes and decimal CRC32 for eboot
8404503/3484222473, descriptor 357/3427277584, S 1/543223747 and
C 1/1037565863. SHA-256

- build/app/PPSA99456/eboot.bin 59a4547e841ffaef0ae53eb2977bc40e938e48e4db17851e577763ac5287942f
- build/app/PPSA99456.zip 3c9475e522bd597e4441e27d4eaa6a5282f9aae1f0b0f68f9bbfbbf7eda403db
- build/refill.elf eb8f79564319d47ab22abc36995e58ecf33cc5540b3e7ad376cdeed43b397268

PID 224, focus 16407, sandbox _075. Syslog confirmed createApp, EXEC
and peer PID 223 exit_value=0. DNS ntoa=0. STPP and diagnostics bind
returned 13. File diagnostics recorded requests=8 block_timeout_ms=9000,
private=1, HTTP 200 with one candidate at 29063448 ms, piece zero published
offset 262143 match=1 and workers_started=1 verified=1 at 29064550 ms.
RAM unmap rc=0. CLI klog empty. Remote Play frame 0.5992 black, age 82 ms.
Staged files and logs in E:\ps5-tools\logs\refill-cycle14.

Removed descriptor, ran C and confirmed the test profile absent in _076.
Removed policy request and verified installed directory. Normal playlist
restart 1797109309 in _077, PID 226, focus 32791. Next check is the
configured block timeout with a peer withholding a requested block.

## 2026-12-12 - Eight requests in flight per peer passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from fae9bc4. See
[WSL M7 7.0.273](M7_CAPABILITIES.md) and [TorrServer MatriX.151 and
tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
Only the controlled peer and host driver changed. The title binary matched
the previous SHA-256.

Compile tests/console_http_tracker.c with -DMOVIAN_WINDOW -O2 -Wall
-Wextra -Werror using cc for build/tracker-window-host and prospero-clang
for build/window.elf. Run python3 tests/console_playback.py --window.
Nine initial requests produced exit 19. Eight passed with 262144 matching
bytes. The ordinary tracker-host control verified 2640741 bytes.

Use the saved policy S procedure below with a missing test profile and
build/movian-cache-piece-test.request. Start window.elf before launch.
The private loopback peer requires eight sequential 16384-byte requests
for piece zero, then 500 ms without further input before sending any data.
The piece has sixteen blocks, so the piece boundary cannot explain the cap.

Full self-check+build passed 21:56:00 local, exit 0. ZIP integrity passed.
Jobs done with matching sizes and decimal CRC32 for eboot 8404503/3484222473,
descriptor 357/3427277584, S 1/543223747 and C 1/1037565863. SHA-256

- build/app/PPSA99456/eboot.bin 59a4547e841ffaef0ae53eb2977bc40e938e48e4db17851e577763ac5287942f
- build/app/PPSA99456.zip d17845d8bb395eb08b2ca145f7cd02fd29b3e4f7f90b5f955d4a9f690f0f1c54
- build/window.elf 670aae78391feb1c1c42e4c24e3b08e59162c48c83eb129073acee9fd0d7f1b8

PID 220, focus 57367, sandbox _072. File diagnostics showed requests=8,
timeout 9000 ms, HTTP 200 with one candidate at 28802511 ms, published
piece zero offset 262143 match=1 at 28803111, workers_started=1 verified=1
and RAM unmap rc=0. DNS ntoa=0. STPP and diagnostics bind returned 13.
CLI klog was empty. Syslog confirmed createApp, EXEC and peer PID 219
exit_value=0. Remote Play frame 0.5920 was black, age 69 ms. Captures and
staged files are under E:\ps5-tools\logs\window-cycle13.

Removed descriptor, ran C and verified missing test profile in _073.
Removed policy request and checked installed directory. Normal playlist
restart 1797109074, PID 222, focus 8215, _074. Next check is sliding
window refill after releasing just one block.

## 2026-12-12 - Controlled HTTPS retracker addition passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from 073e194.
[WSL M7 7.0.273 injection option](M7_CAPABILITIES.md) and
[TorrServer MatriX.151 / tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
The Add fixture now accepts one LAN HTTPS endpoint for the exact public
clip. The native HTTP context loads a separate test CA for that announce
only. TLS options and normal settings are unchanged. The earlier DER trial
failed at fixture CA (0x8095f005, _067). PEM succeeded (_068). The final
build uses movian-retracker-ca.pem and tests missing-CA cleanup on host.

Reuse the HTTP Add procedure below. Both host controls verified 2640741
bytes. Keep both generated descriptors. From WSL generate a disposable CA
(build/ca.pem) and signed server certificate with IP SAN 192.168.10.115
(build/tracker.pem and tracker.key). Keep keys off console. Run
python3 tests/console_https_tracker.py <WSL-IP> with tracker-public-host
built as below. Forward TCP 48644 from 192.168.10.115 to WSL for the PS5
only, first for TLS then for the peer. Install the generated list, CA PEM
and public Add request. For private, replace only the request and start
tracker.elf. Host scripts cert12.sh and relay.ps1 (adjust WSL IP), captures,
staged binary and checksums are under E:\ps5-tools\logs\https-cycle12.

Full self-check+build passed 21:51:35 local, exit 0. ZIP integrity passed.
Uploads done, sizes and decimal CRC32 matched for eboot 8404503/3484222473,
CA 1123/2582635642, list 38/2790687046, public 345/474165382 and private
357/3427277584. SHA-256 for build/app

- PPSA99456/eboot.bin 59a4547e841ffaef0ae53eb2977bc40e938e48e4db17851e577763ac5287942f
- PPSA99456.zip ea0c1daa026edf20edd79bf71a1baf7edaa3fe9b3fef5b7c9593a38f920feaca

| Descriptor | PID / focus / sandbox | Tracker evidence | First HW frame / all 11 pieces (ms) | HW drain / audio dropped |
| --- | --- | --- | --- | --- |
| Public | 215 / 32791 / _069 | 2 effective. Original refused 0x8041013d, second TLS 1.2 HTTP 200, one peer | 28507223 / 28507967 | 211 / 39297 |
| Private | 217 / 40983 / _070 | 1 effective. Original loopback HTTP 200, one peer. No LAN connection in 18 s | 28538653 / 28539233 | 212 / 38017 |

Both verified 2640741 bytes. Public host validated the announce and peer
handshake. Private peer PID 216 exited 0. DNS ntoa=0. CLI klog captured,
syslog confirmed createApp and EXEC. Remote Play frames 0.5813 and 0.5825
were black (75 and 69 ms old). File diagnostics supplied decoder evidence.
STPP and diagnostics bind still returned 13. Removed test CA, list and
request, checked installed directory and normal restart 1797108763, PID
218, focus 49175, _071. This covers the controlled CA only. Public Internet
trust and clean audio remain unverified. Next check is per-peer request
saturation with a stalled peer.

## 2026-12-12 - Saved torrent peer policy passed after restart on PPSA99456

SPEC section 2, phase 3, test/native-playback from 4a4268e.
See [WSL M7 7.0.273](M7_CAPABILITIES.md) and [TorrServer MatriX.151
and tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
The PS5-specific fixture in app/src/settings.cpp runs the normal serializer
and parser against /download0/movian-policy-test.txt. Use exactly one ASCII
byte in /app0/movian-policy-test.request per launch, without a newline.
Stop the title between launches. Normal settings.txt stays separate.

- C removed the earlier test profile. Confirmed ENOENT in _062.
- S seeded the missing file (PID 208, focus 49175, _063). Saved 2 connections,
  8 requests, 9 seconds and Remove. The setup and restart file captures matched.
- L loaded without seeding (PID 210, focus 57367, _064). Install the private
  descriptor as movian-cache-piece-test.request and start tracker.elf before
  this launch. At 28052226 ms remote-diagnostics.log reported connections=2
  requests=8 block_timeout_ms=9000 retrackers=3 trackers=1 private=1.
  HTTP 200 returned one candidate. Piece zero matched at offset 262143,
  workers_started=1 verified=1, RAM unmap rc=0 at 28052292 ms.
- Removed the descriptor, launched C and verified ENOENT for the profile in
  _065. Removed the policy request and verified both requests absent.
  Normal playlist restart 1797108289, PID 212, focus 8215, _066.

WSL python3 tests/console_playback.py --retracker private verified 2640741
bytes. Final self-check+build passed 21:43:26 local, exit 0. ZIP tested OK.
Both uploads finished done with matching lengths and CRC32 (decimal).
Eboot 8404055 bytes 78488458, descriptor 357 bytes 3427277584.
SHA-256 for build/app

- PPSA99456/eboot.bin 68da4a063517b4337e4c2b6896cbd02489bb4af9078e87c2e4ab3e584d7b457e
- PPSA99456.zip ff57ea80d5f4ea2f8c0e4c3eaa840c7b75f081fe07871cccafef6b59d8cad798

Evidence under E:\ps5-tools\logs\policy-cycle11 (save-, load-, clean-,
normal- and final.bin). Klog empty, syslog confirmed createApp and EXEC.
Remote Play frame 0.5670 was black, age 72 ms. DNS ntoa=0. STPP and
diagnostics bind returned 13, so verification used file diagnostics.
This checks effective limits with one peer. Saturation and UI selection
remain untested here. Next check is controlled HTTPS retracker addition.

## 2026-12-12 - Tracker removal passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from a7ee6d4.
[WSL M7 7.0.273 tracker options](M7_CAPABILITIES.md) and
[TorrServer MatriX.151 and tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
The optional movian-retracker-remove.request in app/src/ui.cpp selects TCP
and Remove for one RAM job. app/src/torrent_peer.cpp checks for zero public
trackers or only the original private loopback endpoint before discovery.
Use the Add fixture procedure below with this filename. Start tracker.elf
only for the private run. Both Python host controls verified 2640741 bytes.

Full self-check+build passed 21:36:40 local, exit 0. ZIP integrity passed.
All four uploads completed with matching sizes and CRC32. Eboot 8403447 bytes
a7bacede, list 32 bytes 18d55532, public 345 bytes 1c433086, private 357 bytes cc481b10.
SHA-256 values for build/app

- PPSA99456/eboot.bin f53c65820a51dce1f6106a1e78855fe869b814462fcabfbc184f14b371424be6
- PPSA99456.zip c2d7b72da467b9b7686294df4a7b9b8b282ee1d119220882519eee94f7351a85

| Descriptor | PID / focus / sandbox | Console result |
| --- | --- | --- |
| Public | 200 / 23 / _057 | At 27638609 ms effective trackers=0 protocols=1 private=0. No announce or peer events. App reported “This torrent has no supported tracker”. |
| Private | 202 / 8215 / _058 | At 27676610 ms effective trackers=1 protocols=1 private=1. Original 48641 returned HTTP 200 with one candidate. Verified 11 pieces and 2640741 bytes at 27677330 ms. |

Private HEVC hardware drain reached 212 frames. Audio drain returned 0
with 250751 submitted and 38017 dropped. Remote Play frames 0.5532 and
0.5544 were black (74 and 65 ms old). Logs and fixtures under
E:\ps5-tools\logs\remove-cycle10. Both test klogs were empty. Syslog
confirmed createApp and EXEC for both, plus private peer exit 0.
Removed both fixture files, confirmed absence and normal playlist restart
1797107902, PID 203, focus 16407, _059. STPP bind still returned 13.
Next check is persisted retracker selection after restart. HTTPS and
desktop mode parity remain open.

## 2026-12-12 - HTTP tracker replacement passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from d864656.
[WSL M7 7.0.273 tracker options](M7_CAPABILITIES.md) and
[TorrServer MatriX.151 and tsynik/torrent v1.2.34 source paths](PORT_LOG.md#2026-12-12--controlled-http-tracker).
In app/src/ui.cpp the optional movian-retracker-replace.request selects
TCP and Replace for one RAM job without changing saved settings.
app/src/torrent_peer.cpp checks the exact loopback set after configure_trackers
and before any announce. Repeat the Add fixture procedure below with this
request filename. Both Python host runs verified 2640741 bytes.

Full self-check+build passed 21:32:31 local, exit 0. ZIP integrity passed.
Uploads completed with matching sizes and CRC32 for eboot (8403335 bytes,
098f1a07), list (32, 18d55532), public (345, 1c433086) and private (357, cc481b10).
SHA-256 values for build/app

- PPSA99456/eboot.bin 0d445ae5b79b5ce28bb4ce06efef0d12e38d15aeceb33b331a685eb1a24a8596
- PPSA99456.zip ffa778472ea7b71be2db95a5f906beaa58ea2cbcd5ad16edcf7c5c2997af1605

| Fixture | PID / focus / sandbox | Sole HTTP listener | 11 pieces verified (ms) | Audio dropped |
| --- | --- | --- | --- | --- |
| Public | 196 / 40983 / _054 | Replacement 48643 | 27393797 | 38017 |
| Private | 198 / 49175 / _055 | Original 48641 | 27436850 | 40065 |

Both diagnostics logs show one effective tracker, one HTTP 200 announce,
one candidate, 2640741 verified bytes and HEVC drain at 211 hardware frames.
Ports follow from the endpoint check and separate test listeners. Remote Play
frames 0.5455 and 0.5471 were black (84 and 80 ms old). Sandbox logs, focus,
CLI klog and syslog under E:\ps5-tools\logs\replace-cycle9. Public klog was
empty. Syslog confirmed createApp, EXEC and peer exits 0 (195 and 197).
Removed both fixture files, confirmed absence and normal playlist restart
1797107663, PID 199, focus 57367, _056. STPP bind still returned 13.
Next check is tracker removal with private announce preservation.
Persisted selection, HTTPS and desktop mode parity remain open.

## 2026-12-12 - HTTP retracker addition passed on PPSA99456

SPEC section 2, phase 3, test/native-playback from d144066.
[WSL M7 7.0.273 injection option](M7_CAPABILITIES.md) and
[TorrServer MatriX.151 and tsynik/torrent v1.2.34 references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
The optional request in app/src/ui.cpp selects TCP and Add for one RAM job.
app/src/torrent.hpp and torrent_peer.cpp route this job through configure_trackers
with a separate list and reject unexpected endpoints before announcing.
Saved settings and normal tracker files are unchanged.

Compile tests/console_http_tracker.c with cc and prospero-clang using
-O2 -Wall -Wextra -Werror for build/tracker-host and build/tracker.elf.
Add -DMOVIAN_PUBLIC for build/tracker-public-host and build/tracker-public.elf.
Run python3 tests/console_playback.py --retracker public or private.
Both host peers served 2640741 matching bytes. Install build/movian-retrackers.txt
and build/movian-playback-test.request (as movian-retracker-add.request)
in /data/homebrew/PPSA99456. Start the corresponding peer before each launch.

Full self-check+build passed 21:28:32 local, exit 0. ZIP integrity passed.
All four uploads completed with matching sizes and CRC32. Eboot 8403207 bytes
950624f8, list 32 bytes 18d55532, public 345 bytes 1c433086, private 357 bytes cc481b10.
SHA-256 values

- eboot.bin 8ad67c5acd254945847c263f966d3dec49231795f822bb4136d131998935db32
- PPSA99456.zip 11fd8d636ff70fe34935c2f02eb5c78b7090f37f1fdfbec9df4c46947d7fdb58

| Descriptor | PID / focus / sandbox | Effective trackers and announces on loopback | 11 pieces verified (ms) |
| --- | --- | --- | --- |
| Public | 191 / 16407 / _051 | 2. Original 48641 failed 0x8041013d, added 48643 returned HTTP 200 and one peer | 27149076 |
| Private | 193 / 24599 / _052 | 1. Only original 48641 returned HTTP 200 and one peer | 27177923 |

Both verified 2640741 bytes. HEVC drained at 212 and 211 hardware frames.
Audio drain logged dropped=38017 and dropped=38529. Remote Play frames
0.5378 and 0.5385 were black (64 and 71 ms old). Sandbox logs, CLI klog,
focus and syslog under E:\ps5-tools\logs\retracker-cycle8. Public klog was
empty. Syslog confirmed createApp, EXEC and peer exits 0 (190 and 192).
Removed both fixture files, verified absence and normal playlist restart
1797107397, PID 194, focus 32791, _053. STPP bind still returned 13.
Next check is replacement and removal with private announce preservation.
HTTPS, persisted selection and desktop mode parity remain open.

## 2026-12-12 - Tracker protocol selection passed on PPSA99456

SPEC section 2, phase 3. Branch test/native-playback from 3c7cbf5.
[Desktop TCP/UDP options](M7_CAPABILITIES.md) and [TorrServer MatriX.151 references](PORT_LOG.md#2026-12-12--controlled-http-tracker).
app/src/ui.cpp applies the requested protocol to one private RAM job
without writing saved settings. This checks worker selection only.
The settings UI and failover after an unsuccessful announce remain untested here.

Run python3 tests/console_playback.py --dual MODE for tcp, udp and both.
Use the existing tracker-host and tracker.elf for tcp and both, and the
UDP builds below for udp. Host clients verified 2640741 bytes per run.
Each generated the identical build/movian-playback-test.request with
HTTP first and UDP second on loopback port 48641. Install as
/data/homebrew/PPSA99456/movian-tracker-MODE.request one at a time,
start the matching peer before launch and remove the request after stop.

Full self-check+build passed 21:23:25 local, exit 0. ZIP CRC passed.
All four uploads done. Local and deployed CRC32 matched for eboot.bin
(8402663 bytes, 07c4c2c5) and each request (446 bytes, f2e0ef20).
SHA-256 values

- eboot.bin cecb41a65866e9639ef2670ded2af22d0d4a7b200b9a1ef6fb276c575ffad555
- PPSA99456.zip cf48a32c1ae626671da03ca9f8c4995ffbcdbd625ec6421614e15654715952de
- request 9afa3113634468b6326a4cdd0c793f367359e9aca4b0bd93fc00ccd86cf0766f

| Mode | PID / focus / sandbox | Effective trackers | Announce in remote-diagnostics.log | All 11 pieces verified (ms) |
| --- | --- | --- | --- | --- |
| TCP (1) | 184 / 49175 / _047 | 1 | 26846770 HTTP 200 | 26847492 |
| UDP (2) | 186 / 57367 / _048 | 1 | 26879463 UDP ok | 26880182 |
| Both (0) | 188 / 23 / _049 | 2 | 26899344 HTTP 200 | 26900062 |

Each run logged one announce, one candidate, 2640741 verified bytes,
211 HEVC hardware frames at drain and audio drops. Audio continuity
remains unverified. Remote Play frames 0.5286, 0.5291 and 0.5296 were
black (64, 63 and 58 ms old). CLI klog and syslog captured under
E:\ps5-tools\logs\protocol-cycle7 alongside the per-mode sandbox logs.
Syslog showed createApp, EXEC and peer PIDs 183, 185 and 187 exiting 0.
Confirmed all three request paths absent. Normal playlist restart
1797107115, PID 189, focus 8215, _050. STPP bind still returned 13.
Next check is additional-tracker injection for public and private fixtures.

## 2026-12-12 - Controlled UDP tracker discovery passed on PPSA99456

SPEC section 2, phase 3. Branch test/native-playback from 3b9d62b.
app/src/ui.cpp accepts the private loopback UDP fixture with RAM and a
compatible protocol setting. Normal discovery and settings are unchanged.
Same [TorrServer references](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Compile tests/console_http_tracker.c with -DMOVIAN_UDP -O2 -Wall -Wextra
-Werror using cc and prospero-clang to build/tracker-udp-host and
build/tracker-udp.elf. Run python3 tests/console_playback.py --udp.
Default HTTP and UDP each verified 2640741 bytes on host, info hash
ef264bd06c6a735e6f6a4e112e810ab94bb29cb3. Install the generated
build/movian-playback-test.request as movian-diagnostics-test.request
in the test title root. Start the fixture before the title. It checks
the connect and started announce, returns one compact endpoint, then
matches the TCP handshake hash and peer ID to the UDP announce.

Full self-check+build passed 21:19:25 local, exit 0. ZIP integrity passed.
Both jobs done. Installed eboot 8401799 bytes CRC32 0997cc9e, request
356 bytes 8d097038 matched. Staged SHA-256 values

- eboot.bin 9025eb007992d8ced9bd94d223286e2dfbe883de074f6664194f39db8952a117
- PPSA99456.zip 9082a2240e3b06218d9b4e0a51ada5490a7d75b9ebfff549858c177ad03c89b1
- tracker-udp.elf 6bf9de34bb3860848fe335f90ea942954dc10404277d4efa3ff222e00555c8f5

PID 181, focus 32791, sandbox _045. DNS ntoa=0, access disabled,
diagnostics file fallback after bind error 13. remote-diagnostics.log
recorded one private tracker, protocols=0 (combined), at 26604412 ms
announce=1 UDP candidates=1 result=ok. First piece at 26604415, first
1920x1080 hardware HEVC frame at 26604554, all 11 pieces verified at
26605136 (2640741 bytes). Automatic diagnostics seek to 3 s, hardware
drain 212 frames, audio submitted=249471 dropped=39297 result=0.
Audio continuity unverified. Remote Play 0.5205 black, age 64 ms.

CLI klog showed only ClearFrameBuffer. Syslog confirmed createApp, EXEC
and peer PID 180 exit_value=0. Removed request, confirmed ENOENT and
ordinary playlist restart at 1797106837, PID 182, focus 40983, _046.
Evidence in E:\ps5-tools\logs\udp-cycle6. Next check is controlled
tracker protocol selection with TCP-only and UDP-only settings.

## 2026-12-12 - Rolling-cache Matroska reached EOF on PPSA99456

SPEC section 2, end of stream. Branch test/native-playback from a2f6dbc.
Reuse the Matroska remux, private descriptor, title paths and
[TorrServer references](PORT_LOG.md#2026-12-12--controlled-http-tracker)
in the cancellation test below. In tests/console_http_tracker.c add
-DMOVIAN_MKV_EOF to the existing -DMOVIAN_MKV build, naming the outputs
build/tracker-mkv-eof-host and build/tracker-mkv-eof.elf. Run python3
tests/console_playback.py --mkv-eof. The peer serves the final partial
piece and waits up to 20 seconds for client close. Use the same
movian-cache-stall-test.request for the eight-slot RAM policy. Press
Circle only after audio drain. Host verified all 2637327 bytes, hash
4d7600b3e0817ee238eae2ab8bb9cb993b7972d4. The original --mkv stall
check passed too. ffprobe counted 180 HEVC and 282 AAC frames.

PID 174 exposed an automatic diagnostics seek to 3 s after 1 s of play.
The sequential peer rejected the request after nine pieces. app/src/ui.cpp
now confines this seek to the diagnostics fixture. PID 176 drained all
frames but reported lost peers when the sender exited after piece 11.
The final fixture stays connected through EOF. Early peer disconnect
can still produce that warning even with enough buffered data to finish.

Full self-check+build passed at 21:15:01 local, exit 0. ZIP integrity
passed. Upload jobs done, installed sizes and CRC32 matched for eboot
(8401671 bytes, fec27a1b), remux and request. Staged SHA-256 values

- eboot.bin 1b65da135403b11ae5b4027587a3153c96b5545cd9b01906975268c6d88e082d
- PPSA99456.zip d595de76a9817dd01d16b67f28b795b182afb3b2c035150b03c9637a9ca6efab
- tracker-mkv-eof.elf 328e001d830dda400e732ec375ce21c45041b266af002bcb5e85eb2ca7cf8fde

PID 178, focus 16407, sandbox _043. DNS ntoa=0, access disabled,
diagnostics file fallback after bind error 13. Tracker HTTP 200, one
peer. Playback began before completion. Times from remote-diagnostics.log

| Monotonic ms | Observation |
| --- | --- |
| 26321088 | First hardware HEVC frame, 1920x1080 |
| 26322952 | 11 verified pieces, 2637327 bytes |
| 26327034 | Hardware drain a=-541478725 b=0 frames=180 |
| 26327102 | Stereo 48 kHz PCM drain submitted=289024 nonzero=288894 dropped=0 result=0 |
| 26329905 | Circle after EOF |
| 26329972 | RAM unmap 2097152 rc=0, joined cancelled=1 cache=0 decoder=0 progressive=0 |

hevc-test-decode.log confirmed PCM EOF 289024 and AudioOut ready=1.
CLI klog captured. Syslog confirmed createApp, EXEC and peer PID 177
exit_value=0. Remote Play frames 0.5114 and 0.5117 were black (53 and
75 ms old). TV picture and audibility unverified. Removed both temporary
files, verified ENOENT and ordinary playlist startup at 1797106553
(PID 179, focus 24599, _044). Evidence in E:\ps5-tools\logs\mkv-eof-cycle5.
Next test: controlled UDP tracker announce and peer connection on PS5.

## 2026-12-12 - Circle cancelled active Matroska rolling-cache playback on PPSA99456

SPEC section 2, cancellation while buffering. Branch test/native-playback
from ada0a5b. The private loopback stall request in app/src/ui.cpp now
also accepts seeded.mkv with eleven 256 KiB pieces (last piece partial).
No change to ordinary playback. Same [TorrServer MatriX.151 references](PORT_LOG.md#2026-12-12--controlled-http-tracker).

Reproduce with ffmpeg -i app/assets/hevc-test.mp4 -c copy -fflags +bitexact
-live 1 -cluster_time_limit 400 build/seeded.mkv. Run python3
tests/console_playback.py --prepare-mkv to generate build/seeded.h.
Compile tests/console_http_tracker.c with -Ibuild -DMOVIAN_MKV -O2
-Wall -Wextra -Werror using cc and prospero-clang to build/tracker-mkv-host
and build/tracker-mkv.elf. The Python check with --mkv verified the bytes,
stall at piece 4 and EOF on close. Default MP4 passed separately.
Upload build/seeded.mkv and build/movian-playback-test.request as
seeded.mkv and movian-cache-stall-test.request in the test title root.
Run the peer before title launch. Info hash 4d7600b3e0817ee238eae2ab8bb9cb993b7972d4.

Full self-check+build passed 21:07:42 local, exit 0. ZIP integrity passed.
All three upload jobs done, installed sizes 8401655, 2637327 and 357 bytes
for eboot, MKV and request respectively. SHA-256 for the staged build

- eboot.bin b948945a371f63366d14dc414e1e0e7d38389c801560d47e79f77c7e2a13e656
- PPSA99456.zip ae02caf2fee199728ac5c4d0fb0f05928535d9f8f86b2432bdcf4993d69562d7

PID 171, focus 49175, sandbox _039. DNS ntoa=0, access disabled,
diagnostics used file fallback after bind error 13. Tracker HTTP 200,
one peer. First hardware HEVC frame 1920x1080 and 48 kHz stereo PCM
before completion. Four verified pieces, zero new bytes over 2005 ms.

| Monotonic ms | remote-diagnostics.log |
| --- | --- |
| 25920596 | Circle cancel decoder=1 |
| 25920612 | playback closed offset=1048576 wait_ms=3417 |
| 25920640 | decoder close complete after 32 frames |
| 25920809 | cancelled piece=4 close_rc=0 |
| 25920813 | unmap bytes=2097152 rc=0, joined cancelled=1 cache=0 decoder=0 progressive=0 attempted=1 |

Circle to join took 217 ms. CLI klog was empty on the test run. Syslog
confirmed createApp, EXEC and peer PID 170 exit_value=0. Diagnostics
disabled at 1797106129. Removed both temporary files and verified ENOENT.
Ordinary playlist restart at 1797106148, PID 172, focus 57367, _040,
klog createApp and EXEC. Remote Play frames 0.4981 and 0.4994 were black
(60 and 68 ms old). Evidence in E:\ps5-tools\logs\mkv-cycle4.
Next check is uninterrupted rolling-cache MKV playback through decoder
and PCM drain at EOF.

## 2026-12-12 - Circle cancelled progressive MP4 during rebuffering on PPSA99456

SPEC section 2, test/native-playback from ccb5f0b. In app/src/ui.cpp
Circle now cancels the pending sequential transfer when the player actually
closes. Dismissing a panel leaves playback alone. player.cpp records decoder
state and torrent_peer.cpp records socket closure. The initial rolling-cache
attempt (_036) verified four pieces but never opened the decoder because
can_start_mkv requires EBML. Next test is active cancellation with a real
Matroska rolling-cache fixture.

Built tests/console_http_tracker.c with cc and prospero-clang using
-DMOVIAN_CACHE_STALL=4 -Wall -Wextra -Werror -O2. WSL build/tracker-rebuffer-host
passed python3 tests/console_playback.py --rebuffer (four pieces then stall
and EOF on close). Ordinary, --stall, --peers, --seek and --corrupt passed.
Same private seeded.mp4 and [TorrServer MatriX.151 references](PORT_LOG.md#2026-12-12--controlled-http-tracker)
as the preceding test. Full self-check+build passed at 21:03:59 local,
exit 0. ZIP integrity passed. Both jobs done, verified installed eboot
8401543 bytes CRC32 3073380211 and movian-diagnostics-test.request
357 bytes CRC32 3427277584.

PID 168, focus 32791, sandbox _037, DNS ntoa=0, access disabled.
TCP bind error 13 selected file diagnostics. HTTP tracker 200, one peer.
First hardware HEVC frame 1920x1080 before completion, stereo PCM 48000 Hz.
download0/remote-diagnostics.log recorded 117 ms from Circle to worker join.

| Time (ms) | Event |
| --- | --- |
| 25669979 | Circle cancel decoder=1 |
| 25669989 | playback closed offset=1048576 wait_ms=1829, interrupted drain after 69 frames, b=-1094995529 |
| 25669993 | decoder close complete |
| 25670087 | cancelled piece=4 close_rc=0 |
| 25670096 | unmap bytes=2654208 rc=0, joined cancelled=1 cache=0 decoder=0 progressive=0 attempted=1 |

CLI klog recorded peer PID 167 exit_value=0. Diagnostics stopped at
1797105878. Removed both temporary requests after their respective runs
and verified ENOENT. Ordinary playlist startup at 1797105886 on PID 169
(_038), focus 40983. Syslog captured createApp and EXEC for both launches.
Remote Play frames 0.4899 (42 ms) and 0.4909 (51 ms) were black.
Logs and binaries are in E:\ps5-tools\logs\rebuffer-cycle3.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot | cf70cbba4c724f73fc3fd89cad9aea878e9d89d22b09b321b1f9de09b2f6f197 |
| Prebuild ZIP | ced66245b0ea9f1dae31d55619ac66bb075f5a947609d438222d3af21fd9fe5b |
| Tested eboot | b8cb27b17fa0b89b1e4aa862fb820debd8f92c3be26010313e4190a2a1aa4062 |
| Tested ZIP | 5f454849120fcd494ec770d1e7f62b78ee9e02b22c02e622823e3961e79c78f3 |

## 2026-12-12 - Circle cancelled a stalled torrent before playback on PPSA99456

SPEC section 2, test/native-playback at 85988a9 plus this change.
The separate movian-cache-stall-test.request selects private seeded.mp4
in app/src/ui.cpp. The stall probe in app/src/torrent.hpp and
torrent_peer.cpp uses eight RAM slots and a 30 s block timeout for this
transfer only. torrent_stream.cpp records the unmap result. No settings
changed. See [tracker references](PORT_LOG.md#2026-12-12--controlled-http-tracker)
for TorrServer MatriX.151 server/go.mod and tsynik/torrent v1.2.34
tracker/http.go and peer_protocol/handshake.go.

Built tests/console_http_tracker.c with cc and prospero-clang using
-DMOVIAN_CACHE_STALL -O2 -Wall -Wextra -Werror. The peer sends piece 0
and withholds piece 1 while draining requests. WSL python3
tests/console_playback.py --stall verified the first piece, an open
stalled connection and EOF on client close. Ordinary, --peers, --seek
and --corrupt controls passed. Info hash ef264bd06c6a735e6f6a4e112e810ab94bb29cb3.
Full self-check+build passed at 20:57:06 local, exit 0. ZIP integrity
passed. Both upload jobs finished done. Installed eboot (8401191 bytes)
and request (357 bytes) matched CRC32 4060489422 and 3427277584.

PID 163, focus 8215, sandbox _034, DNS ntoa=0, access disabled.
TCP bind errno 13 selected file diagnostics. In download0/remote-diagnostics.log
the HTTP tracker returned 200 and one candidate. Preload required two
pieces. One worker stayed at 262144 verified bytes across three consecutive
two-second windows with no further progress.

| Time (ms) | Observation |
| --- | --- |
| 25286796 | Remote Play Circle reached the UI with cache=1 decoder=0 |
| 25286844 | Discovery ended with one worker and one verified piece |
| 25286983 | Cancelled piece 1, socket close_rc=0 |
| 25286996 | Unmapped 2097152 bytes rc=0, joined cancelled=1 cache=0 decoder=0 progressive=0 attempted=0 |

Cleanup took 200 ms from UI input. Peer PID 162 exited. Diagnostics
stopped at 1797105491. Removed the request, verified ENOENT and observed
ordinary playlist startup at 1797105522 on PID 164 (_035), focus 16407.
The first CLI klog was empty, the second included focus events. Syslog
confirmed createApp and EXEC for both. Remote Play frames 0.4782 (78 ms)
and 0.4787 (59 ms) were black. Evidence and binaries are in
E:\ps5-tools\logs\stall-cycle2. The decoder never started. Next test
is cancellation during rebuffering with an already active decoder.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot | adced1b39658567ba8b0aa6631604a41d746ed4a6b72122b7382f18e11d89260 |
| Prebuild ZIP | c5d13ececda8ea6beedadb382783dfd966ffaa10916d98fa798b3f2e86ef069c |
| Tested eboot | cf70cbba4c724f73fc3fd89cad9aea878e9d89d22b09b321b1f9de09b2f6f197 |
| Tested ZIP | 610a754fbba8394f79944a643ea0b15ab53bc93294c86f0a18d20f4bcafbc2b3 |
| tracker-stall.elf | e6c241f7a1b649958cacea9aa70a667f49e8e50cf06bd609e668db7214ea012a |

## 2026-12-12 - Complementary torrent peers passed on PPSA99456

SPEC section 2, test/native-playback at a0eabec plus the pending seek
and peer changes. The opt-in movian-cache-peers-test.request in
app/src/ui.cpp selects the private seeded.mp4 descriptor. The probe in
app/src/torrent.hpp and torrent_peer.cpp uses two workers and the default
eight RAM slots. Each worker returns after its first verified piece.
Only after both exit does the probe read across the boundary, so the
read cannot steer piece selection. No saved options change.

Built tests/console_http_tracker.c with -DMOVIAN_CACHE_PEERS using cc
and prospero-clang with -Wall -Wextra -Werror -O2. The two loopback
endpoints use distinct peer IDs and disjoint even and odd bitfields.
See [tracker references](PORT_LOG.md#2026-12-12--controlled-http-tracker)
for TorrServer MatriX.151 server/go.mod and tsynik/torrent v1.2.34
tracker/http.go and peer_protocol/handshake.go. WSL python3
tests/console_playback.py --peers checked both pieces and confirmed
the even peer rejected a request for piece 1 (exit 13). Ordinary,
--corrupt and --seek controls passed. Info hash
ef264bd06c6a735e6f6a4e112e810ab94bb29cb3. Full self-check+build passed
20:52:41 local, exit 0. ZIP integrity passed. Both uploads finished
done. Installed CRC32 matched 3283500090 (8400663-byte eboot) and
3427277584 (357-byte request).

PID 160, focus 57367, sandbox _032, DNS ntoa=0, access disabled.
TCP bind errno 13 selected file diagnostics until shutdown at 1797105219.
In download0/remote-diagnostics.log the HTTP announce returned 200 with
two candidates at 25006550 ms. At 25006552 ms, 127.0.0.1:48642 supplied
piece 0 and 127.0.0.1:48643 supplied piece 1, each 262144 bytes.
At 25006600 ms workers_started=2 verified=2 and the read at offset
262143 returned E2 CA (bytes=2 match=1). This proves scheduling and
RAM readback for two pieces. Multi-peer playback remains untested.

Removed the request, confirmed ENOENT and observed ordinary startup at
1797105238 on PID 161 (_033), focus 23. Both CLI klogs were empty.
Syslog confirmed createApp and EXEC for both launches. Remote Play frames
0.4686 and 0.4698 were black at 63 ms each. Filtered logs and binaries
are in E:\ps5-tools\logs\peers-cycle1. Next test is cancellation while
buffering against a stalled peer.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot | 961d1e3e62aaad6f36544ce4dce7a7266402bbe230000de3e9ae0852e11b9c28 |
| Prebuild ZIP | d8a7ec114e7224f18c55d34377062dbae9ba03c679863e73588975a67a502d2b |
| Tested eboot | adced1b39658567ba8b0aa6631604a41d746ed4a6b72122b7382f18e11d89260 |
| Tested ZIP | 29b5e8b761b73a2caa32e0ba29fb590125f5b4bc089e36bfc90afcf09bcbaf54 |
| tracker-peers.elf | 54aa192d7ce26a76be1b00721d6bd9672f2c0484cef719f1105871bc07427168 |

## 2026-12-12 - Seek and RAM cache eviction passed on PPSA99456

SPEC section 2, test/native-playback at a0eabec plus this change.
The opt-in movian-cache-seek-test.request selects the private seeded.mp4
fixture in app/src/ui.cpp. The probe in app/src/torrent.hpp and
app/src/torrent_peer.cpp uses the default eight RAM slots and drives
demand with VerifiedFile reads. No saved cache settings change.
Next test is complementary pieces from two peers.

Built tests/console_http_tracker.c with -DMOVIAN_CACHE_SEEK using cc
(build/tracker-seek-host) and prospero-clang (build/tracker-seek.elf).
The peer checks every request in order 0, 1, 8, 0. See the existing
[tracker references](PORT_LOG.md#2026-12-12--controlled-http-tracker)
for TorrServer MatriX.151 server/go.mod and tsynik/torrent v1.2.34
tracker/http.go and peer_protocol/handshake.go. WSL python3
tests/console_playback.py --seek checked every returned block. The
ordinary and --corrupt controls also passed. Info hash
ef264bd06c6a735e6f6a4e112e810ab94bb29cb3. Full self-check+build passed
20:25:41 local, exit 0. ZIP integrity passed. Both upload jobs finished
done. Installed CRC32 values matched 3628383781 (8400055-byte eboot)
and 3427277584 (357-byte request).

PID 157, focus 40983, sandbox _030, DNS ntoa=0, access disabled.
TCP bind errno 13 left diagnostics on file until automatic shutdown
at 1797103595. In download0/remote-diagnostics.log the HTTP tracker
returned 200 with one candidate. RAM capacity was 2097152 bytes.

| Time (ms) | Verified piece | Read result |
| --- | --- | --- |
| 23382080 | 0 | Offset 262144 waiting, zero bytes |
| 23382082 | 1 | Offset 262143 returned E2 CA across the boundary, offset 2097152 waiting |
| 23382082 | 8 | Offset 2097152 returned 8B, evicted offset 262143 waiting with zero bytes |
| 23382083 | 0 again | Offset 262143 returned E2 CA again |

All six checks logged match=1. One worker verified four pieces.
Removed the request, confirmed ENOENT and verified ordinary startup
at 1797103608 on PID 158 (_031), focus 49175. CLI klog was empty
then showed only a ShellUI line. Syslog confirmed createApp and EXEC
for both PIDs. Remote Play frames 0.4165 and 0.4175 were black at
56 and 47 ms. This checks cache reads only. Logs and artifacts are in
E:\ps5-tools\logs\seek13.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot | 6e80760dcba4a08b1d4ec92069fd9c875c8e17196160c970b2dfcd1e8aafa26b |
| Prebuild ZIP | eca243f380afde6893b83094ea396840890161486ef0223785d74bcf27e78f57 |
| Tested eboot | 961d1e3e62aaad6f36544ce4dce7a7266402bbe230000de3e9ae0852e11b9c28 |
| Tested ZIP | d8a7ec114e7224f18c55d34377062dbae9ba03c679863e73588975a67a502d2b |
| tracker-seek.elf | 2d45769c37e6de693b22b8111cddacfcd6bedf3108b45553f50b07b55ffe040d |

## 2026-12-12 - Rolling RAM cache rejected corrupt piece zero on PPSA99456

SPEC section 2 hash verification passed on test/native-playback at 5c31d37
plus this change. In app/src/ui.cpp, torrent.hpp and torrent_peer.cpp,
the separate movian-cache-piece-test.request selects a one-piece rolling
cache test for the private seeded MP4. Only this test reads the final byte
before releasing a rejected slot or after publishing a clean slot, since
a read updates cache demand. Normal transfer selection stays unchanged.
The next cache test is a distant seek with eviction and re-request.

Both WSL runs of python3 tests/console_playback.py (with --corrupt and
without) passed using the [seeded fixture](PORT_LOG.md#2026-12-12--seeded-hevc-playback)
and the peer binaries described below. Info hash ef264bd06c6a735e6f6a4e112e810ab94bb29cb3.
Full self-check+build passed at 20:21:08 local, exit 0. ZIP integrity
passed. Both upload jobs finished done. Installed eboot CRC32 187662419
(8398695 bytes), descriptor CRC32 3427277584 (357 bytes).

Both launches used HTTP 200, one candidate, eight 262144-byte RAM slots,
DNS ntoa=0 and access disabled. TCP 42001 bind returned errno 13.
File diagnostics switched off after 12 seconds on each run.

| Peer | PID and sandbox | remote-diagnostics.log at offset 262143 | Verified pieces |
| --- | --- | --- | --- |
| tracker-corrupt.elf | 152 / _027 | 23103015 ms, piece hash, waiting=1 read_bytes=0 match=0 | 0 |
| tracker.elf | 154 / _028 | 23130992 ms, published, waiting=0 read_bytes=1 match=1 | 1 |

The corrupt peer exited after flipping the low bit. Its retry returned
errno 61 after the rejection. Removed the request, checked ENOENT and
confirmed normal startup at 1797103351 on PID 155 (_029), focus 32791.
CLI and API klog were empty. Syslog confirmed createApp and EXEC for
all three PIDs. Remote Play frames 0.4079, 0.4085 and 0.4095 were black
at 51, 49 and 48 ms. No playback claim for this probe. Evidence and
binaries are under E:\ps5-tools\logs\cache12.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot.bin | 32e95124f2a41bcc77e03b8254471b980d0669c4115d4ef0fd75e97b6c7849d9 |
| Prebuild ZIP | fb4679c1a308d891eb5e34cba90e4f0b292a45afb7a2e63d3963ac51e3f79e8f |
| eboot.bin | 6e80760dcba4a08b1d4ec92069fd9c875c8e17196160c970b2dfcd1e8aafa26b |
| PPSA99456.zip | 8a01a10083214649480538fce403db441fb5c3eb7068327f91c2df90e0f7f479 |

## 2026-12-12 - Corrupt first torrent piece rejected on PPSA99456

SPEC section 2 hash verification passed for the contiguous RAM reader on
test/native-playback, b5ef589 plus this change. The rolling cache needs
its own console test. This uses the [seeded HEVC fixture](PORT_LOG.md#2026-12-12--seeded-hevc-playback)
and its existing TorrServer MatriX.151 / tsynik/torrent v1.2.34 references.

Compile tests/console_http_tracker.c with -DMOVIAN_CORRUPT_FIRST_PIECE
using cc for build/tracker-corrupt-host and prospero-clang for
build/tracker-corrupt.elf. Run python3 tests/console_playback.py --corrupt
and repeat without the flag using the ordinary tracker-host. Both passed.
The negative test checked every byte through offset 262143, where the
peer flipped the low bit, then disconnected (peer exit 13 on the next
request wait). Clean transfer matched 2,640,741 bytes. Both used info hash
ef264bd06c6a735e6f6a4e112e810ab94bb29cb3. Full self-check+build passed
20:16:18 local, exit 0. ZIP integrity passed. Both uploads finished done.
Installed eboot CRC32 2974736527 (8,398,199 bytes), unchanged descriptor
CRC32 3427277584 (357 bytes) as movian-diagnostics-test.request.

* PID 147 (_024), corrupt peer, start 1797103004. HTTP 200, one candidate,
  RAM 2,654,208 bytes. At 22803735 ms remote-diagnostics.log recorded
  `hash rejection piece=0 offset=0 waiting=1 read_bytes=0`. The one-byte
  read in app/src/torrent_peer.cpp ran before finish(false) could mask
  access. The title logged an invalid hash without opening playback.
* PID 149 (_025), clean peer, same binary and request, start 1797103034.
  First verified piece 262144 bytes, first HEVC hardware frame at
  22833519 ms before completion, 11 verified pieces at 22834097 ms,
  picture after 3 s seek at frame 32. Audio drain reported 40065 drops.
  Both runs used file fallback (42001 bind errno 13), DNS ntoa=0,
  access disabled. Direct LAN diagnostics remains open.
* Removed the descriptor, verified ENOENT and normal startup at 1797103054
  on PID 150 (_026), focus 8215. CLI klog showed splash activity.
  Syslog confirmed createApp and EXEC for all three launches. Remote Play
  frames 0.3988, 0.3998 and 0.4002 were black at 91, 103 and 90 ms.
  Logs and test binaries are under E:\ps5-tools\logs\hash11.

| Artifact | SHA-256 |
| --- | --- |
| Prebuild eboot.bin | `28be7cf929b38ce570e13855dc64630c7986dd12de40c6c2ccb4e6330dc540dd` |
| Prebuild ZIP | `72e76da9f175db31292470ba34809228cf33d78a0fa339e14f2fcfee71ae527b` |
| eboot.bin | `32e95124f2a41bcc77e03b8254471b980d0669c4115d4ef0fd75e97b6c7849d9` |
| PPSA99456.zip | `7d9374a2e745273e2c335cb8b7e5f79a043b35d559342d9a99ae48ab31b580ab` |
| tracker-corrupt.elf | `a75f4051162b112be85732521beb397c9bd067a4d8ea936932b530e35a2e5f83` |

## 2026-12-12 - Diagnostics host race fixed and post-DNS bind tested

On `test/native-playback` at `46a4eb2` plus the working changes, the
cycle 9 recheck failed at tests/diagnostics.cpp:119. The worker can log
its connection after the test marker. Waiting for the body to end with
that marker could time out on a complete keep-alive response. The test
now reads Content-Length and checks the marker within each response.
It passed 60 consecutive WSL runs. Full self-check+build passed at
20:09:21 local, exit 0. Prebuild hashes are in the paired run below.

The seeded startup hook moved from ui::load to screen.cpp after the DNS
probe (ui.cpp and ui.hpp). All three uploads finished done. Installed
eboot matched 8,398,103 bytes and CRC32 1354731927. The same descriptor
and peer request as below matched CRC32 3427277584 and 622863568.

* Direct run, PPSA99456 PID 140, sandbox _020. At 22399393 ms the log
  records DNS ntoa=0 followed by TCP bind error 13. GET on 42001 timed
  out. Access remained disabled. The pre-existing access request reported
  consumed. File fallback captured 2,654,208 RAM bytes, first hardware
  frame before completion, 11 verified pieces, seek to 3 s and picture
  at frame 32. Capture ran from 1797102600 to 1797102612.
* A PowerShell listener timed out on the first paired attempt (_021).
  Retesting with tests/diagnostics_outbound.py on PID 144 (_022) gave
  HTTP 200 at 0.25 and 2.25 s, 1 then 11 verified pieces (2,640,741
  bytes), successful 3 s seek, picture at frame 32 and EOF at 12.063 s.
* Removed both diagnostics requests and verified PID 145 (_023), focus
  49175, normal startup at 1797102769 without another fixture. Klog
  showed VM stats. Syslog confirmed createApp and EXEC for 144 and 145.
  Remote Play frames 0.3859, 0.3905 and 0.3912 were black at 85, 79 and
  102 ms. Logs and staged binary are under E:\ps5-tools\logs\diag10.

Direct listener acceptance remains open. DNS ordering alone did not
resolve bind denial. Next check the supported title networking API for
inbound TCP before repeating the listener and closure test.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `28be7cf929b38ce570e13855dc64630c7986dd12de40c6c2ccb4e6330dc540dd` |
| PPSA99456.zip | `e929ce2056aa15ff0c68dc3514e7d14d41982a43936e80964ff11f7d8d9350f6` |

## 2026-12-12 - Paired LAN diagnostics and timed disconnect passed

On `test/native-playback` at `46a4eb2` plus the working changes, the
[desktop M7 7.0.273 live log](M7_CAPABILITIES.md#10-http-control-and-remote)
was tested over a PS5-initiated TCP connection. The previous bind failure
occurred before the title-access probe. This test leaves access disabled.
**Direct inbound diagnostics on the console remains open.** The PC accepts
one connection and the title serves HTTP on it. EOF proves session closure,
not closure of a console listener.

To reproduce, use the [seeded HEVC peer and descriptor](PORT_LOG.md#2026-12-12--seeded-hevc-playback)
as below. Beside `movian-diagnostics-test.request`, place
`movian-diagnostics-peer.request` containing exactly three LF-terminated
lines with `PPSA99456`, a private numeric PC IPv4 address and `42001`.
Run `python tests/diagnostics_outbound.py <PC-IP> <PS5-IP>` before sending
the single-use peer and launching. Remove both files after the run.
No settings change is required with diagnostics off and the fixture defaults.

Full self-check and build exited 0 at 20:04:56 local. Host tests verified
two successive GETs, rejection of a non-LAN address and EOF on disable.
All three upload jobs finished done. Installed eboot was 8,397,991 bytes,
CRC32 3707384465. Peer request and descriptor matched CRC32 622863568
and 3427277584. Prebuild SHA-256 was
`d64e106910e2aa6d98a1c1d0de389d725b0b6776cee61b009b37a97372a1b4db`
for eboot and `ae16efcd50b5423adcfdcb8e7ed128d8c4efe4f69f41d2880d65afcb3865683a` for ZIP.

PPSA99456 PID 137 (focus 8215, sandbox `_018`) served HTTP 200 on
`GET /api/logfile/0` at 0.266 and 2.266 seconds. The snapshots showed
2,654,208 RAM bytes, 1 then 11 verified pieces (2,640,741 bytes total),
a successful 3-second seek and post-seek picture at frame 32. The client
received EOF at 12.032 seconds. App start and disable were 1797102345
and 1797102357. After removing both requests, PID 138 (focus 16407,
`_019`) started at 1797102383 without another seeded run. Both launches
reported DNS ntoa=0, access disabled and STPP bind error 13. CLI klog
was empty. Syslog confirmed createApp and EXEC for both. Remote Play
frames 0.3785 and 0.3792 were black at 78 and 88 ms. Evidence is in
`E:\ps5-tools\logs\diag9\`, including `live.txt` and both helper log tails.
Next, test direct diagnostics binding after network initialization separately.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `9dd127c9a54de6b20013d1c7abd842e9291dd111ca3a505810a0539a7b9ff968` |
| PPSA99456.zip | `7b2cb776b52819f3fc99da3fc5d3100a7d02e32ed72b9bab7a5dab3590ea57c9` |

## 2026-12-12 - Seeded diagnostics fallback passed, LAN bind denied

On `test/native-playback` at `46a4eb2` plus this change, `app/src/ui.cpp`
shows the correct diagnostics port (42001) and accepts the existing
[seeded HEVC fixture](PORT_LOG.md#2026-12-12--seeded-hevc-playback)
under the separate name `/app0/movian-diagnostics-test.request`.
With diagnostics initially off, this starts a 12-second capture, requests
a seek to 3 seconds once progressive playback reaches 1 second and the
file is seekable, then turns capture off without saving settings.
Remove the descriptor after testing. `app/src/torrent_peer.cpp` records
the first and last verified pieces of contiguous transfers.

Full self-check and build exited 0 at 19:59:35 local. On host,
`tests/diagnostics.cpp` checked identical responses from GET
`/api/logfile/0` and its download variant, listener state and refused
reconnect after disable. Both PS5Upload jobs finished with status done.
Eboot matched at 8,397,079 bytes, CRC32 2022326673, and the 357-byte
descriptor matched CRC32 3427277584. The peer and descriptor SHA-256
matched the seeded fixture above.

**Console LAN acceptance remains open.** PID 134 (app 57367, sandbox
`_016`) reported `TCP startup failed at bind error=13`. HTTP polling
timed out. No listener opened, so a LAN read and subsequent closure
remain unverified. Title access was off and DNS returned ntoa=0.

The fallback `remote-diagnostics.log` showed tracker HTTP 200, one
candidate, RAM allocation 2,654,208 bytes, first hardware picture before
completion, then 11 verified pieces totaling 2,640,741 bytes.
`input seek complete` reported a=3 b=0 at 21841387 ms and
`torrent picture after seek` followed at 21841412 ms (frame 32).
Audio drain reported 250239 submitted and 38529 dropped. This run
does not establish uninterrupted audio. The app log showed capture
start at 1797102041 and disable at 1797102053.

After descriptor removal PID 135 (app 23, sandbox `_017`) started at
1797102071 without a new test or capture. The fallback stayed at
1,977 bytes with mtime 1797102047. Syslog confirmed createApp and EXEC
for both launches. CLI klog gave no launch evidence. Remote Play frames
0.3687 and 0.3693 were black at 86 and 75 ms. Evidence is under
`E:\ps5-tools\logs\diag8\`. Next, verify a permitted LAN diagnostics
transport with the same fixture and check closure from the client.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `d64e106910e2aa6d98a1c1d0de389d725b0b6776cee61b009b37a97372a1b4db` |
| PPSA99456.zip | `5a94f9c56e52607f9f8e40bc1305c0e4fa64deccb2ef118659356aedd2b9a66e` |

## 2026-12-12 - Remote framebuffer fixture passed on PPSA99456

On `test/native-playback` at `2edcd52` plus this change, `app/src/screen.cpp`
and `screen.hpp` share the row-based PPM writer with host preview.
An optional `/app0/movian-pixels.request` selects a fixed Canvas scene
for flip 1. After successful submission and vblank the title saves the
same CPU frame to `/download0/movian-pixels.ppm` and redraws the UI on
the next tick. The marker applies on every launch until removed.

Full self-check and build exited 0 at 19:54:33 local. PS5Upload completed
both uploads. Eboot matched at 8,396,423 bytes and CRC32 `32ab4983`.
Syslog showed createApp and EXEC for PID 131 (app 40983, sandbox `_014`).
CLI klog was empty. Startup and PPM mtime both recorded 1797101716.
The bulk download rejected the sandbox path, so FTP retrieved the
6,220,817-byte file. Run `python3 tests/framebuffer.py movian-pixels.ppm`
on the copy. All 2,073,600 RGB pixels matched the independent raster.
Flipping the final bit in memory correctly failed at (1919, 1079), blue.

Remote Play frame 0.3586 was black at 106 ms. This separate capture path
tests compositor pixels only. Scanout, HDMI, video content and STPP
screenshot transport remain unverified. After deleting the test PPM and
marker, PID 132 (app 49175, sandbox `_015`) logged startup at 1797101765
and produced no PPM. DNS returned ntoa=0 and title access stayed off.
STPP bind still returned errno 13. Next test is remote diagnostics during
a controlled torrent run, including listener shutdown.

Evidence lives in `E:\ps5-tools\logs\pixels-cycle7\`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `ee2b9500487b352f376fb26103a10deeb39de5064c9ea9eef5a310ea136e4029` |
| PPSA99456.zip | `c7ef9a3cad0f2fa1a3f687cc28876ad0eb2f0135281262570350b35b7e83f6ff` |
| movian-pixels.ppm | `d0aeb3345378e2a9992669c9a8f1f5bbcae6678be1d4874f9325dead62a285dd` |

## 2026-12-12 - STPP reconnect during playback passed on PPSA99456

On `test/native-playback` at `7128aab` plus this change, the new
`tests/stpp_server.cpp` regression reproduced a collision after a fresh
client exported the same list. Each connection started at 1.
`app/src/stpp.cpp` now allocates process-wide IDs without wrapping and
keeps lookup tables private to each connection. The regression passed.
A title restart still requires discarding all client handles.

Full self-check and build exited 0 at 19:48:45 local. Seven protocol tests
passed under Windows and WSL. PS5Upload completed the eboot upload and
console size and CRC32 matched (8,394,599 bytes, 9bbfaedf). FTP supplied
the cycle 3 H.264 fixture and one-shot request. On PID 128 the client
expected immediate progress but the reconnect snapshot was cached at 1 s.
The revised client checks the first pushed advance against elapsed time
(0.8 s tolerance), then requires another second of progress.

With `MOVIAN_STPP_MODE=lifecycle`, `tests/stpp_outbound.py` disconnected
at 1.067 s on PID 129 (app 24599, sandbox `_012`). After re-exporting
logbuffer, old reference 14 (sequence 14) returned void and fresh reference
40 returned sequence 20. Restored media subscriptions reported video/play
at the cached 1.067 s, then 4.200 s after 3.187 s elapsed and 5.300 s before
Stop cleared the media type. One decoder run recorded 161 hardware frames
in 5,339 ms, stereo PCM at 48 kHz and close complete.

CLI klog showed only Shell UI output. Syslog captured createApp and EXEC
for PID 129. Remote Play frame 0.3503 was black at 86 ms. TV picture and
audible continuity remain unverified. After byte comparison and fixture
removal, control PID 130 (app 32791, `_013`) made no connection before
RELEASE (exit 0). Title access stayed disabled. Direct bind still failed
with errno 13. Evidence is in `E:\ps5-tools\logs\lifecycle-cycle6\`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `5ee362a8cebde6733e705e61b92be1d7deac992cd32d202dcf1c315ac3431e39` |
| PPSA99456.zip | `5d049e6d8c36f4b46bc65b52053cd14a4e33efcceb3b2c71394ecea641285379` |

Next STPP test is remote pixel inspection against a known rendered fixture.

## 2026-12-12 - STPP fixture artwork and cancellation passed on PPSA99456

On `test/native-playback` at `de983e3` plus this change, the WSL M7 7.0.273
[reference ELF](STPP_ARTIFACT_FINDINGS.md) ran headless from
`build/stpp4/m7/usr/bin/showtime`. Opcode 9 with ID, flags 0, width and height
512 (four LE32 fields), then the raw local icon URI returned opcode 10,
the ID, `ffffffff0000000100` and the original PNG. Dimensions came from IHDR.
The M7 completion routine at 0x11b410 skips cancelled replies and uses
opcode 11 for errors. Cancellation on M7 was inspected statically.

`app/src/stpp.cpp` serves only `movian:icon` from the packaged icon. Requests
are bounded to 32 per connection. Opcode 12 cancels a pending ID before
the reply is queued after 40 ms. Resizing, arbitrary URLs, plugin artwork
and cancellation after queuing are outside this test. The first host test
with separate writes missed the cancellation window. Both tests now send
the request and cancel frames in one write. `tests/stpp_server.cpp` also
checks rejection of a URI with a trailing NUL.

Full self-check and build exited 0 at 19:43:24 local. Seven protocol tests
also passed on Windows. PS5Upload completed the eboot upload and console
size and CRC32 matched (8,394,567 bytes, e84a99a0). FTP supplied the one-shot
bridge request after the helper refused a sandbox upload. On PID 126,
app 23, sandbox `_009`, `MOVIAN_STPP_MODE=artwork` in `tests/stpp_outbound.py`
cancelled 41, received 42, observed 250 ms of silence and reused 41.
Both replies matched the 512x512 PNG byte for byte (4,233 bytes, SHA-256
`c2c9504068862ab02aa128b0917aaae306197b92fca21f84aa769ccd4600b786`).

CLI klog was empty. Syslog captured createApp and EXEC for PID 126.
Remote Play frame 0.3384 was black at 106 ms. Display remains unverified.
Control PID 127, app 8215, sandbox `_010`, made no second connection before
RELEASE (exit 0). Both launches had title access disabled and bind errno 13.
Evidence and staged eboot are in `E:\ps5-tools\logs\artwork-cycle5\`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `7bf2f8bacb3f608f485400edd484c8d013e8af3233148303048c431635e530d9` |
| PPSA99456.zip | `4a4d9aeb0251d4e794bcbfc20eac2de5ca4da4897b582a0d0263005aaa5d6cac` |

Next STPP test is reconnecting during playback, rejecting stale references
and restoring subscriptions.

## 2026-12-12 - STPP live log buffer passed on PPSA99456

On `test/native-playback` at `088b472` plus this change, `app/src/ui_stpp.inc`
records page transitions in the diagnostics ring. Each log entry exposes its
session sequence as a decimal string to preserve all 64 bits. This extends
the [M7 log model](REMOTE_CONTROL_STPP.md). Prefix PS5 and severity 1 remain
fixed. Other severity levels and recovery after ring eviction are untested.

With `MOVIAN_STPP_MODE=logs`, `tests/stpp_outbound.py` subscribed directly
over the outbound socket on PID 124 (app 49175, sandbox `_007`). Opening
Plugins pushed a new child with sequence 16, prefix PS5, severity 1 and
message `20443707 [stpp] page url=movian:plugins`. The client unsubscribed
from logs, verified Home then Plugins through the page subscription, closed
TCP and accepted a new connection from the same title. The new snapshot
ended at 18. Reading its children recovered Home at 17 and the original
Plugins entry at 16. Back restored Home.

The previous PID consumed the first request before shutdown. The first
PID 124 attempt also failed the field check. The passing run used a 600 ms
startup wait before subscribing. The control relaunch (PID 125, app 57367,
`_008`) made no connection before bridge release. Both launches reported
title access disabled. Direct bind still failed with errno 13.

Full self-check and build exited 0 at 19:35:14 local. Seven protocol tests
passed on Windows and WSL. PS5Upload completed the upload and FTP readback
matched all 8,387,479 bytes. CLI klog was empty. Syslog captured createApp
and EXEC for PID 124. Remote Play frame `0.3248` was black at 89 ms.
Evidence is in `E:\ps5-tools\logs\logbuffer-cycle4\`, including `bridge.log`,
`movian-dns.txt`, `movian-ps5.log` and `syslog.txt`.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `0e2b9dddbccbe2546a1446cbc52196cb0f17eb82a3571e38666430c983c47342` |
| PPSA99456.zip | `5e33a4e98b5d129f9ee152112677825eab1be7ffeb5ea2687651ecac2a1037b4` |

Next STPP test is remote artwork retrieval and cancellation.

## 2026-12-12 - STPP remote playback and seek passed on PPSA99456

On `test/native-playback` at `95c816f` plus this change, `app/src/ui_stpp.inc`
exposes `media/current/audioStream` as the decoder stream index (-1 when idle).
This PS5 extension uses the existing decoder selection path for active,
non-progressive playback. Desktop client compatibility and torrent track
switching remain unverified.

With `MOVIAN_STPP_MODE=playback`, `tests/stpp_outbound.py` opened
`movian:title` then `/download0/cycle3-dual.mp4` through the browser on
PID 122 (app 32791, sandbox `_005`). The 18-second fixture contains 720p30
H.264 testsrc2 and stereo AAC at 440 and 880 Hz. The remote client observed
stream 1 at 0.433 s, selected stream 2, then sent SeekBackward at 2.567 s.
The pushed position returned to 0.167 s and advanced to 1.267 s with stream 2.
Stop cleared the media type and returned the stream index to -1.

`hevc-test-decode.log` recorded 117 hardware frames, 1280x720 H.264,
stream 2 selection, 1,024 frames of stereo 48 kHz PCM both before and after
selection, and close complete. Remote Play frame `0.3129` was black at 81 ms.
TV picture and audible output remain unverified. CLI klog was empty.
Syslog recorded createApp and EXEC on both launches.

The full self-check and build exited 0 at 19:29:36 local time. Seven Python
protocol tests passed. PS5Upload completed the binary upload and FTP readback
matched all 8,386,871 bytes. The sandbox refused the fixture upload via
PS5Upload, so FTP supplied the clip and one-shot bridge request. After the test
the clip was removed. Control PID 123 (app 40983, `_006`) ran without a second
connection. Both launches had title access disabled. SHA-256 of resume.txt
and settings.txt matched before playback, after Stop and after relaunch.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `2387f939b135de8ca562eb08f8287991d2f7d9926bc86186d8a86a4c4a2fe93c` |
| PPSA99456.zip | `30cee70f2378bb6a6a12e06a9ed6e864c1272a314a27036705d97b2d7bcafcd2` |
| cycle3-dual.mp4 | `6cb998f6845b179c7dc67f1ceba818cbb27d6e6a8a71c590873ddc7494e7e9be` |

Evidence and fixture are in `E:\ps5-tools\logs\media-cycle3\`. Direct bind
still reports errno 13. The next STPP acceptance test is the live log buffer.

## 2026-12-12 - STPP outbound dropdown passed on PPSA99456

On `test/native-playback` at `17066ea` plus this change, the settings model
publishes the focused row and a read-only dropdown `preview` (-1 when closed).
The preview reflects the local highlight. The committed choice remains
available through `value`, `current/title` and the selected child of `options`.

With `MOVIAN_STPP_MODE=dropdown`, the Windows client in
`tests/stpp_outbound.py` opened `settings:languages` on PID 120 (sandbox
`_003`). It used Down and Activate to operate Time format through the local
menu handlers. All three committed properties changed from 24 Hour to
12 Hour. The next preview reached 24 Hour, then Back closed the dropdown.
Fresh subscriptions still returned 12 Hour and index 1. Activating 24 Hour
again restored the original selection. The bridge logged
`PASS dropdown restored 24 Hour` and `RELEASE` without a second connection.

Control PID 121 (app 24599, `_004`) launched without another request and
logged no outbound or page entries. Both launches reported title access
disabled. Before deployment, after restoration and after relaunch,
`settings.txt` had `clock24=1` and SHA-256
`2e88ad6d0a4a58c21ae57d3c19e730fa82b444db774defa9aeb25d6bdbde110d`.

The shared UI host test also reloaded the saved choice after commit, Back
and restore. All seven Python protocol tests passed. Full self-check and
build exited 0 at 19:24:03 local time. FTP readback matched the staged
8,386,455-byte binary byte for byte.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `8d69d5dd125910844b0b51488ff8f3bd37aafcc8c9c14edbff47ed3527df67da` |
| PPSA99456.zip | `6eb55689c1316100d8e1a924fd814af8c31721e5a470d23236240d39aafbbba7` |

Evidence is in `E:\ps5-tools\logs\dropdown-cycle2\`. CLI klog was empty.
Syslog recorded createApp and EXEC for both launches. Remote Play frame
`0.3016` was black at 83 ms age, so pixel rendering remains unverified.
Direct bind still reports errno 13. Remote playback and seek are next.

## 2026-12-12 — STPP outbound text setting passed on PPSA99456

On `test/native-playback` at `d29de9d` plus the working tree, the paired Windows
client opened `settings:network` and subscribed to System name. Run
`tests/stpp_outbound.py` with `MOVIAN_STPP_MODE=text` and set
`MOVIAN_STPP_TEXT_PHASE` to each phase below on successive launches.
Each positive run consumed its own bridge request, reported title access disabled
and logged `outbound connected=1 peer=192.168.10.115:42111`.

| PID | Phase | Observed result |
| --- | --- | --- |
| 116 | write | The title pushed `ps5-café-я` in place of `movian`. Newline, 96-byte, integer and UTF-8 surrogate writes left the fixture unchanged. |
| 117 | restore | A new subscription read `ps5-café-я` after restart. The client restored `movian` and received the update. |
| 118 | check | A third instance reported `PASS restored system_name after restart`. |
| 119 | no request | App ID 8215 stayed running. The fresh DNS log contained no outbound or page entries. |

The full self-check and build exited 0 at 19:15:08 local time. The shared UI
host test passed including network config reload, and all seven Python protocol
tests passed. The staged and deployed 8,385,959-byte eboot matched by SHA-256.
Evidence is in `E:\ps5-tools\logs\stpp-text-cycle1\` (build, host, bridge logs,
filtered console logs and syslog). The saved name was verified across restarts
through STPP. File preview and FTP denied private config access.

| Artifact | SHA-256 |
| --- | --- |
| eboot.bin | `966044acf1241fcdcdfccc148f527b384341505b2210852251ab145a79e2ab36` |
| PPSA99456.zip | `36ecc5602e9129fd304b2c46d6c6f5b0ed3108b60c6bb386948e9df286189654` |

CLI klog was empty. Syslog confirmed `createApp PPSA99456` and
`EXEC /app0/eboot.bin` for PIDs 118 and 119. Their active sandbox suffixes
were `_001` and `_002` respectively. Remote Play frame `0.2892` was black
at 92 ms age, so screen rendering remains unverified. Direct STPP bind still
reports errno 13. Remote dropdown selection and cancellation are next.

## 2026-12-12 — STPP outbound numeric setting passed on PPSA99456

The Windows bridge flipped `torrent_connections` from 4 to 7 and restored 4 on PID 111. It printed `FLIP torrent_connections 4 7`, `BOUNDS held 7 rejected=-1,8,2147483647`, then `PASS outbound num torrent_connections 4 7 4`, followed by `RELEASE`, and exited 0. `settings-restored.txt` matches `settings-before.txt`; the bounded file changes only `torrent_connections` to 7. `movian-dns-positive.txt` has `[movian-stpp] outbound connected=1 peer=192.168.10.115:42111` and `page url=settings:bittorrent`. The control relaunch, PID 112 app id 16407, added no outbound line and no page line, and the bridge accepted no second connection. Direct bind still fails with `STPP bind: 13`. Remote text and dropdown settings remain open.
[Build, bridge and console evidence](PORT_LOG.md#2026-12-12--stpp-outbound-numeric-setting).

## 2026-12-12 — STPP outbound boolean setting passed on PPSA99456

The Windows bridge flipped `show_extensions` from 1 to 0 and restored 1 on PID 109. It printed `PASS outbound bool show_extensions 1 0 1`, then `RELEASE`, and exited 0. `settings-restored-run2.txt` matches `settings-before-run2.txt`; the flipped file changes only `show_extensions`. `movian-dns-positive-run2.txt` has `[movian-stpp] outbound connected=1 peer=192.168.10.115:42111` and `page url=settings:general`. The control relaunch, PID 110 app id 23, added no outbound line and no page line, and the bridge accepted no second connection. Direct bind still fails with `STPP bind: 13`. Remote numeric, text, and dropdown settings remain open.
[Build, bridge and console evidence](PORT_LOG.md#2026-12-12--stpp-outbound-boolean-setting).

## 2026-12-12 — STPP outbound page navigation passed on PPSA99456

PID 99 dialed `192.168.10.115:42111` and logged `[movian-stpp] outbound connected=1 peer=192.168.10.115:42111`, then `page url=page:home`, `page url=movian:plugins`, and `page url=page:home`. The Windows bridge printed `PASS outbound page page:home movian:plugins page:home`, then `RELEASE`, and exited 0. The control relaunch, PID 100 app id 49175, added no outbound line and no page line, and the bridge accepted no second connection. Direct bind still fails with `STPP bind: 13`. Remote settings remain open.
[Build, bridge and console evidence](PORT_LOG.md#2026-12-12--stpp-outbound-page-navigation).

## 2026-12-12 — STPP OpenURL page round trip passed on PPSA99456

PID 98 dialed `192.168.10.115:42111` and the bridge pushed OpenURL
`movian:plugins`; Back returned `page:home`. The title logged
`[movian-stpp] outbound connected=1 peer=192.168.10.115:42111` followed by
`page url=page:home`, `page url=movian:plugins` and `page url=page:home`, and
the bridge printed `PASS outbound page page:home movian:plugins page:home`,
then `RELEASE` and exited 0. Control relaunches PIDs 99 and 100 logged no
outbound and no `page url=` lines. Direct bind still fails with `STPP bind: 13`.
Remote settings writes remain open.
[Build, bridge and console evidence](PORT_LOG.md#2026-12-12--stpp-openurl-page).

## 2026-12-12 — STPP outbound live property passed on PPSA99456

PID 96 dialed `192.168.10.115:42111` and logged `[movian-stpp] outbound connected=1 peer=192.168.10.115:42111`. The Windows bridge printed `PASS outbound unixtime 1797082438 1797082439` and exited 0. The control relaunch, PID 97, added no outbound line and the bridge accepted no second connection. Direct bind still fails with `STPP bind: 13`. Remote navigation and settings remain open.
[Build, bridge and console evidence](PORT_LOG.md#2026-12-12--stpp-outbound-live-property).

## 2026-12-12 — STPP v3 handshakes passed through a file fixture on PPSA99456

Unmodified WSL M7 7.0.273 and a modern WebSocket client each negotiated
v3 with the PS5 title. Their instance IDs matched within each run and
changed between PIDs 109 and 110. PID 111 started without the request.
[Transport, evidence and limits](PORT_LOG.md#2026-12-12--stpp-v3-handshakes).

**Direct LAN access still fails.** The title reported `STPP bind: 13` on
TCP 42000. The fixture carried only upgrades and hellos. Next, test a
paired outbound transport with a live property subscription and a pushed
change from the title. Remote navigation and settings remain open.

## 2026-12-12 — Seeded HEVC playback through EOF passed on PPSA99456

PIDs 104 and 106 each decoded a 1920×1080 hardware frame before the private
loopback torrent finished. Both runs verified the download in RAM, drained
all 180 HEVC frames and submitted 288,768 stereo PCM frames to AudioOut
with zero drops. PID 107 started normally with the descriptor removed.
[Fixture, hashes and logs](PORT_LOG.md#2026-12-12--seeded-hevc-playback).

Remote Play was black even during playback. Picture on the TV and audibility
remain unverified. LAN torrent discovery, large-file seeking and HTTPS remain open.

## 2026-12-12 — HTTP tracker and peer passed on PPSA99456

PID 101 announced to a controlled loopback HTTP tracker, connected to its
only returned peer and verified a 16 KiB piece in RAM. The tracker returned
HTTP 200. The peer checked the announced info hash and peer ID against
the handshake. PID 102 skipped the test after removal of the descriptor.
[Fixture, hashes and console evidence](PORT_LOG.md#2026-12-12--controlled-http-tracker).

This synthetic block tested transport only. The seeded playback follow-up
is recorded above.

## 2026-12-12 — Native HTTP GET passed on PPSA99456

The test title fetched `http://example.com/` through the native plugin HTTP
client. PID 97 logged `[movian-http] rc=0 status=200 bytes=577 example_domain=1`.
The body contained `Example Domain`. The previous title access request was
already consumed. Relaunching without the HTTP marker skipped the GET (PID 98).
Remote Play returned black frames, so the UI remains visually unverified.
[Build, console evidence and control run](PORT_LOG.md#2026-12-12--native-http-get).

The controlled HTTP tracker follow-up is recorded above. HTTPS and range
reads need separate evidence.

## 2026-12-12 — M1

2026-12-12: Milestone 1 passed on the console: sceNetResolver DNS resolved example.com
(ntoa=0, aaf1d38) and the opt-in sandbox lift reported enabled=1 dropped=1 acknowledged=1
data_open=1 status=5 (1397cc4). Evidence: [DNS](M1_DNS_PROBE.md), [sandbox](M1_SANDBOX.md).
Agent instructions were cleaned up the same day: AGENTS.md now holds three guardrails
(no bare TCP to 9021, no etaHEN_2.5B while kstuff.elf runs, destructive tests only on
PPSA99456), building and rebuilding are always allowed, and the PS5Upload and build/deploy
details live in .agents/skills/ps5upload-ops and .agents/skills/movian-ps5-dev-loop.

2026-11-24 console follow-up: v64 is uploaded, exact signed-file readback verified,
mounted and running; diagnostics reached UI initialization. Actual WSL STPP
connection failed: console bind errno13, native client Connection reset by peer.
Existing v62 consumed marker retained; no helper retry or fresh reset. The next
acceptance is title-root restoration and listener/WSL control, not more UI rows.
[Console results](STPP_V64_CONSOLE.md).


2026-11-24, v64: native-shaped plugin details and working Uninstall remove the
selected ZIP/settings/stores and invalidate cached pages. Shared local/native
STPP tests and the actual unmodified WSL Movian viewer passed; the retained
fixture survived. Full optional self-check and signed package passed. PS5
services at the saved address still time out after the user's online report;
v62 remains mounted, v64 is not uploaded. [Evidence/limits](UI_V64.md).


2026-11-24, v63: General Quit, sidebar Exit and STPP Quit now use one
orderly shutdown callback. Full host self-check and signed packaging passed.
Active FTP/listing and worker-drain regressions passed; PS5 lifecycle acceptance
remains pending. v62 is mounted but unlaunched: FTP 2121, ShadowMount 10101 and
Minion 9180 time out. See [v63 scope](UI_V63.md), [planned options](PLANNED_OPTIONS.md)
and [autonomous lifecycle APIs](SHADOWMOUNT_CONTROL.md).


2026-11-24 follow-up: v61 reaches UI and completes the fresh plugin/config reset.
Recovered v60 log identifies intentional shell exit after failed root-restoration
loader lookups. v61 has filesystem access but no helper credential proof; both
listeners still fail bind with errno13. v62 fixes loader lookup, explicitly uses
the pinned owned helper protocol and captures startup diagnostics without a
worker. Full host checks and signed packaging passed; v62 is verified/mounted,
awaiting an autonomous launch path and the helper/bind/WSL acceptance. User
authorizes further planned-option implementation while away10h.


2026-11-24: Published v60 was uploaded via FTP2121, all 29 package files and
both console-only opt-ins readback-verified, then activated and mounted. A new
closed-profile backup was independently verified before the reset request.
The v59 rollback folder was moved to the consolidated PC backup and removed
from the console. Initial launch, fresh-reset/access execution and native
WSL→PS5 STPP acceptance are pending; no runtime files/listener observed yet.


2026-11-23, v60: STPP server and shared UI callbacks are implemented. Actual WSL
M7 rendered Home/Settings and changed/restored the real extension setting.
Full host/native WSL checks and signed packaging passed. v60 console upload
and access/reset execution are pending because FTP2121/ShadowMount are offline. Latest user request authorizes a one-shot access experiment
and a backed-up fresh plugin/config profile. [v60 scope/results](STPP_V60.md).
Earlier no-lift/preserve-plugin entries below describe historical builds.


2026-11-23, remote-control priority: DNS investigation is deferred by the user.
Verified actual WSL → matv STPP v3 control, restored a boolean preference,
opened KinoZal.TV and observed pushed clock/log updates. A reusable host client
and six wire tests are added; the PS5 server/property adapter is not implemented.
The installed console remains v59. See [STPP findings and three-part build plan](REMOTE_CONTROL_STPP.md).


2026-11-23, v59: user reports confirm v58 SMB and FTP ZIP installs and FTP
metainfo file-list opening. The failing torrent allocated RAM but all HTTP
requests failed with 0x8041013d before verified pieces. v59 adds native network
initialization, precise HTTP-stage logs and the observed WSL TCP & UDP / TCP /
UDP tracker chooser with a working backend. Full host self-check/UI tests and
signed build passed; v59 is uploaded, readback-verified, mounted and startup
is captured. The Avanpost retest still fails at hostname HTTP/UDP/DHT discovery. A numeric
tracker control completed verified RAM transfer, 180 hardware HEVC 1080p frames
through EOF and PCM drain without dropped samples; audibility and large-file
seek/rolling-cache playback remain open. DNS configuration/cause is being checked. Preserve plugins;
no sandbox-lift. See [v59 evidence and limitations](NETWORK_V59.md).


2026-11-23: v57 SMB and FTP browsing/playback, audible sound and seeking were
confirmed separately by the user. FTP diagnostics corroborate authenticated
SMB reads, HEVC hardware frames and PCM, and later FTP listings/H.264 seeks;
the exact FTP 1080p HEVC clip is not independently identified in the trace.
v58 (`01.000.058`) adds bounded SMB2/FTP ZIP installs and torrent metainfo,
background previews with cancellation, and saved servers in the ZIP picker.
Full self-check, shared-source UI checks and signed build passed. All 23 files
were staged and readback-verified via FTP **2121**. After the user closed v57,
v58 was activated and mounted successfully. Its startup and console imports
are pending the user opening the title and confirming RAM.
Sandbox-lift remains excluded; installed plugins are preserved. See
[Network v58](NETWORK_V58.md). Discovery was observed in WSL and scheduled for
later implementation, as requested. Webcam capture remains disabled.

The isolated `PPSA99456` playback title has a published v15 prerelease
and a mounted v23 test build. v22 console logs show finished catalog loads,
repository ZIP installs, artwork decodes, and playback from local torrent
descriptors. v23 adds plugin compatibility and an empty installed plugin
profile. Direct peer downloads passed host tests for verified delivery and
corruption rejection. v23 console peer playback, live sign-in, and MKV EOF
checks remain open. v26 confirmed 1080p hardware decoding of a local torrent
fixture and identified a peer address entry failure. The mounted v27 build
adds a saved-peer path and PS5 nonblocking socket setup. Its PS5 test
started hardware HEVC playback during two controlled transfers. v28 is
supplied the saved preferred plugin catalog. v29 is mounted with a direct
Google Drive refresh and HTTP/HTTPS compact IPv4 tracker discovery for the
same bounded single-file path. The v31 PS5 log shows tracker replies with
four to eight peers followed by failure to allocate the RAM piece cache.
v32 builds with a 16 MiB flexible-memory cache for the 19.1 GB Matroska,
explicit RAM, PS5 storage and USB choices, and up to 16 block requests per
peer per batch for large files. Host cache, peer and demux tests passed.
v32 is mounted on PS5. The console mapped 16 MiB of torrent RAM and
decoded 53 H.264 hardware frames at 1920×804 during the transfer.
All peer workers stopped after one verified piece. Sustained playback,
audible output and seeking on the feature-length torrent remain open.
v33 mounted and confirmed the RAM map again. The attempted peers failed
at connection or handshake before verifying any torrent pieces.
The PS5 recorded a crash after the user selected USB cache.
v34 is mounted with tracker fallback, the configured public retracker
overlay, KinoZal sign-in using the selected HTTPS domain, and a revised
USB file backend. USB opened on one attempt and a transfer crash was
reported. The RAM run delivered three pieces, 552 hardware H.264 frames
and nonzero audio output before a peer failure. v35 is mounted with
separate torrent interruption handling. Sustained playback, seeks, USB
playback and successful live login are still open. v36 is mounted with
per-torrent saved-peer handling and up to 24 distinct candidates per
announce. A separate 720p RAM torrent started but lost its peers.
v37 retains verified pieces after a swarm stops. Its optional LAN
diagnostics listener failed to start on PS5. v38 is mounted and verified
its live FTP diagnostics fallback after PS5 denied the TCP bind.
The Avanpost trace showed 4.5-second piece waits and a final peer
failure. v39 is mounted with two-piece startup buffering and a sliding
block-request window. Host cache, transport and demux tests passed.
The PS5 verified both startup pieces, played Avanpost in hardware and
then waited 10.1 seconds for the third piece from the remaining worker.
v40 is mounted with persistent controller settings for cache and peer
tuning on new large Matroska torrent transfers. Host checks passed.
v41 is the current mount and adds a bundled retracker list for public
torrents when no custom list is present.
v42 passed host UDP tests but exited during the first PS5 Avanpost run.
v43 added PS5-native DNS and UDP stage logs. Its Avanpost FTP logs were
unavailable. v44 is mounted and uses the existing libkernel import for
transaction randomness, removing the new load-time library dependency.
The v44 PS5 trace confirms UDP announces in RAM. Avanpost received no
verified pieces. v45 is mounted and discovers more candidates when active
workers stop making progress. v45 Avanpost confirmed staggered UDP
discovery and again received no verified pieces. v46 is mounted with
room for all supported fallback trackers and avoids immediate retries
of failed tracker connections. Host checks passed. The v46 console
attempt reached all 27 eligible trackers and tried six distinct peers.
Zero pieces were verified and Avanpost did not start playback.
v47 is mounted with an IPv4 DHT lookup adapted from TorrServer's pinned
engine. Host discovery, private-torrent exclusion, RAM seek and Matroska
checks passed. The Avanpost console retest is pending.
v53 is the latest published `PPSA99456` test build. It adds the in-video transport bar,
a seek preview with confirm and cancel, local audio selection, and an embedded
subtitle picker. Host tests passed, including playback continuity, track selection
and seeks. Subtitle rendering and v53 console verification are pending. See the
[UI work list](UI_WORK_LIST.md) for the v48–v53 changes.

v55 added the initial signed network test package. It adds saved SMB2/FTP server
connections, background network browsing, authentication and seekable playback
input, plus an authenticated FTP server and the observed Network settings.
Host service and UI checks passed. PS5 upload and runtime checks remain pending
because FTP 2120 was unavailable. See [Network v55](NETWORK_V55.md) and the
[UI work list](UI_WORK_LIST.md). Sandbox-lift is excluded.

v57 is the currently uploaded and running console test build, using FTP 2121.
It retains v56's startup-clock repair and fixes the SMB context crash caused by
an unavailable `arc4random_buf` import. The verified archive, file readback and
mount succeeded. Console logs show network file opens and hardware H.264 output;
fresh 1080p HEVC, audible sound and seek evidence is being collected separately
for SMB and FTP. Webcam-photo testing is paused at the user's request.
See [the port log](PORT_LOG.md).

Production status for `PPSA99455` is below.

Last updated: 2026-11-11 (`v0.7.0` static FFmpeg linked, `eboot.bin` 3381807 bytes).

Legend: **done** = observed on PS5 or in a shared-source host preview;
**shell** = UI exists, backend does not; **no** = not in the live tree.
Official M7 column is from the live WSL2 7.0.273 install — see
[M7_CAPABILITIES.md](M7_CAPABILITIES.md).

| Feature | Official M7 | Live `app/` | Notes |
| --- | --- | --- | --- |
| Home-screen title | n/a | **shell** | `PPSA99455`, Media category; Phase 1 browse UI |
| DualSense navigation | pad/keyboard | **done** (code) | folder mounted 2026-11-11; open the icon for klog EXEC |
| Home tiles + search | **yes** (live) | **shell** | Continue / Videos / Bookmarks / Settings; no search OSK |
| Local file browser | **yes** | **shell** | Videos lists `/download0` + `/data/movian` + bookmarks |
| USB | **yes** | **shell** | `/mnt/usb0` is attempted; sandbox may hide it |
| Software video | FFmpeg 4.4.4 | **shell** | MPEG-1 via pl_mpeg; H.264/AAC **linked** (FFmpeg 6.1.2 static), not yet TV-proven |
| Hardware video | VDPAU / MediaCodec / … | **no** | Phase 2b, `libSceVideodec2` (toggle stored only) |
| Audio | Pulse / AT / passthrough | **shell** | MPEG-1 MP2 → 48 kHz stereo, volume/mute |
| Settings file | **yes** | **shell** | `/download0/settings.txt` DualSense toggles (auto-next, newest-first) |
| Resume / bookmarks | **yes** | **shell** | `/download0/resume.txt` + `bookmarks.txt` |
| HLS / HTTP | **yes** (TS + fMP4) | **no** | Phase 5 |
| BitTorrent | **yes** (built-in) | **no** | Phase 3 |
| Plugins API v2 | Duktape 1.8 | **no** | Phase 4 |
| Official plugin repo | repo.movian.eu | **no** | 14 plugins listed live |
| SMB2 | **yes** (libsmb2) | **no** | Phase 5 |
| UPnP / DLNA | **yes** | **no** | |
| Subtitles | srt/vtt/ass | **no** | SRT in Phase 6 |
| HTTP Control :42000 | **yes** (live) | **no** | not Phase 0–4 |
| DRM / Widevine / Cast | Android only | **no** | explicit non-goal |

Historical claims in old READMEs that everything above was already
implemented were **false**. See `archive/`.
