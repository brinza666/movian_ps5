#!/usr/bin/env python3
"""Narrow PS5 HLS to direct, clear fragmented MP4 on every playlist reload.

FFmpeg 6.1.2 only. The native TS subdemux path has a confirmed console exit.
The guard operates on the bytes actually parsed, not a separate URL sniff.
Local MPEG-TS and other non-HLS inputs retain their original demuxers.
"""
from pathlib import Path
import sys
p=Path(sys.argv[1])/'libavformat/hls.c'
s=p.read_text()
marker='/* MOVIAN_FMP4_HLS_ONLY */'
if marker in s:
    if 'MOVIAN_FMP4_DEMUX_ONLY' not in s or 'MOVIAN_FMP4_SEGMENT_ONLY' not in s:
        raise SystemExit('Incomplete HLS guard patch')
    raise SystemExit(0)

def change(old,new):
    global s
    if s.count(old)!=1:
        raise SystemExit('Unexpected FFmpeg 6.1.2 HLS source anchor')
    s=s.replace(old,new,1)

change('''        ff_get_chomp_line(in, line, sizeof(line));
        if (av_strstart(line, "#EXT-X-STREAM-INF:", &ptr)) {''','''        ff_get_chomp_line(in, line, sizeof(line));
        /* MOVIAN_FMP4_HLS_ONLY */
        if (av_strstart(line, "#EXT-X-STREAM-INF:", NULL) ||
            av_strstart(line, "#EXT-X-I-FRAME-STREAM-INF:", NULL) ||
            av_strstart(line, "#EXT-X-MEDIA:", NULL) ||
            av_strstart(line, "#EXT-X-SESSION-KEY:", NULL) ||
            av_strstart(line, "#EXT-X-KEY:", NULL) ||
            av_strstart(line, "#EXT-X-BYTERANGE:", NULL) ||
            !strcmp(line, "#EXT-X-DISCONTINUITY") ||
            av_strstart(line, "#EXT-X-PART", NULL) ||
            av_strstart(line, "#EXT-X-PRELOAD-HINT:", NULL) ||
            av_strstart(line, "#EXT-X-SKIP:", NULL)) {
            ret = AVERROR_INVALIDDATA;
            goto fail;
        }
        if (av_strstart(line, "#EXT-X-STREAM-INF:", &ptr)) {''')
change('''            ff_parse_key_value(ptr, (ff_parse_key_val_cb) handle_init_section_args,
                               &info);
            cur_init_section = new_init_section(pls, &info, url);''','''            ff_parse_key_value(ptr, (ff_parse_key_val_cb) handle_init_section_args,
                               &info);
            /* Only one whole-file init section per playlist snapshot. */
            if (cur_init_section || info.byterange[0] || !info.uri[0]) {
                ret = AVERROR_INVALIDDATA;
                goto fail;
            }
            cur_init_section = new_init_section(pls, &info, url);''')
change('''            if (is_segment) {
                struct segment *seg;
                ret = ensure_playlist(c, &pls, url);''','''            if (is_segment) {
                struct segment *seg;
                /* MOVIAN_FMP4_SEGMENT_ONLY */
                if (!cur_init_section || key_type != KEY_NONE) {
                    ret = AVERROR_INVALIDDATA;
                    goto fail;
                }
                ret = ensure_playlist(c, &pls, url);''')
# Existing failure path bypasses success cleanup for prior playlist segments.
change('''fail:
    av_free(new_url);
    if (close_in)''','''fail:
    if (prev_segments) {
        free_segment_dynarray(prev_segments, prev_n_segments);
        av_freep(&prev_segments);
    }
    av_free(new_url);
    if (close_in)''')
# Force real probed child format, not a suffix or a claimed MAP.
change('''        if (seg && seg->key_type == KEY_SAMPLE_AES) {
            if (strstr(in_fmt->name, "mov")) {''','''        /* MOVIAN_FMP4_DEMUX_ONLY */
        if (in_fmt != av_find_input_format("mov")) {
            avformat_free_context(pls->ctx);
            pls->ctx = NULL;
            return AVERROR_INVALIDDATA;
        }
        if (seg && seg->key_type == KEY_SAMPLE_AES) {
            if (strstr(in_fmt->name, "mov")) {''')
p.write_text(s)
