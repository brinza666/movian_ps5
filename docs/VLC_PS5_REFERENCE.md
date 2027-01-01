# VLC for PS5 reference review

Pinned [ZiZc3/VLC at 7f104ab](https://github.com/ZiZc3/VLC/tree/7f104abb5a88dd675b60261769dc86d5dfb0a0d4).
GPL-3 repository; check individual module licenses before copying code.
This review is architectural; no VLC code or binaries were copied.

## Distinguish the pipelines
- [FFmpeg dependency build](https://github.com/ZiZc3/VLC/blob/7f104abb5a88dd675b60261769dc86d5dfb0a0d4/ps5/deps/build-deps.sh)
  builds FFmpeg 8.1.2 with networking disabled. VLC uses its own adaptive
  HLS/DASH and MPEG-TS demux modules ([plugin list](https://github.com/ZiZc3/VLC/blob/7f104abb5a88dd675b60261769dc86d5dfb0a0d4/ps5/plugins.txt)),
  and forces adaptive access via its console HTTP implementation.
  A functioning VLC HLS path therefore does not validate our FFmpeg
  6.1.2 HLS/TS pipeline. Do not copy its decoder wholesale.
- [Player implementation](https://github.com/ZiZc3/VLC/blob/7f104abb5a88dd675b60261769dc86d5dfb0a0d4/src/player.cc):
  per-block audio PTS, bounded queue, silence for early audio and
  late-audio correction against the playback clock. Movian has bounded
  PCM backpressure and seek-preroll trimming but not general per-block
  clock correction. This is a useful independent next improvement.
- [PS5 hardware video module](https://github.com/ZiZc3/VLC/blob/7f104abb5a88dd675b60261769dc86d5dfb0a0d4/ps5/modules/ps5vdec.c):
  Annex B packetization, reset and keyframe restart, timestamp/frame
  state clearing and header resend. Movian already has analogous native
  hardware paths; isolate the transport/demux failure first.
- VLC's PS5 patches cover prompt adaptive-request cancellation,
  network buffering/startup budgets, and recovering from clock
  discontinuities. These are separate acceptance targets.

## Next bounded tests
1. Run the same generated two TS segments concatenated through ordinary
   TS demux to EOF, separately from HLS.
2. Run an isolated packet-only two-segment HLS probe (no decoder or PCM)
   on a disposable private candidate with precise read markers. If it
   exits, investigate the HLS subdemux/transport instead of video/audio.
   Otherwise test silent TS HLS then inspect packetization/timestamps.
3. Keep the public fMP4-only guard until TS is independently verified.
4. Use synthetic timestamp-jump and A/V drift tests before changing
   clock policy; compare current results rather than copying timings.

**First experiment completed:** v77 ordinary HTTP TS used the exact
concatenation of the first two synthetic TS HLS segments (4.021 s).
It reached EOF with 120 hardware frames and 193,536 PCM frames, zero
drops, same running title. Therefore prioritize the second experiment
(packet-only segmented HLS); do not replace functional standalone TS,
AAC or hardware decode code.
