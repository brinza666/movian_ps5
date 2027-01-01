// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>

namespace movian::navigation
{
// Single-item navigation can wrap; page/grid jumps always clamp. Empty
// lists use index zero as an inert selection, never an out-of-range index.
inline constexpr int step_index(int selected,int delta,int count,bool wrap) noexcept
{
    if (count<=0) return 0;
    selected=std::clamp(selected,0,count-1);
    if (wrap && delta==-1 && selected==0) return count-1;
    if (wrap && delta==1 && selected==count-1) return 0;
    const auto target=static_cast<long long>(selected)+delta;
    return static_cast<int>(std::clamp(target,0LL,static_cast<long long>(count)-1));
}
} // namespace movian::navigation
