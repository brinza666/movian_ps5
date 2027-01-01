# Linux Movian look-and-feel parity for PS5

Owner direction: make PS5 look recognizably like Linux Movian where
usability is preserved. Keep working PS5-specific improvements; no
wholesale rewrite or replacement of playback, plugin or settings models.

## Reference audit

Official M7 7.0.273 was opened in an isolated offline Linux-compatible
runtime at 1280×720. The review captured the home, global settings,
12 settings categories including scroll states, selected deeper font/
metadata provider pages, plugin and browser surfaces, and compared actual
PS5 captures and current UI source. Offline catalog and network discovery
were empty; not every nested chooser/action or value was exercised.
The declared PS5 settings inventory counted 180 rows, including 51
handler IDs, one explicit pending SMB attribute handler, eight child
pages and 120 placeholders. A handler ID is not a hardware acceptance pass.
See the existing [M7 capability inventory](M7_CAPABILITIES.md),
[planned options](PLANNED_OPTIONS.md) and [UI work list](UI_WORK_LIST.md).
Original reference captures and full matrix are kept privately; no
bundled reference artwork, fonts or texture are being copied.

## Visual map and implementation

| Reference surface | Adaptation to PS5 |
|---|---|
| Home | Center page title and clock, full-width search, familiar large white original service icons in five columns, soft gray focused tile |
| Backdrop | Original subtle texture cached once, quiet monochrome surfaces, accessible flat alternative; no per-frame decoding |
| Global settings | Full-width icon-led category rows, slim separators, clear scrollbar; category opens separate page and Back restores selected focus |
| Settings pages | Left label, right value, differentiated toggle/slider/chooser/action/child rows; grouping and visible pending items |
| Plugins | Distinct discovery, installed catalog, details, settings, ZIP picker and content; use large artwork, clear labels and existing asynchronous worker |
| Library/browser | List/grid parity, readable filenames, metadata in details, selected path identity across sort/reorder |
| Playback | Quiet title/time/track OSD and distinct transport actions; preserve actual decoder, audio/seek behavior and native controls |

PS5 advantages to retain: L1/R1 shortcuts, controller focus and Back,
explicit modal commit/cancel when useful, hardware decoding, USB/title
data sources, configurable seek and volume, tested RAM-cache constraints,
existing file/plugin model and worker cancellation, and accurate feature
status. Desktop defaults (e.g. SMBv1, desktop RAM/peer budgets) are not
requirements. Preserve safe-area legibility and avoid business-level
engineering footer in normal navigation; expose build ID via About or
diagnostics and keep optional controller hints.

## Priority slices

1. **Foundation/theme toggle**: original artwork and cached backdrop,
   theme metrics/palette, center title/clock, preserve existing layout
   as rollback and all settings/controls. Host UI snapshots at 1920×1080.
2. **Home + settings**: icon grid and full-width settings categories/rows.
   Test focus at incomplete rows, wrap/Back, one working setting change,
   Cancel and persistence; no pending feature presented as active.
3. **Plugin and directory surfaces**: shared artwork/list/grid, title
   and context action clarity. Verify fixture → source → playback → Back
   without losing focus, and actual local ZIP install.
4. **Dialogs + player OSD**: non-blocking overlays, title/clock/track/
   transport, safe-area, preserve frame/PCM/seek results of controlled
   H264/AAC, HLS and torrent fixtures.
5. **Appearance preferences**: font size, safe area, loading indication,
   list wrap and optional local background; implement real consumers then
   settings with bounded limits.
6. **Functional backlog**: prioritize actual playback-critical settings
   separately from visual work; observe each option/range and test it.
   Defer custom GLW execution, providers, discovery, screensavers and
   desktop-only options whenever implementation is stalled.

Acceptance per slice: preserve current working code, review diff,
host UI/navigation/STPP tests, full native/host checks, before/after
capture and actual target verification where available; record exact
build, tests and unresolved work. Compare idle/playback draw performance
against baseline; no per-frame allocations/decode. Meaningful labels
roughly 28–32 px at 1080p and a TV-safe margin. Controller input and
playback paths must not regress. After two failed attempts, document and
downgrade the blocker rather than stall unrelated work.

### Stage 1 implementation
An opt-in M7-inspired Home is available under Settings > Look and feel > Home
appearance (PS5). Classic PS5 remains the reversible default. Original
geometric icons, centered title and clock, search and focus use the existing
Canvas primitives. Controller behavior and all destination identities stay
unchanged. Shared-code host UI tests and native console navigation/render
were verified. Settings and catalog re-layout remain subsequent slices.

### Stage 2 settings implementation
The same opt-in Home & settings appearance has been extended to the full-width
Global settings category list and individual settings pages. The original
controller/category/child-page handlers, dialogs and stored values are unchanged.
Unavailable settings remain labeled Pending. The shared-code focused host test
covered all 14 categories, nested-page return, cancellation and persistent
value changes/restoration. Native screenshots confirm the categories, Video
settings and a chooser; the bundled local HEVC sample still reaches EOF.
Plugin/catalog and player re-layout remain subsequent slices.

### Stage 3 implementation
The same opt-in interface appearance now styles plugin catalog, repository
category and item pages, ZIP picker, plugin routes, and local media list/grid.
Controller selection, paging, details/import and file identities remain.
Focused actual shared-code controller tests used synthetic plugin/catalog
and file fixtures. Native PS5 screens confirm installed plugin catalog,
scrolling, local sample route, and plugin details with separate artwork and
label/value columns, including a real-console overlap correction.

### Stage 4 implementation
The M7-inspired player transport is now selectable through the existing
Interface appearance preference. The transport uses original control
glyphs and a clearer seek focus, keeps actual controller/audio/subtitle/
settings actions and original timing, and leaves hidden picture rendering
unchanged. A software MPEG-1 fallback opacity defect was corrected and
verified with a generated silent moving test fixture in the actual shared
player host test, including seek preview/cancel/commit and Classic rollback.
Native PS5 HEVC test reached EOF under the new appearance; transport
pause/resume and cancelling seek preview retained the position. A straight
run delivered all 288,768 PCM frames, zero drops. A paused run submitted
244,736 of 288,768 decoded PCM frames (existing pause queue clear accounts
for some loss; further pause/audio continuity investigation pending).

### Stage 5 choice dialogs and pause continuity
The opt-in M7 appearance now includes bounded scrolling choice dialogs
(up to ten visible rows), explicit saved-versus-preview values, numeric
slider endpoints, and pending states. The host test reached all 13 disk
cache choices, canceled without mutation, committed and reloaded a fixture
value, and restored it. Native RAM cache choices and the 4–32 peer-request
slider were previewed then canceled; saved Auto and 16 remained unchanged.
Tracker protocol and remote-control setting labels show the actual values.

The separate pause fix preserves queued PCM and playback counters (the old
clear reset both) and pauses new decoder work at packet boundaries.
Host sample-order tests pass. Native 1080p HEVC paused picture was
pixel-identical during the pause; after seek preview cancel/resume,
all 288,768 PCM frames were decoded and submitted, zero ring drops,
180 hardware video frames, EOF. Paused committed seek also resumed and
reached EOF without stalling; exact seek landing still needs dedicated
keyframe/PTS testing. No claim of audibility from counters alone.
