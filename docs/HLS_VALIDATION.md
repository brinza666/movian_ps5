# HLS target validation (2027-01-01)

Historical v76 diagnostic: **experimental fragmented MP4 VOD demonstrated.** The updated v77 guarded acceptance is below. No external media or credentials were used.

| Controlled 12-second H.264/AAC fixture | PS5 result |
| --- | --- |
| MPEG-TS HLS, original worker stack | Earlier HW and SW runs exited after first picture |
| MPEG-TS HLS, explicit 1 MiB worker stack | First segment decoded to PCM; exit during second-segment transition |
| MPEG-TS HLS, same stack, HTTP persistence and parallel segment fetch disabled | Same failure |
| Fragmented MP4 HLS, same stack and connection options | Two segments and init fetched; 360 video frames, 577,536 PCM frames submitted, zero drops; playback ended, title still running |

The fMP4 fixture was a remux of the same synthetic MP4 with AAC. Its
first captured moving picture was at 4.967 seconds and the last at
11.967 seconds. This establishes a bounded VOD path but not live,
master-playlist, encrypted, HTTPS, general MPEG-TS, or internet-stream
compatibility. The isolated diagnostic build is not the shipping code.
The known-good audio-pacing build was restored and reverified on console.

Next: validate and limit direct fMP4 media playlists and child demux
formats before enabling that path, then test multi-segment VOD,
cancellation and rolling live. Preserve the TS guard. Defer the TS
second-segment failure for separate silent-TS/standalone-TS diagnostics;
do not infer the cause merely from the last successful packet.

## v77 release candidate (guarded fMP4)

The earlier unrestricted diagnostic is superseded by v77, which validates
actual playlist parsing (including reloads), requires a whole-file
initialization section before media, rejects master/renditions, keys,
byte ranges, discontinuities and low-latency partial segments, and
verifies the probed child format is MOV/MP4. The PS5 app also restricts
protocol/format selection and uses an explicit decoder stack. Local TS
support is not removed. HTTPS HLS and HLS seeking are not offered.

Controlled firmware 4.03 PS5 acceptance of public v77 code **e0a46b7**
with only the owner-specific QA plugin asset temporarily retained:

- Direct two-segment fMP4 HLS VOD: picture 5.167 → 11.967 s,
  360 hardware frames, 577,536 PCM frames submitted, zero drops, EOF.
- TS without MAP, TS disguised as MP4 with fake MAP, master playlist and
  encrypted playlist: four invalid-data refusals, same running title.
  TS without MAP, master and encrypted playlist were rejected before
  fetching segment/key/child playlist. The mislabeled TS was probed but
  refused without invoking the TS child demux.
- Rolling clear fMP4 live test: generated 48 s H.264/AAC source in
  2 s segments, no ENDLIST, advancing window starting at nonzero
  media sequence. The player loaded sequence 6 through 23 and repeatedly
  refreshed the playlist. Normalized elapsed time advanced to 35 s;
  1,080 hardware frames, 1,725,440 PCM frames submitted, zero drops.
  Source was intentionally exhausted and the bounded reload policy ended
  playback; the title remained alive. This is not a continuous internet
  broadcast or indefinite-live guarantee.
- Direct HTTP MP4 regression after live: 360 hardware frames, 576,528
  PCM submitted, zero drops, EOF, same PID.

Prerelease scope: clear **direct HTTP fMP4** VOD and controlled rolling
live test. No general TS, master playlist, encrypted/DRM, HTTPS HLS,
discontinuity, LL-HLS or HLS seek acceptance. See the pinned
[VLC PS5 reference](VLC_PS5_REFERENCE.md) for a separate TS diagnosis
and future timestamp-aware audio/clock work.

Additional target checks on the same release binary:
- Live fMP4 replay canceled during active playback; native close completed
  after 241 hardware frames and returned to the plugin list, same PID.
- **Ordinary HTTP MPEG-TS** (concatenation of the exact two synthetic
  segments used in the failed HLS case): 120 hardware frames, 193,536 PCM
  frames submitted, zero drops and clean EOF. This narrows the segmented
  TS failure; ordinary TS is not disabled.
- Restored the unmodified public Local samples plugin, verified **28/28**
  packaged files, relaunched and played bundled 1080p hardware HEVC to EOF:
  180 hardware frames, 288,768 PCM frames, zero drops. Public release
  archive build footer matches the tested binary.

## Segmented MPEG-TS packet-only isolation
A private diagnostic build of the pre-guard FFmpeg 6.1.2 HTTP/HLS stack read
two generated MPEG-TS segments, with no decoder creation or audio/picture
output. `avformat_open_input`, 309 `av_read_frame`/unref operations (120
video + 189 audio), EOF and cleanup succeeded in both an isolated Linux
6.1.2 build and on the PS5 using a 1 MiB worker. The fixture server observed
exactly three GETs (playlist and two segments). The diagnostic deliberately
skipped `avformat_find_stream_info` and moved opening into the worker: it
narrows the prior playback failure but does not establish consumer fault
or prove TS HLS playback. Next isolate stream-info probing with otherwise
identical packet-only instrumentation, then packet consumption if warranted.
The normal build with guarded fMP4-only HLS was restored; the private probe,
fixture address and unguarded build are not published.

## TS stream-info differential
An otherwise identical private packet-only run added
`avformat_find_stream_info` with the production 1 MiB probe / 1 second
analysis settings, still on the same worker. Actual PS5 log confirmed
`avformat_open_input rc=0 streams=2` and
`avformat_find_stream_info rc=0 streams=2`, then all 309 packets
(120 video and 189 audio), clean EOF/cleanup, exactly three HTTP requests
and no process exit. Matching Linux FFmpeg 6.1.2 probe passed as well.
This eliminates basic stream-info probing in this same-worker fixture,
not cross-thread handoff or application consumers. A host-only audio
decode/resample follow-up using the same two segments produced 189 AAC
frames and 193,536 PCM frames at 48 kHz, clean EOF. Next test that private
audio-only path on the console, without video or AudioOut; then identify
remaining differences. Restore guard after every probe; no claim that
full TS HLS playback is working.

## TS native audio-only differential
An isolated diagnostic added AAC decode and stereo float resampling (48 kHz)
to the successful stream-info packet-only probe. No application video decoder,
hardware picture, AudioOut or external provider traffic. PS5 open and
stream-info returned success, AAC decoder open returned 0, all 309 packets
(120 video and 189 audio), 189 decoded AAC frames and 193,536 resampled
PCM frames completed, then decoder/resampler and demux cleanup reached EOF.
Exactly three GETs for the owned synthetic fixture, same process survived.
This narrows the prior playback failure further; thread ownership, video
decode/BSF, output and timing integration remain unverified. Next isolate
opening from reading across the actual thread boundary before a combined
playback attempt. Normal guarded build restored after this one-run test.

## TS caller-to-worker handoff differential
The private audio-only diagnostic was repeated with caller-side format open,
stream-info and AAC decoder initialization, followed by a 1 MiB worker
consuming and cleaning those contexts. Actual PS5 log confirmed each caller
open succeeded, worker consumed all 309 packets (120 video, 189 audio),
decoded 189 AAC frames, resampled 193,536 PCM frames and reached clean EOF.
Exactly three GETs for the local synthetic fixture. Same process survived.
Matching FFmpeg 6.1.2 host probe passed. This narrows the prior playback
failure beyond basic handoff, audio and demux; video decoding/output and
integration remain. The next prepared host-only H.264 software diagnostic
also decoded all 120 video frames without scaler/hardware/picture/AudioOut.
Native acceptance of that next step remains pending. Guard restored.
