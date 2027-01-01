// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio.hpp"
#include "audio_preroll.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
int main()
{
    using namespace movian::audio;
    static_assert(preroll_frames(24000, 48000, 1024) == 1024);
    static_assert(preroll_frames(47500, 48000, 1024) == 500);
    static_assert(preroll_frames(48000, 48000, 1024) == 0);
    static_assert(preroll_frames(0, -1, 1024) == 0);
    static_assert(preroll_frames(-1024, 0, 1024) == 1024);
    init();
    std::vector<float> batch(2 * 1024, .25f);
    // Simulate fast post-seek decoding while a slow sink drains. Yielding
    // at packet boundaries must preserve every sample through ring wrap.
    int submitted = 0, consumed = 0, yields = 0;
    for (int i = 0; i < 250; ++i)
    {
        while (!decode_headroom())
        {
            consumed += test_consume(grain);
            ++yields;
        }
        push(batch.data(), 1024);
        submitted += 1024;
    }
    consumed += test_consume(rate);
    assert(yields > 0 && consumed == submitted);
    assert(decode_headroom());
    push(batch.data(), 1024);
    clear();
    assert(test_consume(rate) == 0 && decode_headroom());
    std::puts("Audio pacing: all 256000 frames preserved; seek floor and reset passed");
}
