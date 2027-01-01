// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_reference_home.hpp"
#include <algorithm>
#include <initializer_list>

namespace movian::ui::settings_style
{
using screen::Color;
inline constexpr int x = 96, right = 1824, top = 120, row_h = 72, visible = 12;
inline constexpr int label_px = 32, value_px = 29;
static_assert(top+visible*row_h<=1008); // Existing controller/footer area starts at 1008.
inline constexpr auto divider = static_cast<Color>(0xff343434);
inline constexpr auto pending = static_cast<Color>(0xffb0b0b0);

inline constexpr int first_visible(int selected, int count) noexcept
{
    return std::clamp(selected - visible + 1, 0, std::max(0, count - visible));
}

inline void header(screen::Canvas &c, const char *title, const char *clock) noexcept
{
    c.clear(home_style::backdrop);
    c.clip(220,0,1460,116);
    home_style::centered(c,960,90,title,40);
    c.unclip();
    const float clock_x = right-screen::Canvas::text_width(clock,font::medium,30);
    c.text(clock_x,85,clock,font::medium,30,home_style::ink);
    const float back[] = {122,53,110,65,122,77};
    c.polyline(back,3,5,home_style::ink);
    c.rect(x,top-1,right-x,1,divider);
}

inline void row(screen::Canvas &c,int y,bool selected) noexcept
{
    if(selected) {
        c.rect(x,y,right-x-16,row_h-1,home_style::focus);
        c.rect(x,y,5,row_h-1,home_style::ink);
    }
    c.rect(x,y+row_h-1,right-x-16,1,divider);
}
inline void scroll(screen::Canvas &c,int count,int first) noexcept
{
    if(count<=visible) return;
    constexpr int height=visible*row_h;
    const int thumb=height*visible/count;
    c.rect(right-6,top,4,height,divider);
    c.rect(right-6,top+(height-thumb)*first/(count-visible),4,thumb,home_style::ink);
}

inline void arrow(screen::Canvas &c,int cx,int cy,bool dropdown,Color color) noexcept
{
    if(dropdown) {
        const float xy[] = {float(cx-9),float(cy-4),float(cx),float(cy+5),float(cx+9),float(cy-4)};
        c.polyline(xy,3,4,color);
    } else {
        const float xy[] = {float(cx-5),float(cy-9),float(cx+4),float(cy),float(cx-5),float(cy+9)};
        c.polyline(xy,3,4,color);
    }
}

enum class CategoryIcon { general, video, audio, subtitles, languages, appearance, bookmarks,
                          metadata, network, torrent, about, developer, search, upgrade };

// Original small geometric icons, independent of bundled artwork.
inline void icon(screen::Canvas &c,CategoryIcon which,int x,int y,Color field) noexcept
{
    const auto ink=home_style::ink;
    auto line=[&](std::initializer_list<float> points) {
        c.polyline(points.begin(),static_cast<int>(points.size()/2),4,ink);
    };
    const float a=static_cast<float>(x),b=static_cast<float>(y);
    switch(which) {
    case CategoryIcon::general:
        for(int i=0;i<8;++i) {
            const float angle=i*0.785398163f;
            c.circle(x+18*std::cos(angle),y+18*std::sin(angle),6,ink);
        }
        c.circle(x,y,20,ink); c.circle(x,y,9,field); break;
    case CategoryIcon::video:
        c.round_rect(x-22,y-15,33,30,4,ink);
        line({a+12,b-7,a+23,b-15,a+23,b+15,a+12,b+7});break;
    case CategoryIcon::audio:
        c.round_frame(x-15,y-23,30,46,5,4,ink);
        c.circle(x,y-12,4,ink); c.ring(x,y+8,8,3,ink);break;
    case CategoryIcon::subtitles:
        c.round_frame(x-23,y-16,46,32,4,4,ink);
        c.rect(x-15,y+2,12,4,ink);c.rect(x+2,y+2,13,4,ink);
        c.rect(x-15,y+9,30,3,ink);break;
    case CategoryIcon::languages:
        c.ring(x,y,23,4,ink);c.rect(x-21,y-2,42,4,ink);
        line({a,b-21,a-10,b-11,a-13,b,a-10,b+11,a,b+21});
        line({a,b-21,a+10,b-11,a+13,b,a+10,b+11,a,b+21});break;
    case CategoryIcon::appearance:
        c.round_frame(x-24,y-18,48,31,2,4,ink);
        c.rect(x-3,y+13,6,9,ink);c.rect(x-12,y+21,24,4,ink);break;
    case CategoryIcon::bookmarks:
        c.round_frame(x-17,y-24,34,48,3,4,ink);
        c.rect(x-9,y-24,18,26,ink);break;
    case CategoryIcon::metadata:
        c.round_frame(x-17,y-23,34,46,3,4,ink);
        c.rect(x-10,y-10,20,4,ink);c.rect(x-10,y,20,4,ink);c.rect(x-10,y+10,14,4,ink);break;
    case CategoryIcon::network:
        line({a-18,b+13,a,b-5,a+18,b+13});c.circle(x,y-14,6,ink);
        c.rect(x-24,y+10,12,12,ink);c.rect(x+12,y+10,12,12,ink);break;
    case CategoryIcon::torrent:
        c.ring(x,y,23,4,ink);c.ring(x,y,13,3,ink);
        line({a,b-13,a+7,b,a,b+13});break;
    case CategoryIcon::about:
        c.ring(x,y,23,4,ink);c.circle(x,y-10,3,ink);c.rect(x-2,y-2,4,15,ink);break;
    case CategoryIcon::developer:
        line({a-7,b-13,a-20,b,a-7,b+13});line({a+7,b-13,a+20,b,a+7,b+13});
        line({a+3,b-17,a-3,b+17});break;
    case CategoryIcon::search:
        c.ring(x-4,y-4,15,4,ink);line({a+7,b+7,a+20,b+20});break;
    case CategoryIcon::upgrade:
        line({a-14,b-4,a,b-18,a+14,b-4});line({a,b-18,a,b+14});
        c.rect(x-20,y+18,40,4,ink);break;
    }
}
} // namespace movian::ui::settings_style
