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
    puts("Directional seek overrides: legacy fallback, independent choices, persistence and bounds passed");
}
