# TorrServer reference and native torrent performance
Reference: [YouROK/TorrServer](https://github.com/YouROK/TorrServer), GPL-3, inspected at [e685e2c7](https://github.com/YouROK/TorrServer/tree/e685e2c7a735814a969e19df9b4953ae887ecdab). This is an upstream Go torrent-stream server with HTTP delivery. It is not evidence that that upstream build runs directly on PS5. We reuse proven design principles in the existing native C++ implementation, not a copied server or unreviewed binary.

## Architecture comparison
- [Preload](https://github.com/YouROK/TorrServer/blob/e685e2c7a735814a969e19df9b4953ae887ecdab/server/torr/preload.go): separate responsive beginning/end readers, bounded according to cache settings.
- [Cache](https://github.com/YouROK/TorrServer/blob/e685e2c7a735814a969e19df9b4953ae887ecdab/server/torr/storage/torrstor/cache.go): protect head/tail pieces from eviction and weight current reader requests/read-ahead.
- [Defaults](https://github.com/YouROK/TorrServer/blob/e685e2c7a735814a969e19df9b4953ae887ecdab/server/settings/btsets.go): 64 MiB cache, 50% preload, 95% reader read-ahead, 25 connections. PS5 has a different resource budget; do not blindly copy those values.

## Native implementation
The existing 16 MiB Auto RAM cache now reserves at most one eighth of its slots, bounded by 2 MiB (piece-aligned), for EOF/index data. At 256 KiB pieces: 56 rolling slots (14 MiB) and 8 protected tail slots (2 MiB). Startup remains two verified pieces, no extra allocation. Requested pieces take priority; once startup is ready, otherwise idle peers can warm the independent tail. Explicit cache budgets, disk and complete small-file behavior remain unchanged.

Host red/green regression: in a 400-piece control, requesting tail piece 399 evicted currently useful head piece 15 with the old single modulo ring, but not with the separate tail reservoir. All independent piece-cache, multi-peer/DHT/private-exclusion and optional sequential/rolling Matroska tests passed. This is a read/cache strategy improvement, not a claim of improved arbitrary internet swarm speed.

## Reproducible target experiment
Use original generated diagnostic H.264/AAC video, a private torrent with a controlled local peer and tracker, 256 KiB pieces. The optional Local samples QA server route requests the descriptor through the same HTTP plugin handoff. No external media or accounts. Record exact private build, verified package, first hardware picture time relative to start, requested seek target and actual returned frame, PCM/EOF, and server piece order. Both baseline and candidate use Auto settings. Keep the public branch sanitized and separate from the local acceptance build.

| Metric | Baseline private test | Tail-reservoir private test |
| --- | ---: | ---: |
| Media | 122,345,120 bytes, 120s, 8.15 Mbit/s | same |
| RAM cache and startup | 16 MiB / two verified pieces | same |
| Transfer start → first hardware frame | 120 ms | 170 ms |
| +60-second seek operation | 261 ms | 40 / 60 ms (two runs) |
| −60-second seek operation | 181 ms | 140 / 120 ms (two runs) |
| Tail piece 466 | first fetched on forward seek | fetched during initial background fill |

One baseline and two repeat candidate LAN runs, not a statistical guarantee. Candidate startup was 170 ms on both runs. Target captures show actual moving pictures after both seeks and EOF on all three runs. No long cache wait was observed in the sampled diagnostic intervals. Baseline AudioOut logged zero dropped PCM frames; candidate logged 4,225 (~88 ms at 48 kHz) on the first run and 129 (~2.7 ms) on a fresh repeat. This is a separate audio pacing/overrun follow-up, not a zero-drop audio claim. The tail reserve trades a small part of sequential headroom for faster index seeks; the remaining rolling window is still substantially larger than the original 2 MiB Auto behavior.

## PCM pacing follow-up (2027-01-01)

A subsequent controlled playback of the same 120-second rolling-cache fixture
applied a nonblocking demux-packet pacing threshold and removed timestamped
audio preceding the requested torrent seek position. The ring remains one
second and the cache budget is unchanged. The host regression preserves
256,000 PCM frames through repeated ring wrap with a slow consumer.

On PS5 the +60/-60 seek demux operations each took 100 ms. Playback reached
EOF (3,647 hardware frames including seeks); 4,505,360 PCM frames were
submitted, **zero dropped**, peak queued 8,448 frames (176 ms). The 6,128
pre-target samples intentionally discarded are distinct from overflow drops.
This is one target run, not a guarantee of internet-swarm performance.
