// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
namespace movian::audio
{
// Positions in the same 48 kHz sample timeline. Negative/unknown targets
// mean there is no seek floor. Clamp without subtracting unbounded timestamps.
constexpr int preroll_frames(std::int64_t start, std::int64_t floor, int frames) noexcept
{
    if (floor < 0 || frames <= 0 || start >= floor)
        return 0;
    return start <= floor - frames ? frames : static_cast<int>(floor - start);
}
}
