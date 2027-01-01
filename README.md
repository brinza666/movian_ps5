# Movian for PlayStation 5

Native C++20 media-center homebrew, packaged as a signed ShadowMountPlus folder title using the public PS5 payload SDK and the VLC for PS5 build approach.

**Playback test title PPSA99456.** Keep the separate production title PPSA99455 untouched. Current development uses Omarchy Linux on development-host and a rootless Ubuntu 24.04 Podman SDK. See [current evidence](docs/STATUS.md), [next playback tests](docs/PORTING_PLAN.md), [loop checks](docs/LOOP.md) and [operating rules](AGENTS.md).

The [v64 preview](docs/release-notes/playback-test-v64.md) and [console report](docs/STPP_V64_CONSOLE.md) describe November. The later M1 [DNS](docs/M1_DNS_PROBE.md) and [access](docs/M1_SANDBOX.md) results and [binding measurements](docs/PS5-PORT-BINDING.md) supersede earlier setup assumptions.

## Capabilities and evidence

| Area | Evidence and limits |
| --- | --- |
| Local playback | PS5 H.264/HEVC hardware frames, software decoding and 48 kHz stereo PCM recorded on controlled fixtures. Format, track and EOF coverage varies by fixture. |
| UI and controls | Home, files, list/grid views, sidebar, categorized settings, resume/bookmarks, playback bar, seek preview and audio/subtitle pickers. Subtitle rendering and complete desktop parity remain open. |
| SMB2 and FTP | Saved authenticated servers, background browsing and seekable input. The user separately confirmed playback, sound and seeks over both protocols in v57. Automatic server/share discovery is pending. |
| Network imports | v58 supports bounded ZIP plugin installation and torrent-metainfo reads from shares; SMB/FTP ZIP installation and FTP torrent file lists were user-confirmed. |
| Native BitTorrent | Verified pieces, bounded RAM/internal/USB cache choices, HTTP/UDP trackers and IPv4 DHT. v59 completed a small numeric-IP tracker transfer in RAM and decoded 180 HEVC 1080p hardware frames through EOF. Feature-length sustained playback and rolling-cache seeks remain open. |
| Plugin API v2 | Duktape host, catalog, ZIP installation, routes, settings, stores and artwork. v64 adds working local/remote Uninstall, private-data cleanup and pushed native status. Compatibility and live account login depend on each plugin. |
| STPP remote control | v60 server and shared Home/Settings callbacks passed against unmodified WSL M7, including a persisted native toggle and return Home. v64 PS5 listener bind failed with errno13; complete resources/settings/player coverage is separate. |

## Linux build and verification

With the repo lease, run these from `~/work/movian_ps5`.

```bash
bash scripts/doctor.sh
~/ps5-tools/movian-build.sh
~/ps5-tools/movian-build.sh build-only
```

The [build guide](docs/BUILDING.md) covers SDK provisioning, parallelism, ccache and optional host fixtures. Outputs are `build/app/PPSA99456/` and `build/app/PPSA99456.zip`. Rebuild clean HEAD before an owner deployment so the footer and startup log show the right commit.

## Test title deployment

Follow [DEPLOY.md](docs/DEPLOY.md). Use only the paired PS5Upload MCP on localhost port 19113. With the PS5 lease, `bash scripts/deploy.sh --check` compares the package with the installed files. Use MCP for any approved transfer. Confirm job success and `bash scripts/deploy.sh --verify` before launch. Verify the new PID, logs and a fresh frame. Keep the profile separate from the application folder. Never send the eboot to a payload loader.

## Remote control and diagnostics

[STPP findings and implementation plan](docs/REMOTE_CONTROL_STPP.md) describes the observed Movian-to-Movian property protocol. Discovery uses UDP 42000; connect to the advertised HTTP port. STPP upgrades at `/api/stpp` and carries navigation, settings and live properties. Pixel/audio inspection requires separate verification.

The PS5 test title listens on TCP 12000 with fallbacks 12001–12010 and a bounded dynamic port in 20000–29999. The current port is in /download0/movian-stpp-port.txt. Discovery on UDP 42000 is send-only. Diagnostics use TCP 12020 and built-in FTP defaults to 7777. Use MCP alone for the project console. The following example is for a separate desktop test peer.

```bash
python3 -m venv build/stpp-client-venv
build/stpp-client-venv/bin/pip install websocket-client==1.8.0
build/stpp-client-venv/bin/python scripts/movian_stpp.py \
  --url ws://PEER_IP:HTTP_PORT/api/stpp \
  --path '["clock","unixtime"]' --seconds 5
```

The CLI defaults to observation and emits JSON events. Explicit `--open-url settings:` and `--action back` request navigation. Integer writes need the correct live property path/reference; exported references expire on reconnect. Protocol-only tests need no WebSocket dependency: `python3 tests/stpp_protocol.py`. An STPP server belongs to a running app and cannot launch a closed/crashed title.

## Changes since published v53

- **v54:** desktop-observed settings structure, filename extensions, clock, alternate HTTPS repository, resume policy and shared torrent limits.
- **v55:** SMB2/FTP browsing and seekable playback, saved authentication, network settings and authenticated FTP server.
- **v56–v57:** startup clock correction and SMB random-source compatibility; subsequent console network playback/sound/seek confirmations.
- **v58:** asynchronous SMB2/FTP plugin ZIP and torrent-metainfo imports, bounded reads and saved servers in the ZIP picker.
- **v59:** native network initialization, precise HTTP-stage diagnostics and persisted TCP & UDP / TCP / UDP tracker selection. Small numeric-IP RAM torrent playback passed through hardware EOF; hostname discovery remains blocked.
- **v60:** STPP server/shared property adapter, native WSL control acceptance and default-off one-shot access/fresh-profile requests. Signed package and hashes are published; PS5 upload/runtime and fresh-profile execution remain pending.

See [Network v55](docs/NETWORK_V55.md), [v58](docs/NETWORK_V58.md), [v59](docs/NETWORK_V59.md) and the [UI work list](docs/UI_WORK_LIST.md) for test details.

## Source and credits

`app/` is the live native application; `scripts/` holds build/test tools; `tests/` holds host fixtures; `website/` is the GitHub Pages source. `archive/` contains superseded experiments. Current desktop behavior comes from the inspected M7 7.0.273 WSL build and retained evidence; TorrServer and its pinned engine inform the torrent implementation. See [SPEC.md](SPEC.md), [desktop inventory](docs/M7_CAPABILITIES.md), [credits](docs/CREDITS.md), [NOTICE.md](NOTICE.md) and [LICENSE](LICENSE).

Repository-authored code is GPL-3.0-or-later; dependencies retain their licenses. This independent project is unaffiliated with Sony. PlayStation and PS5 are Sony Interactive Entertainment trademarks.


The v60 access experiment requires `MOVIAN_TITLE_ACCESS_TEST=1` at build time
and a separate one-shot console request. Standard `bash app/build.sh` omits
helper support. See [the exact opt-in/reset procedure](docs/STPP_V60.md). Public
ZIPs contain no request markers. Host UI acceptance can be rerun with
`bash scripts/test-ui-stpp.sh` after provisioning its documented host dependencies.

## Experimental public snapshot (2027-01-01)
This branch is a sanitized source snapshot of the January 1 v76 development checkout; it does not contain unpublished private commit history or raw console evidence. The underlying development build passed native compilation and clean installation/Home-screen verification on one firmware 4.03 console. Playback, seeking and full feature parity remain experimental. The public snapshot itself has a distinct commit/build ID; see [current status](docs/STATUS.md) and [building](docs/BUILDING.md). Use your own console and fixture addresses; the examples use documentation-only addresses.
