// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <span>

namespace movian::video
{
enum class Adjustment { zoom, vertical_scale, vertical_pan, horizontal_scale, horizontal_pan };
struct Transform
{
    int zoom = 100;
    int vertical_scale = 100;
    int vertical_pan = 0;
    int horizontal_scale = 100;
    int horizontal_pan = 0;
};

inline constexpr int scales[]{50, 75, 90, 100, 110, 125, 150};
inline constexpr int pans[]{-20, -10, -5, 0, 5, 10, 20};

inline constexpr bool is_pan(Adjustment a) noexcept
{
    return a == Adjustment::vertical_pan || a == Adjustment::horizontal_pan;
}

inline constexpr std::span<const int> presets(Adjustment a) noexcept
{
    return is_pan(a) ? std::span<const int>(pans) : std::span<const int>(scales);
}

inline constexpr int &value(Transform &t, Adjustment a) noexcept
{
    switch (a) {
    case Adjustment::vertical_scale: return t.vertical_scale;
    case Adjustment::vertical_pan: return t.vertical_pan;
    case Adjustment::horizontal_scale: return t.horizontal_scale;
    case Adjustment::horizontal_pan: return t.horizontal_pan;
    default: return t.zoom;
    }
}

inline constexpr int value(const Transform &t, Adjustment a) noexcept
{
    auto copy = t;
    return value(copy, a);
}

inline constexpr int choice(const Transform &t, Adjustment a) noexcept
{
    auto options = presets(a);
    for (int i = 0; i < static_cast<int>(options.size()); ++i)
        if (options[i] == value(t, a)) return i;
    return 3;
}

inline constexpr void set_choice(Transform &t, Adjustment a, int index) noexcept
{
    const auto options = presets(a);
    if (index >= 0 && index < static_cast<int>(options.size())) value(t, a) = options[index];
}

struct Rect { int x, y, w, h; };
inline constexpr Rect viewport{0, 40, 1920, 900};

// Fit the decoded image into the original player viewport, then apply bounded
// zoom, independent axis scales and viewport-relative pan. Rendering clips to
// this viewport; scaling never changes decoded pixels, audio or seek state.
inline Rect picture_rect(int source_w, int source_h, const Transform &t) noexcept
{
    if (source_w <= 0 || source_h <= 0) return {0,0,0,0};
    const double fit = std::min(static_cast<double>(viewport.w) / source_w,
                                static_cast<double>(viewport.h) / source_h);
    const auto scale = [&](Adjustment a) { return std::clamp(value(t,a), 50,150) / 100.0; };
    const double zoom = scale(Adjustment::zoom);
    const int w = std::max(1, static_cast<int>(source_w * fit * zoom * scale(Adjustment::horizontal_scale)));
    const int h = std::max(1, static_cast<int>(source_h * fit * zoom * scale(Adjustment::vertical_scale)));
    const int x = viewport.x + (viewport.w - w) / 2 + viewport.w * std::clamp(t.horizontal_pan,-20,20) / 100;
    const int y = viewport.y + (viewport.h - h) / 2 + viewport.h * std::clamp(t.vertical_pan,-20,20) / 100;
    return {x,y,w,h};
}
} // namespace movian::video
