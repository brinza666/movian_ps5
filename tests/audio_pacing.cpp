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
    // Pause with buffered audio, including one in-flight producer packet.
    // The sink submits silence without consuming either block or clearing
    // generation/counters. Resume must emit the original sample sequence.
    std::vector<float> first(2 * 1024, .25f), second(2 * 512, -.5f);
    push(first.data(), 1024);
    set_paused(true);
    push(second.data(), 512);
    std::vector<std::int16_t> out(2 * 1536, 123);
    for (int i = 0; i < 300; ++i)
    {
        assert(test_consume(grain, out.data()) == 0);
        for (int n = 0; n < grain * 2; ++n) assert(out[n] == 0);
        assert(!drained());
    }
    set_paused(false);
    assert(test_consume(1536, out.data()) == 1536 && drained());
    for (int n = 0; n < 2048; ++n) assert(out[n] == 8191);
    for (int n = 2048; n < 3072; ++n) assert(out[n] == -16383);
    // A seek during pause clears stale samples but preserves pause. The
    // first post-seek PCM stays queued and is heard on resume only.
    push(first.data(), 1024);
    set_paused(true);
    clear();
    assert(drained());
    push(second.data(), 512);
    assert(test_consume(512) == 0 && !drained());
    set_paused(false);
    assert(test_consume(512, out.data()) == 512 && drained());
    for (int n = 0; n < 1024; ++n) assert(out[n] == -16383);
    std::puts("Audio pacing: 256000 frames preserved; pause continuity, seek floor and reset passed");
}
