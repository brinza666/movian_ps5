# HLS target validation (2027-01-01)

Status: **experimental fragmented MP4 VOD demonstrated; general HLS remains
guarded in the published build.** No external media or credentials were used.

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
