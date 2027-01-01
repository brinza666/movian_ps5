// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "screen.hpp"
#include <cmath>

namespace movian::ui::home_style
{
using screen::Color;
enum class Icon { plugins, network, settings, library, title_data, usb, resume, bookmarks };
inline constexpr auto ink = Color::white;
inline constexpr auto focus = static_cast<Color>(0xff55514d);
inline constexpr auto backdrop = static_cast<Color>(0xff151515);
inline constexpr auto search_bg = static_cast<Color>(0xff090909);
inline constexpr int columns = 5, x0 = 96, step_x = 352, w = 320, h = 240, y0 = 258, step_y = 250;

inline void centered(screen::Canvas &c, float x, float y, const char *s, int px, Color col=ink) noexcept
{
    c.text(x-screen::Canvas::text_width(s,font::medium,px)/2,y,s,font::medium,px,col);
}

inline void header(screen::Canvas &c, const char *clock, const char *query, bool selected) noexcept
{
    c.clear(backdrop);
    // Flat neutral background intentionally avoids unlicensed texture and per-frame image decode.
    centered(c, 960, 92, "Home", 42);
    const float clock_x = 1824-screen::Canvas::text_width(clock,font::medium,30);
    c.text(clock_x,85,clock,font::medium,30,ink);
    c.rect(96,145,1728,80,search_bg);
    if(selected) c.round_frame(96,145,1728,80,2,4,ink);
    c.ring(130,183,12,4,ink);
    const float handle[] = {138,192,150,204};
    c.polyline(handle,2,4,ink);
    c.clip(175,145,1635,80);
    c.text(176,197,*query?query:"Search local media",font::medium,32,*query?ink:Color::muted);
    c.unclip();
}

// Original geometric glyphs; all use existing CPU primitives, no external artwork.
inline void icon(screen::Canvas &c, Icon id, int x, int y, Color field) noexcept
{
    switch(id) {
    case Icon::plugins:
        c.round_rect(x-49,y-49,98,98,8,ink);
        c.circle(x,y-49,22,ink); c.circle(x+49,y,22,ink);
        c.circle(x-49,y,21,field); c.circle(x,y+49,21,field); break;
    case Icon::network: {
        const float links[] = {float(x-47),float(y+36),float(x),float(y-1),float(x+47),float(y+36)};
        c.polyline(links,3,12,ink);
        const float stem[] = {float(x),float(y-1),float(x),float(y-44)};
        c.polyline(stem,2,12,ink);
        c.circle(x,y-44,20,ink); c.rect(x-63,y+22,32,28,ink); c.rect(x+31,y+22,32,28,ink); break;
    }
    case Icon::settings:
        for(int i=0;i<8;++i) {
            const float a=i*0.785398163f;
            c.circle(x+49*std::cos(a),y+49*std::sin(a),15,ink);
        }
        c.circle(x,y,51,ink); c.circle(x,y,23,field); break;
    case Icon::library: case Icon::title_data:
        c.round_rect(x-61,y-46,56,28,5,ink);
        c.round_rect(x-61,y-24,122,82,8,ink);
        if(id==Icon::title_data) c.rect(x-18,y+3,36,32,field);
        break;
    case Icon::usb:
        c.round_rect(x-27,y-4,54,76,8,ink); c.rect(x-20,y-52,40,49,ink);
        c.rect(x-13,y-43,8,13,field); c.rect(x+5,y-43,8,13,field);
        c.rect(x-15,y+48,30,8,field); break;
    case Icon::resume: {
        c.ring(x,y,58,8,ink);
        const float play[] = {float(x-13),float(y-27),float(x+31),float(y),float(x-13),float(y+27),float(x-13),float(y-27)};
        c.polyline(play,4,11,ink); break;
    }
    case Icon::bookmarks:
        c.round_frame(x-48,y-54,96,112,5,8,ink);
        c.rect(x-27,y-54,54,68,ink);
        const float notch[] = {float(x-17),float(y+12),float(x),float(y-1),float(x+17),float(y+12)};
        c.polyline(notch,3,9,field); break;
    }
}
inline void tile(screen::Canvas &c, int index, Icon id, const char *label, bool selected) noexcept
{
    const int x=x0+(index%columns)*step_x, y=y0+(index/columns)*step_y;
    const Color field=selected?focus:backdrop;
    if(selected) {
        c.rect(x,y,w,h,field);
        c.rect(x,y+h-5,w,5,ink);
    }
    icon(c,id,x+w/2,y+97,field);
    centered(c,x+w/2,y+199,label,32);
}
} // namespace movian::ui::home_style
