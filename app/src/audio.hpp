/*
 * Movian for PS5 — 48 kHz stereo AudioOut.
 * Grain/thread pattern from ps5-homebrew-starter sound.cpp (MiladRTX /
 * BlackBearReloaded). Used for MPEG-1 PCM, not UI beeps.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <cstdint>

namespace movian::audio
{
constexpr int rate = 48000;
constexpr int grain = 256; // frames per sceAudioOutOutput (~5 ms)

bool init() noexcept;

// Interleaved stereo float -1..1. Extra samples are dropped if the ring is full.
void push(const float *interleaved, int frames) noexcept;
// Decoder yields between demux packets when queued PCM reaches half a second.
// Never waits while the decoder/UI mutex is held.
[[nodiscard]] bool decode_headroom() noexcept;
// Pause outputs silence without consuming queued PCM. An already-submitted
// grain may finish; clear/seek preserves the pause state.
void set_paused(bool paused) noexcept;
void clear() noexcept;
#ifdef MOVIAN_AUDIO_TEST
int test_consume(int frames, std::int16_t *output = nullptr) noexcept;
#endif
[[nodiscard]] bool drained() noexcept;
void log_drain() noexcept;

// Volume is 0..100 and persists via settings. Mute is a session flag.
void set_volume(int percent) noexcept;
[[nodiscard]] int volume() noexcept;
void set_mute(bool on) noexcept;
[[nodiscard]] bool muted() noexcept;
} // namespace movian::audio
