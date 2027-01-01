---
name: movian-ps5-port
description: Port desktop Movian playback, plugins, networking and UI to the native PS5 PPSA99456 test title, with host and console evidence.
---

# Movian PS5 port

Start with [AGENTS.md](../../../AGENTS.md), `~/ps5-tools/PRIORITIES.md` and the newest [status](../../../docs/STATUS.md) entries. Use [SPEC.md](../../../SPEC.md), [PORTING_PLAN.md](../../../docs/PORTING_PLAN.md) and [M7_CAPABILITIES.md](../../../docs/M7_CAPABILITIES.md) for acceptance criteria. Early handoff notes describe the historical production tree. Consult [the native map](../../../docs/ARCHITECTURE.md) for current sources. All active work targets **PPSA99456**. Never touch PPSA99455, other titles, saves or system partitions.

## Native layout

Work on `development-host` in Bash at `~/work/movian_ps5`. The host runs Omarchy / Arch Linux and the public SDK runs in Ubuntu 24.04 via rootless Podman. Check the branch and both diffs. The orchestrator owns the repo and console leases. Follow [the development loop](../movian-ps5-dev-loop/SKILL.md) and [PS5Upload](../ps5upload-ops/SKILL.md). No bare 9021 connects, automatic pushes or out-of-order etaHEN. Only the leased owner may deploy, through the MCP on 19113.

| Path | Role |
| --- | --- |
| app/src/main.cpp, build_info.cpp | startup checkpoints, shared version and build ID |
| app/src/ui.cpp, ui_stpp.inc | navigation, footer, plugin selection and STPP |
| app/src/plugins.cpp, plugin_http.cpp | plugin runtime, HTTP and persistence |
| app/src/torrent*.cpp, player.cpp | torrent routing, verified pieces, streaming and playback |
| app/src/screen.cpp, audio.cpp, pad.cpp | VideoOut, frame grabs, PCM and DualSense |
| app/sce_sys/param.json | test identity, game category 0, launchActivity |
| app/build.sh | kit staging, signing and folder ZIP |
| archive/ | historical sketches, excluded from current builds |

Keep the title as a native ShadowMountPlus folder. Use the public ps5-payload-sdk. Do not compile the Go reference as a console app. Preserve the non-returning `screen::run` main loop and default-off title access. Keep the footer `v<NN> <commit> <local date and time>` visible. See [binding rules](../../../docs/PS5-PORT-BINDING.md) for 1024–30000, STPP 12000–12010, diagnostics 12020 and FTP 7777. Do not repeat high-port experiments.

## Evidence

- Prioritize a plugin release folder → authenticated descriptor or magnet → file picker → verified playback → seek. Check persistent login and cookie expiry across a stop and relaunch. No accounts, private URLs or cookie values in shared evidence.
- Record the observed desktop build, action and evidence location. The WSLg M7 7.0.273 observations and Android 7.0.288 inventory have different evidence levels. Use real plugin JS. Respect licensing when consulting or reusing upstream andoma/movian. Record the YouROK/TorrServer release and pinned dependencies for BitTorrent work.
- Preserve [M1 DNS](../../../docs/M1_DNS_PROBE.md) and [sandbox evidence](../../../docs/M1_SANDBOX.md). M1 established resolution and opt-in access. Host fixtures, signed packaging and actual console playback are separate results.
- Run `~/ps5-tools/movian-build.sh` with the repo lease. Use `build-only` for iteration. Inspect fresh frames and logs after deployment. Update docs/STATUS.md with the exact result, hashes and next unverified criterion. Keep work local.
