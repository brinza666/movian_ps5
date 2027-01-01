<div align="center">
  <img src="website/icon0.png" width="104" height="104" alt="Movian project icon">
  <h1>Movian for PlayStation 5</h1>
  <p>Native C++20 media-center homebrew for PS5.</p>
  <a href="https://github.com/brinza666/movian_ps5/actions/workflows/ci.yml?query=branch%3Apublic%2Fverified-v76-20270101"><img alt="Public preview CI" src="https://github.com/brinza666/movian_ps5/actions/workflows/ci.yml/badge.svg?branch=public%2Fverified-v76-20270101"></a>
  <a href="LICENSE">GPL-3.0-or-later</a>
  <p><strong>Experimental v77 · Test title PPSA99456</strong></p>
  <p><a href="docs/STATUS.md">Status</a> · <a href="docs/MILESTONES.md">Roadmap</a> · <a href="docs/BUILDING.md">Build</a> · <a href="docs/DEPLOY.md">Test</a> · <a href="CONTRIBUTING.md">Contribute</a></p>
</div>

## Overview

Movian for PS5 is an independently developed native media-center port, inspired by Movian/Showtime and desktop M7 behavior. It uses C++20, FFmpeg and platform video decoding, with a home-screen title, controller-friendly UI, network browsing, plugins, and a native BitTorrent implementation.

This is a **developer preview**, not a stable release. Controlled tests on one owner-controlled firmware 4.03 PS5 have verified local hardware video, plugin HTTP MP4, rolling torrent playback with bidirectional seeks, and experimental fMP4 HLS. See [HLS validation](docs/HLS_VALIDATION.md) and [torrent results](docs/TORRSERVER_COMPARISON.md) for precise batch-specific evidence. Internet sources and general HLS compatibility remain incomplete.

## Feature status

| Area | Evidence | Remaining work |
| --- | --- | --- |
| Native title and Home UI | Console startup and rendering verified | Broader input, navigation and runtime stability |
| Local media | Historical controlled H.264/HEVC and stereo PCM fixtures | Repeat current format, track, EOF and seek checks |
| Network media | Historical SMB2/FTP playback, sound and seeks | Current fixture repeat, discovery and error recovery |
| Plugins | Host-tested Duktape routes and controlled plugin HTTP MP4 | Broader plugin compatibility, persistent login and streaming formats |
| BitTorrent | Controlled rolling-cache playback, ±60s seeks and zero-drop audio | Internet swarm performance and wider media formats |
| STPP | Host protocol and shared setting callbacks | Current console control, resources and player coverage |
| Settings and UI | Functional subset plus inventory of pending controls | Expand verified consumers rather than placeholder toggles |

See [status definitions and milestones](docs/MILESTONES.md) for precise acceptance criteria. A host test is not a console playback pass.

## Getting started

Use the [build guide](docs/BUILDING.md) to provision the public PS5 SDK, starter kit and pinned dependencies in an appropriate Linux SDK environment. The direct repository entry points do not require a privately configured AI agent runner:

```bash
git clone --branch public/verified-v76-20270101 https://github.com/brinza666/movian_ps5.git
cd movian_ps5
bash scripts/doctor.sh
# With the required SDK and dependencies already provisioned:
bash scripts/self-check.sh
bash app/build.sh
```

Artifacts: `build/app/PPSA99456/` and `build/app/PPSA99456.zip`. The build guide describes the optional workstation wrapper, caches, toolchain inputs and verification.

For installation and testing on your own authorized homebrew setup, follow [deployment](docs/DEPLOY.md). Back up the dedicated test title, compare the installed package via PS5Upload, verify the upload, then confirm the title's process, footer, fresh frame and runtime logs. Do not send the title eboot to a payload loader or alter other titles/saves.

## Documentation and development

| Document | Purpose |
| --- | --- |
| [Milestones](docs/MILESTONES.md) | Feature backlog, acceptance and working batches |
| [Status](docs/STATUS.md) | Verified results and explicit limitations |
| [Architecture](docs/ARCHITECTURE.md) | Native title structure and modules |
| [Porting plan](docs/PORTING_PLAN.md) | Detailed playback and feature acceptance |
| [Contributing](CONTRIBUTING.md) | Development, testing and scope |
| [Branch guide](docs/BRANCHES.md) | Public preview and historical references |
| [Documentation index](docs/README.md) | Full navigation, including historical notes |

The `app/` directory is the maintained native application, `scripts/` contains build and test tooling, and `tests/` contains host fixtures. `archive/` preserves superseded approaches. The public branch intentionally omits private workstation history and raw console captures.

## Credits and license

Movian/Showtime, M7 desktop behavior, VLC for PS5, the public PS5 SDK, the native homebrew starter and other upstream projects inform this port. See [credits](docs/CREDITS.md), [NOTICE](NOTICE.md) and [LICENSE](LICENSE). Repository-authored code is GPL-3.0-or-later; dependencies retain their respective licenses.

Independent homebrew project. Not affiliated with Sony Interactive Entertainment. PlayStation and PS5 are trademarks of their respective owner. Use only media and devices you are authorized to access.
