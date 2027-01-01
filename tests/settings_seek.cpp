// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>

int main()
{
    using namespace movian::settings;
    mkdir("download0", 0700);
    // Previous profiles lack the two new keys. Both directions must inherit.
    std::ofstream("download0/settings.txt") << "seek=30\n";
    load();
    assert(seek_seconds(-1) == 30 && seek_seconds(1) == 30);
    assert(seek_override_choice(-1) == 0 && seek_override_choice(1) == 0);
    set_seek_override(-1, 1); // 5 s
    set_seek_override(1, 4);  // 60 s
    assert(seek_seconds(-1) == 5 && seek_seconds(1) == 60);
    load();
    assert(seek_seconds(-1) == 5 && seek_seconds(1) == 60);
    assert(get().seek_step == 30);
    set_seek_override(-1, 0);
    assert(seek_seconds(-1) == 30 && seek_seconds(1) == 60);
    set_seek_override(1, 500); set_seek_override(0, 2);
    assert(seek_seconds(1) == 60);
    load();
    assert(seek_seconds(-1) == 30 && seek_seconds(1) == 60);
    std::ofstream("download0/settings.txt") << "seek=10\nseek_backward=9999\nseek_forward=-1\n";
    load();
    assert(seek_seconds(-1) == 10 && seek_seconds(1) == 10);
    assert(get().up_down_mode == 0); // legacy controller behavior
    get().up_down_mode = 1;
    get().volume = 97;
    assert(adjust_master_volume(1) == 100);
    assert(adjust_master_volume(1) == 100);
    assert(adjust_master_volume(-1) == 95);
    load();
    assert(get().up_down_mode == 1 && get().volume == 95);
    get().volume = 2;
    assert(adjust_master_volume(-1) == 0);
    load();
    assert(get().volume == 0);
    assert(get().banner_seconds == 5 && get().banner_title && !get().banner_audio_subtitles);
    assert(info_banner_visible(4999, false) && !info_banner_visible(5000, false));
    set_banner_duration_choice(0);
    assert(!info_banner_visible(0, false) && info_banner_visible(90000, true));
    set_banner_duration_choice(3); // 10 seconds
    assert(!get().ignore_leading_the);
    get().banner_title = false; get().banner_audio_subtitles = true; get().ignore_leading_the = true; save();
    load();
    assert(banner_duration_choice() == 3 && !get().banner_title && get().banner_audio_subtitles);
    assert(get().ignore_leading_the);
    assert(info_banner_visible(9999, false) && !info_banner_visible(10000, false));
    set_banner_duration_choice(99); assert(get().banner_seconds == 10);
    std::ofstream("download0/settings.txt") << "banner_seconds=999999999999999999999\n";
    load(); assert(get().banner_seconds == 5);
    puts("Directional seek, master volume and info banner preferences, persistence and bounds passed");
}
