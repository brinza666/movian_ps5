# PS5 port binding for Movian (PPSA99456)

Written 2026-12-15 after the P1b post-lift bind map (commit 14eeffb). Mandatory reading before touching any socket that listens.

## TL;DR port map (use these, nothing else)

| Purpose | Proto | Port | Bind addr | Notes |
|---|---|---|---|---|
| STPP / remote control / property server | TCP | 12000, then 12001-12010, then ephemeral (0) | 0.0.0.0 | app/src/ui.cpp listen_on_allowed_port(); real port written to /download0/movian-stpp-port.txt |
| Remote diagnostics LAN | TCP | 12020 | 0.0.0.0 | app/src/diagnostics.hpp port (was 42001, always EACCES). Falls back to the FTP log when bind fails |
| Built-in FTP server | TCP | 7777 default | 0.0.0.0 | settings allow 1024-65535; anything >= 40000 will fail, keep <= 30000 |
| STPP discovery (client query) | UDP | send to 239.255.255.250:42000 from an ephemeral socket | - | sending TO 42000 needs no bind on 42000, keep it |
| Being discoverable (answer queries on UDP 42000) | UDP | 42000 | - | IMPOSSIBLE inside the title (EACCES pre- and post-lift). Use direct stpp://192.168.10.238:12000 |
| Torrent peers / DHT | TCP/UDP | outgoing only today | - | if an incoming listener is added, use 20000-29999 (not 40000+) and add it to the bind map first |

Never choose a listen port >= 40000 in the title (exact cutoff between 30000 and 40000, not narrowed yet). Never reuse ports owned by other PS5 software on this console (list below).

## What we measured on PPSA99456 (game category, FW 4.03, kstuff-ng + etaHEN 2.5B)

Source: docs/VISIBILITY.md "Sandbox bind map", docs/STATUS.md 2026-12-15 P1b entry, E:\ps5-tools\logs\movian-bindmap-{pre,postlift}-p1b.txt.

- TCP bind OK: ephemeral, and every port tried from 1024 to 30000 (2000-7000, 8080-8090, 9000, 9001, 9022, 9090, 9100, 10000, 12000, 15000, 19000, 19001, 19100, 20000, 30000). errno 48 (EADDRINUSE) also means allowed.
- TCP bind EACCES (errno 13): every port tried >= 40000 (40000, 41000, 42000-42111, 42424, 45000, 48644, 50000-65000).
- UDP bind: ephemeral OK; 42000, 42001, 42010, 50000 EACCES. Fixed low UDP ports (e.g. 6881, 12000, 5353, 1900) not measured before this change; added to the bind map now.
- etaHEN lift (/download0/etahen_jailbreak, acknowledged=1 data_open=1 status=5) changes NOTHING for ports: post-lift map identical to pre-lift. Lift = filesystem/jail, not network credentials.
- Media category (65536) denied even more; game category (0) is required. Do not switch back.

## How working PS5 software picks ports (primary sources)

All of these are payloads (ELF via elfldr, outside the title sandbox, usually with elevated ucred/authid) except where noted. None of them listens >= 40000 in TCP except ps5upload's Tailscale UDP, which runs with a forged debugger authid.

| Project | Port(s) | Proto | Context | Source |
|---|---|---|---|---|
| etaHEN 2.5B FTP | 1337 | TCP | etaHEN daemon | https://github.com/etaHEN/etaHEN README, https://deepwiki.com/etaHEN/etaHEN/11.2-network-port-reference |
| etaHEN ELF loader | 9021 (exploit stage 9020) | TCP | daemon | same |
| etaHEN klog | 9081 | TCP | daemon | same |
| etaHEN Direct PKG Installer v1 / v2 web UI | 9090 / 12800 | TCP | daemon | same |
| etaHEN IPC (jailbreak API) | 9028, 127.0.0.1 only | TCP | daemon | same |
| ps5-payload-dev elfldr | 9021 (bootstrap 9020) | TCP | payload | https://github.com/ps5-payload-dev/elfldr |
| ps5-payload-dev ftpsrv | 2121 | TCP | payload | https://github.com/ps5-payload-dev/ftpsrv |
| ps5-payload-dev websrv | 8080 (+ mDNS browse) | TCP | payload, escapes jail by nulling ucred jail pointer | https://github.com/ps5-payload-dev/websrv, https://deepwiki.com/ps5-payload-dev/websrv/8.2-privilege-escalation |
| ps5-payload-dev shsrv | 2323 | TCP | payload | https://github.com/ps5-payload-dev/shsrv |
| ps5-payload-dev klogsrv | 3232 | TCP | payload | https://github.com/ps5-payload-dev/klogsrv |
| ps5-payload-dev gdbsrv | 2159 | TCP | payload | https://github.com/ps5-payload-dev/gdbsrv |
| ShadowMountPlus HTTP API | 10101, bind 0.0.0.0 or 127.0.0.1 (api_bind_address) | TCP | payload | https://github.com/drakmor/ShadowMountPlus/blob/1.7/docs/api.md |
| ps5upload (PS5Upload MCP engine) | 9120 (AVA1) TCP; 41641 UDP (tailnet) | TCP/UDP | payload, ucred authid 0x4800000000000006 + full ucred jailbreak | https://github.com/phantomptr/ps5upload/blob/main/payload/src/main.c |
| PS5LM | 8081 | TCP | - | project notes (docs/VISIBILITY.md) |

Takeaways:
1. "Modern payloads bind fine" because they are payloads with escalated creds, not because they use a magic API. Plain socket()/bind(INADDR_ANY)/listen() is what all of them do; Movian already does the same.
2. The practical range everyone uses is 1024-13000. Movian's 12000 family fits that pattern and does not collide with any tool above.
3. A high port (>= 40000) only works with escalated credentials (ps5upload's 41641 UDP). The etaHEN file-drop lift does not give Movian those credentials.

## Ports to avoid on this console (taken by other tools)

1337, 2121, 2159, 2323, 3232, 8080 (in use, errno 48), 8081, 9020, 9021, 9028, 9081, 9090, 9120, 10101, 12800, and anything >= 40000.

## Discovery strategy

- Client side (Movian PS5 finds desktop Movian): keep Discovery::start in app/src/stpp.cpp; it sends to 239.255.255.250:42000 from an ephemeral socket with "request replies without offering a listener". No bind on 42000 needed.
- Server side (desktop Movian finds the PS5): impossible in-title. Options, in order: (a) direct URL stpp://192.168.10.238:12000 (current, works); (b) optional later: a tiny responder payload launched through PS5Upload payloads_send that listens on UDP 42000 and answers with port 12000 (payload context can bind high ports); (c) research only: request elevation through etaHEN IPC 127.0.0.1:9028 instead of the file drop, then re-run the bind map. Do not spend loop cycles on (b)/(c) before P1 playback is done.

## Checklist when changing any default port

1. Constant in code: app/src/ui.cpp listen_on_allowed_port() order[], app/src/diagnostics.hpp port, app/src/network.hpp ftp_port default.
2. User-visible strings: app/src/ui.cpp settings rows and notifications (search the old number).
3. Bind map probes: app/src/ui.cpp log_bind_matrix() includes the new port so it is measured every launch.
4. Host-side clients/tests: scripts/stpp-mirror.sh, scripts/stpp-bridge-*.py/.ps1, tests/diagnostics_outbound.py, E:\ps5-tools watch-dashboard.py / Cockpit if it shows a port.
5. Docs: this file, AGENTS.md "Ports (mandatory)", docs/STATUS.md entry, README.md, .agents/skills/*/SKILL.md mirror lines, E:\ps5-tools\PRIORITIES.md.
6. Verify on console (PPSA99456 only): read /mnt/sandbox/PPSA99456_000/download0/movian-bindmap.txt (bind_errno 0 ok, 48 allowed-but-taken, 13 denied) and movian-stpp-port.txt via PS5Upload MCP; connect with stpp-mirror.sh. Never verify with Test-NetConnection / nc -z / bare TCP opens, and never against 9021.
