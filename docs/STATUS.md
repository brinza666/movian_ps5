# Public status — experimental v77 preview (2027-01-01)

## Verified
- The development source underlying this snapshot was built cleanly, with the full standard host self-check and native SDK packaging passing.
- On one owner-controlled PS5 running firmware 4.03, PS5Upload verified all 24 package files by size and CRC32 after the test title was updated. The title launched as a new process, focused correctly, and rendered its Home screen with the matching build footer. Private runtime logs and screenshots are retained locally and are not included here.
- Host regression fixtures cover package consistency, rolling torrent cache, peer request behavior, native/plugin code, and selected network routes. Host tests are not proof of on-console playback or feature completeness.

## Still open
- Fresh end-to-end video/audio and torrent seek acceptance remains incomplete. Earlier authenticated plugin MKV playback was reported but seek recovery remains unresolved. Magnet, persistence, settings and other features must be validated independently.
- Remote Play transport connected but returned no video frames on the smoke test. An app-internal frame capture verified Home rendering instead.
- Workstation-only agent loop improvements are under review and are not part of this public release. No claims of all-feature stability or production-ready status.

## Reproducing
Use [BUILDING.md](BUILDING.md), [DEPLOY.md](DEPLOY.md), [PORTING_PLAN.md](PORTING_PLAN.md) and [PLANNED_OPTIONS.md](PLANNED_OPTIONS.md). The documentation and test-only fixture addresses use RFC 5737 documentation placeholders, not actual network endpoints. Configure your own test infrastructure before running optional console fixtures. Set MOVIAN_PS5_CONSOLE to your actual owner-approved console address matching the local PS5Upload client when using the read-only deploy check. Preserve backups, keep the test title isolated, and never send a test to an unrelated device.

## Working batch A (host-only until console verification)
- Session expiry: regression reproduces a full cookie jar refusing a valid fresh cookie after short-lived entries expire; expired slots are now reclaimed without discarding live cookies.
- Seeking preferences: independent backward/forward PS5 presets (5, 10, 30, 60 seconds or inherit shared step) persist across settings reload; old profiles inherit automatically. Left/right and up/down skip, transport controls, scrub direction and STPP skip dispatch use the selected preference. The fixed L2/R2 60-second shortcuts remain unchanged. Current console exercise pending.
- STPP client: outbound action frames are bounded while encoding, and embedded NUL/invalid names are rejected; original valid protocol vectors remain intact.

## Working batch B
A fresh offline desktop M7 7.0.273 run confirmed the cache budget and playback-direction control UI. The PS5 preview now exposes the existing cache-size policy on the main BitTorrent settings page, a narrowly scoped inactive-transfer cache action, and a Master volume alternative to legacy vertical seek controls. Host fixture checks cover persistence, bounds, active-transfer refusal and isolation of unrelated files. These are PS5-specific implementations, not full desktop parity; console acceptance is pending.

## Working batch C
The observed M7 video and Languages screens motivated four concrete additions: configurable automatic info-banner duration, title visibility, optional actual selected-audio/subtitle status (subtitle rendering still pending), and opt-in filename sorting ignoring leading “The ”. The sort policy changes comparison keys, not filenames; date ordering and folders-first remain intact. Host regression tests exercise banner timing/persistence and bounded local listings. The standalone isolated FTP article-sort integration passed (scripts/test-ftp-sort.sh); the combined optional SMB2/FTP regression has also been extended, but its SMB2 case remains untested. Exact PS5 visual and remote-service acceptance remain pending.

## Working batch D
Five configurable global picture adjustments (zoom, horizontal/vertical scale and pan) plus an accessible in-player adjustment panel and reset. The original fitted viewport is retained by defaults; transformations are bounded and clipped before the transport UI is drawn. They change display geometry, not source frames, codec processing or audio. A reference-backed wrap preference controls simple media/settings/plugin/torrent/track lists, without changing grid or page jump constraints. The host tests cover safe timing/persistence from earlier batches and geometry/navigation bounds/reset. Console render validation pending; stretch, interpolation, per-file geometry and subtitle rendering remain separate features.

## Working batch E: plugin streaming core
The standard player handoff was missing from plugin pages and the static FFmpeg library lacked HTTP/HLS. The bridge now converts a supported `videoparams:` or `page.source` into individual bounded source rows, routes clear HTTP MP4 through FFmpeg and supports native seekable HTTPS byte-range input (host tested; target HTTPS pending). No URLs with credentials, private tokens, or arbitrary request headers are persisted or intentionally logged. HLS demuxing is wired but playback is guarded after two target exits following the first frame; clear HTTP MP4 passed real PS5 plugin scrape, hardware picture, PCM and EOF. Linux official Online TV played the same controlled local MP4/HLS clips. Auto RAM cache capacity improved for smaller pieces while keeping startup at two verified pieces; real target throughput not yet measured. Individual plugin failures, HLS decoder instability, HTTPS segmented streams and supported authentication/header routing are independent tasks.

## Working batch F: rolling torrent playback
Actual private synthetic torrent acceptance reaches hardware H.264/AAC playback, both ±60s rolling seeks, and EOF on baseline and two candidate runs. Reference-derived independent tail reserve avoids evicting current playback pieces when seeking to the EOF index. Startup 120 ms baseline / 170 ms candidate; forward seek 261 ms baseline / 40–60 ms candidate, backward 181 ms / 120–140 ms in controlled LAN tests. Candidate logged small AudioOut overrun counts (4,225 then 129 PCM frames over two runs), so audio pacing remains a separate regression investigation. No real external swarm speed guarantee. See [TorrServer comparison](TORRSERVER_COMPARISON.md).

## v77 release acceptance
- The preceding v76 batch fixed torrent seek PCM preroll/queue pacing:
  4,505,360 PCM frames submitted with zero drops, 100 ms demux seeks
  in both directions in a local controlled torrent run.
- v77 adds direct clear HTTP fMP4 HLS; controlled VOD and rolling live
  reproduced on real PS5 with hardware picture and zero audio drops.
  Four unsupported/mislabeled HLS fixtures failed cleanly; direct MP4
  regression passed. [Detailed acceptance](HLS_VALIDATION.md).
- [VLC PS5 source review](VLC_PS5_REFERENCE.md) identifies distinct adaptive
  and MPEG-TS demux architecture; general TS HLS remains deferred.
- Test title PPSA99456 only. This is a prerelease, not full media-center parity.
