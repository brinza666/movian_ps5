# Development roadmap

Updated 2027-01-01. The goal is to accumulate real working functionality across the application, not to let one difficult feature hold every other milestone.

## Status vocabulary

- **Verified (host):** a reproducible fixture exercises the relevant consumer.
- **Verified (console):** fresh runtime evidence for a specific build and test. Startup, playback and seek are distinct checks.
- **Historical:** previously observed on an older build; regression verification is still needed.
- **Ready:** concrete independent acceptance test exists.
- **Deferred:** attempts stalled; preserve evidence and a resume trigger.

## Milestones

| ID | Goal | Current evidence | Next acceptance |
| --- | --- | --- | --- |
| M01 | Reproducible native build / release | Public full host build and CI pass; private baseline 24/24 upload and Home screen verified | Document public build prerequisites, package hash and launch identity. No release label without exact runtime evidence. |
| M02 | UI, settings and library | Home screen rendered; historical shared settings and controls | Independent seek preferences, scoped plugin removal, controller navigation and persistence; expose only functioning controls. |
| M03 | Local and network media | Historical local/SMB2/FTP playback and PCM | Current local short fixture with hardware/software path, EOF and tracks; SMB2/FTP fixtures repeat separately. |
| M04 | Plugin lifecycle and session | Host fixtures for install, removal, storage and login | Cookie expiry and recovery, upgrade with controlled package, sign-out and reload; no real user credentials in tests. |
| M05 | BitTorrent and URI routing | Host cache/peer tests; historical short RAM playback | Independent URI/magnet file-selection tests and synthetic peer fixtures. Sustained and rolling seek are distinct tasks. |
| M06 | STPP interoperability | Host wire vectors and older viewer acceptance | Fresh console navigation, controlled setting update, resource paths, playback control and screenshot evidence. |
| M07 | Release quality and parity | Public CI and source-only preview | Broader format/subtitle settings, discoverability, accessibility and staging/rollback. |

## Working batch A — small, independent steps

| Task | Priority | Status / acceptance |
| --- | --- | --- |
| A01 | High | Cookie expiry and capacity: Verified (host): short-lived cookies no longer exhaust the jar; live cookies stay intact. Red-before/green-after regression. |
| A02 | High | Implemented, verified (host): independent PS5 preset preferences inherit the shared step by default, persist separately, and feed player controls. Fixed L2/R2 60-second shortcuts unchanged. Console exercise pending. |
| A03 | Medium | Verified (host): oversized action messages and embedded NUL names rejected; valid wire vectors unchanged. |
| A04 | Medium | Existing host fixture covers scoped uninstall, other media and plugin isolation, symlinks, deep-tree failure and retry. Console acceptance pending. |
| A05 | High | Current short local HEVC fixture playback, advancing hardware/PCM/time and EOF, using owned test media. Console authorization required. |

## Deferred / resume queue

| Task | State | Resume trigger |
| --- | --- | --- |
| D01 authenticated +60 s rolling-cache seek | Unresolved; prior 30-second timeouts and missing wanted piece. No unique root cause established. | Fresh filtered trace showing the wanted piece/alternate; reproduce in synthetic multi-peer fixture; stronger-model review if needed. |
| D02 Remote Play video | Transport reached streaminfo but delivered no video; internal frame capture worked. | Owner confirms picture permission or new independent stream evidence. |
| D03 Full subtitle rendering, discovery, remaining settings | Scope and dependencies vary. | Select one concrete independent feature with reference behavior and tests. |

When an item has two substantive attempts without new relevant evidence, defer the item and move to another ready task. Record stable ID, last attempt, files/commit, exact test and result, blocker, prerequisite, resume condition and acceptance criteria. A quota, lease or unsafe deployment is not a failed feature and must not bypass security or data protections.

See [porting plan](PORTING_PLAN.md), [planned settings inventory](PLANNED_OPTIONS.md) and [status](STATUS.md) for detailed context.

## Working batch B — desktop-reference controls (host acceptance)

| Task | Progress | Next evidence |
| --- | --- | --- |
| B01 / S114 | Primary Max cache size per torrent chooser now drives the existing verified rolling-cache budget, with RAM/disk-specific bounds and persisted presets. | Reopen settings and confirm effective allocation on controlled console fixture. |
| B02 / S115 | Clear cache action releases only the inactive transfer's owned cache; refuses active transfer/playback; no directory sweep; isolation guard host tested. | Use disposable controlled transfer/cache, verify idle release and unrelated files unaffected. Exact full desktop cache semantics remain separate. |
| B03 / S018 | Added Master volume for Up/Down in playback, with backwards-compatible PS5 seek default. Host persistence and clamped volume tests. | Verify controller volume change while local clip plays, reset and restart. Per-file volume and channels remain pending. |

Fresh official M7 7.0.273 was run offline in a private Ubuntu environment. Observed desktop settings expose a per-torrent cache budget, clear cache, and the Master volume / Per-file volume / Channel +/- chooser. PS5 choices deliberately stay within supported consumers; desktop values are design evidence, not copied code or a promise of identical bounds.

## Working batch C — playback banner and file-browser order

| Task | Status / acceptance |
| --- | --- |
| C01 / S011 | Automatic startup banner duration follows the selected preset; Off leaves manual controls, pause/EOF and error status available. Test 0/5/10-second boundaries and settings reload; target render pending. |
| C02 / S012 | Startup title visibility; explicit transport/status title remains. Settings persistence tested; target visual acceptance pending. |
| C03 / S014 | Display selected audio language and format plus actual subtitle Off state; subtitle rendering and description remain deferred. Settings persistence tested; target render pending. |
| C04 / S079 | Ignore leading case-insensitive English “The ” in media filename ordering. Preserve displayed names/paths, ties, folder priority and date ordering. Local bounded-directory and persistence regression; isolated FTP service fixture passed cached-listing refresh, and optional SMB2/FTP fixture extended (SMB2 pending). |

Batch B acceptance on the separate private console build based on the private baseline: master volume 100→95→100 during local HEVC fixture, mode and 32 MiB RAM cache setting persisted across restart, empty-cache clear action clicked; actual inactive cache eviction is host-only. All original preferences restored. Not evidence of an exact public binary or all desktop features.

## Working batch D — live video geometry and navigation
| Task | Status / acceptance |
| --- | --- |
| D04 / S019–S023 | Global zoom, independent axis scales and vertical/horizontal pan; applied by the common compositor for hardware/software playback. In-player Video adjustments panel changes the displayed picture during playback, with single reset restoring fitted geometry. Host geometry, extreme input, persistence and reset regression passed; target visual acceptance pending. |
| D05 / S084 | M7-default list wrapping; supported media, settings, plugin/torrent and player lists honor On/Off while grid and page jumps remain bounded. Host regression covers first/last, empty/single row, section skipping and persistence; target UI pending. |

Batch C private console acceptance: default banner/title rendered; Title Off hid only automatic title, AAC track/status appeared, duration Off hid automatic overlay while manual controls remained accessible. Local disposable filename sort changed order and restored. All four settings survived restart, original values restored. This is separate from exact public build; timer boundaries were host-tested and subtitle/SMB2 rendering remain pending.

## Working batch E — plugins, HTTP playback, torrent buffering (owner priority)
| Task | Status / acceptance |
| --- | --- |
| E01 | Standard API v2 `page.type=video`, `page.source`, `videoparams:`, direct HTTP video and redirect handoffs now produce bounded player rows. Multiple sources are listed separately. Malformed URLs, unsupported request headers, and protected/unknown schemes fail safely. |
| E02 | Clear HTTP MP4: exact private console build scraped a synthetic M3U over HTTP and played its selected H.264/AAC source, moving frames 2.3–9.93s, EOF 11.97s/360 frames, PCM 576528 submitted, zero drops. No private URLs in public source; public binary built separately. |
| E03 | HTTPS direct byte-range reader: bounded 512 KiB cache, exact response status/range/total validation, same-origin redirects only and no credential forwarding. Host tests passed; actual HTTPS service playback pending. |
| E04 | HLS transport compiled and fetched playlist plus first TS segment on console. Both hardware and software decoder attempts rendered one frame then title exited, before PCM/EOF. Disabled HLS player entry until decoder stability is corrected; no live/HLS success claimed. Linux official Online TV 1.0.28 did play synthetic HLS and MP4, establishing reference. |
| E05 | Auto RAM cache now uses a byte budget up to 16 MiB for common piece sizes (bounded slot count; two-piece preload unchanged). At 256 KiB, 2 MiB→16 MiB. Existing controlled multi-peer, DHT, private-torrent exclusion, Matroska and rolling-seek host tests pass. Five-second equivalent read (12.5 MB from prefilled verified cache) failed on old 2 MiB window, passed with new buffer; actual target network throughput pending. |
| E06 | Optional bundled QA route and official Online TV host fixture: actual untouched official plugin v1.0.28 parsed synthetic M3U through a mocked HTTP response using generic module/item compatibility; XML parsing and optional item actions remain unavailable. Console bundled QA performed real HTTP M3U request. |

Batch D private console visual acceptance (combined build): opened live Video adjustments, changed zoom 125%, vertical scale 90%, vertical pan +5%, horizontal scale 110%, horizontal pan -5%; picture visibly transformed, then reset all values and fitted picture. Media list Up at first wrapped to last, Down returned first. No additional setting work blocks streaming priorities.

Next HLS investigation: reproduce first-frame exit on TS/AAC HLS without user data, collect target-specific crash evidence and separate demux, audio frame and presentation layers. Stop after two attempts without new evidence, retain a precise resume trigger. Do not retry unbounded scrapers. Reference [Buksa's documentation](https://buksa.github.io/movian-docs/), [DevKit](https://github.com/Buksa/movian-devkit) and [Plugin SDK](https://github.com/Buksa/movian-plugin-sdk).

## Working batch F — TorrServer-inspired rolling seek
- Real controlled PS5 plugin → private torrent descriptor → file picker → tracker/peer → progressive hardware H.264/AAC rolling playback. 122 MB synthetic MKV, 256 KiB pieces, 120 seconds, 8.15 Mbit/s.
- [TorrServer reference comparison](TORRSERVER_COMPARISON.md) records bounded head/tail cache change, same startup threshold, host regressions and actual PS5 A/B first-picture/seek timings.
- Tests use only generated media; a real external swarm, source-specific availability and broader supported plugin routing remain distinct acceptance tasks.
