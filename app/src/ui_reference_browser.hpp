// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_reference_settings.hpp"

namespace movian::ui::browser_style
{
using screen::Color;
enum class Icon { plugin, folder, file, video, audio, package, search, message };
inline void glyph(screen::Canvas &c,Icon id,int x,int y,Color field,int size=44) noexcept
{
    const int h=size/2, q=size/4;
    const auto ink=home_style::ink;
    switch(id) {
    case Icon::plugin:
        c.round_rect(x-h,y-h,size,size,4,ink);
        c.circle(x,y-h,q,ink);c.circle(x+h,y,q,ink);
        c.circle(x-h,y,q,field);c.circle(x,y+h,q,field);break;
    case Icon::folder:
        c.round_rect(x-h,y-h,q*3,q,3,ink);c.round_rect(x-h,y-h+q,size+q/2,size-q,4,ink);break;
    case Icon::file: case Icon::package:
        c.round_frame(x-h,y-h,size,size,4,3,ink);
        c.rect(x-q,y-q,size/2,3,ink);c.rect(x-q,y,size/2,3,ink);
        if(id==Icon::package) c.rect(x-2,y+q,4,q,ink);
        break;
    case Icon::video: {
        c.round_frame(x-h,y-h,size,size,4,3,ink);
        const float xy[]={float(x-q),float(y-q),float(x+q),float(y),float(x-q),float(y+q),float(x-q),float(y-q)};
        c.polyline(xy,4,3,ink);break;
    }
    case Icon::audio:
        c.ring(x,y,h,3,ink);c.circle(x,y,q/2,ink);break;
    case Icon::search:
        c.ring(x-q/2,y-q/2,h-4,3,ink);
        {const float xy[]={float(x+q/2),float(y+q/2),float(x+h),float(y+h)};c.polyline(xy,2,4,ink);}break;
    case Icon::message:
        c.ring(x,y,h,3,ink);c.rect(x-2,y-q,4,q,ink);c.circle(x,y+q,2,ink);break;
    }
}
inline void row(screen::Canvas &c,int x,int y,int width,int h,bool focused) noexcept
{
    if(focused) {
        c.rect(x,y,width,h-1,home_style::focus);
        c.rect(x,y,5,h-1,home_style::ink);
    }
    c.rect(x,y+h-1,width,1,settings_style::divider);
}
inline void scroll(screen::Canvas &c,int x,int y,int height,int count,int visible,int first) noexcept
{
    if(count<=visible || visible<=0) return;
    const int thumb=height*visible/count;
    const int offset=(height-thumb)*std::clamp(first,0,count-visible)/(count-visible);
    c.rect(x,y,4,height,settings_style::divider);
    c.rect(x,y+offset,4,thumb,home_style::ink);
}

inline void grid(screen::Canvas &c,int x,int y,int w,int h,bool focused) noexcept
{
    if(focused) {
        c.rect(x,y,w,h,home_style::focus);
        c.rect(x,y+h-4,w,4,home_style::ink);
    }
}
} // namespace movian::ui::browser_style
