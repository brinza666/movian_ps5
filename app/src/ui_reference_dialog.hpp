// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_reference_settings.hpp"

namespace movian::ui::dialog_style
{
using screen::Color;
inline constexpr int max_rows=10, row_h=62, x=420, width=1080, footer_y=1008;
inline constexpr auto panel=static_cast<Color>(0xff202020);
inline constexpr auto edge=static_cast<Color>(0xff808080);
inline constexpr int list_height(int count) noexcept { return 200+std::min(count,max_rows)*row_h; }
inline constexpr int first_visible(int choice,int count) noexcept
{
    return std::clamp(choice-max_rows+1,0,std::max(0,count-max_rows));
}
static_assert(list_height(max_rows)<=footer_y-100);
inline constexpr int top(int height) noexcept { return (footer_y-height)/2; }
inline constexpr int slider_offset(int index,int count,int span) noexcept
{
    return count>1?std::clamp(index,0,count-1)*span/(count-1):0;
}
inline void panel_frame(screen::Canvas &c,int height) noexcept
{
    c.rect(0,0,screen::width,footer_y,Color::bg,185);
    c.rect(x,top(height),width,height,panel);
    c.round_frame(x,top(height),width,height,2,2,edge);
}
inline void choice_row(screen::Canvas &c,int y,bool focus) noexcept
{
    if(focus) {
        c.rect(x+28,y,width-56,row_h-1,home_style::focus);
        c.rect(x+28,y,5,row_h-1,home_style::ink);
    }
    c.rect(x+28,y+row_h-1,width-56,1,settings_style::divider);
}
inline void scroll(screen::Canvas &c,int y,int count,int first) noexcept
{
    if(count<=max_rows) return;
    constexpr int height=max_rows*row_h;
    const int thumb=height*max_rows/count;
    c.rect(x+width-18,y,4,height,settings_style::divider);
    c.rect(x+width-18,y+(height-thumb)*first/(count-max_rows),4,thumb,home_style::ink);
}
} // namespace movian::ui::dialog_style
