// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "screen.hpp"
#include <algorithm>
#include <initializer_list>

namespace movian::player::osd_style
{
using screen::Color;
inline constexpr auto ink=Color::white;
inline constexpr auto dark=static_cast<Color>(0xff080808);
inline constexpr auto selection=static_cast<Color>(0xff55514d);
inline constexpr auto rail=static_cast<Color>(0xff777777);

struct State {
    const char *title, *badge, *elapsed, *total, *hint;
    double fraction;
    int control;
    bool transport, scrubbing, playing, show_title, duration_known;
};
inline void centered(screen::Canvas &c,float x,float y,const char *label,int px,Color color=ink) noexcept
{
    c.text(x-screen::Canvas::text_width(label,font::medium,px)/2,y,label,font::medium,px,color);
}
// The icon sequence deliberately matches the existing Control enum; no new
// actions and no artwork or glyph assets from the desktop package.
inline void glyph(screen::Canvas &c,int index,int x,int y,bool playing) noexcept
{
    const float a=static_cast<float>(x),b=static_cast<float>(y);
    auto line=[&](std::initializer_list<float> points) {
        c.polyline(points.begin(),static_cast<int>(points.size()/2),4,ink);
    };
    auto triangle=[&](int side,int offset) {
        const float ox=a+offset;
        line({ox-9*side,b-12,ox+9*side,b,ox-9*side,b+12,ox-9*side,b-12});
    };
    switch(index) {
    case 0:
        c.round_frame(x-19,y-13,38,26,3,3,ink);
        c.rect(x-12,y-4,5,8,ink);c.rect(x-2,y-8,5,16,ink);c.rect(x+8,y-5,4,10,ink);break;
    case 1:
        c.rect(x-18,y-13,4,26,ink); triangle(-1,2);break;
    case 2:
        triangle(-1,-10);triangle(-1,10);break;
    case 3:
        if(playing) {c.rect(x-11,y-13,7,26,ink);c.rect(x+4,y-13,7,26,ink);}
        else triangle(1,0);
        break;
    case 4:
        triangle(1,-10);triangle(1,10);break;
    case 5:
        c.rect(x+14,y-13,4,26,ink);triangle(1,-2);break;
    case 6:
        c.round_frame(x-21,y-14,42,28,3,3,ink);
        c.rect(x-14,y+1,12,3,ink);c.rect(x+2,y+1,12,3,ink);c.rect(x-14,y+7,28,3,ink);break;
    case 7:
        c.ring(x,y,13,4,ink);
        c.rect(x-3,y-20,6,9,ink);c.rect(x-3,y+11,6,9,ink);
        c.rect(x-20,y-3,9,6,ink);c.rect(x+11,y-3,9,6,ink);break;
    }
}
inline void draw(screen::Canvas &c,const State &s,const char *const *labels,int count,int pause_index) noexcept
{
    constexpr int left=96,right=1824,bar_x=270,bar_w=1380;
    const int top=s.transport?826:962;
    const int bar_y=s.transport?1010:1020;
    c.rect(0,top,screen::width,screen::height-top,dark,221);
    const float badge_x=right-screen::Canvas::text_width(s.badge,font::medium,21);
    if(s.show_title) {
        c.clip(left,top,std::max(0,static_cast<int>(badge_x)-left-24),45);
        c.text(left,static_cast<float>(top+31),s.title,font::medium,28,ink);
        c.unclip();
    }
    c.text(badge_x,static_cast<float>(top+30),s.badge,font::medium,21,ink);
    if(s.transport) {
        // There are eight existing transport actions, spaced evenly at TV scale.
        constexpr int control_w=196,step=216;
        for(int i=0;i<count;++i) {
            const int cx=left+step*i+step/2;
            const bool focus=!s.scrubbing && i==s.control;
            if(focus) {
                c.rect(cx-control_w/2,top+44,control_w,94,selection);
                c.rect(cx-control_w/2,top+134,control_w,4,ink);
            }
            glyph(c,i,cx,top+75,s.playing);
            centered(c,cx,top+119,i==pause_index?(s.playing?"Pause":"Play"):labels[i],23);
        }
    }
    c.text(left,bar_y+10.f,s.elapsed,font::medium,25,ink);
    c.text(right-screen::Canvas::text_width(s.total,font::medium,25),bar_y+10.f,s.total,font::medium,25,ink);
    const int fill=static_cast<int>(std::clamp(s.fraction,0.0,1.0)*bar_w);
    if(s.scrubbing) c.round_frame(bar_x-18,bar_y-22,bar_w+36,44,5,3,ink);
    c.round_rect(bar_x,bar_y-3,bar_w,6,3,rail);
    if(fill>0) c.round_rect(bar_x,bar_y-3,fill,6,3,ink);
    if(s.duration_known) c.circle(bar_x+fill,bar_y,s.scrubbing?11:8,ink);
    centered(c,960,1064,s.hint,22);
}
} // namespace movian::player::osd_style
