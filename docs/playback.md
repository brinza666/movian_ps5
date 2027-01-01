# Playback

> Dated observations and proposals. See the [current queue](PORTING_PLAN.md) and [verified results](STATUS.md). Follow [AGENTS.md](../AGENTS.md) for Linux commands and console access.

**This binary plays MPEG-1 program streams** (`.mpg` / `.mpeg` / `.mpv` /
`.m1v`) with pl_mpeg, CPU YUV→RGBA, and 48 kHz stereo AudioOut.
Resume, seek step, volume/mute, and an OSD menu (Options) are in this
binary. `v0.7.0` **links** a small static FFmpeg 6.1.2 (H.264, AAC, MP2,
MP3, MPEG-1/2, file protocol, MP4/MKV/TS/AVI demux). That path is
**linked, not TV-proven**. MPEG-1 via pl_mpeg remains the fallback.

## Target formats (Phase 2+)

| Kind | Now | Goal |
| --- | --- | --- |
| MPEG-1 video + MP2 | **in `app/`** | keep |
| H.264 / AAC / MP4 / MKV | **linked in `v0.7.0`** | TV unproven |
| HEVC HW | no | `libSceVideodec2` |
| Other containers | no | FFmpeg demux |
| Subtitles | no | SRT first |
| BitTorrent | no | Phase 3 |

## Hardware decode

PS5 titles can load `libSceVideodec2` (sysmodule 207). VLC’s
`ps5/modules/ps5vdec.c` and `archive/splicer/src/hwdec.c` are the
references. Software fallback must remain.

## Errors

When a file cannot be opened, show the path and `errno` / sce error on
screen and in `/download0/movian-ps5.log`. Never claim “unsupported 4K
HDR” until the HW path is live.
