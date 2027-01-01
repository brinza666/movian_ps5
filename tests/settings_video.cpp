// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.hpp"
#include "settings_menu.hpp"
#include "navigation.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>
int main()
{
    using namespace movian;
    using video::Adjustment;
    mkdir("download0",0700);
    std::ofstream("download0/settings.txt") << "seek=10\n";
    settings::load();
    auto base=video::picture_rect(1920,1080,settings::get().video_transform);
    assert(base.x==160 && base.y==40 && base.w==1600 && base.h==900);
    auto portrait=video::picture_rect(720,1280,{});
    assert(portrait.h==900 && portrait.w==506 && portrait.x==707);
    assert(video::picture_rect(0,1080,{}).w==0);
    settings::set_video_adjustment(Adjustment::zoom,5); //125%
    settings::set_video_adjustment(Adjustment::vertical_scale,2); //90%
    settings::set_video_adjustment(Adjustment::vertical_pan,4); //5%
    settings::set_video_adjustment(Adjustment::horizontal_scale,1); //75%
    settings::set_video_adjustment(Adjustment::horizontal_pan,2); //-5%
    settings::load();
    auto t=settings::get().video_transform;
    assert(t.zoom==125 && t.vertical_scale==90 && t.vertical_pan==5 && t.horizontal_scale==75 && t.horizontal_pan==-5);
    auto adj=video::picture_rect(1920,1080,t);
    assert(adj.w==1500 && adj.h==1012 && adj.x==114 && adj.y==29);
    settings::set_video_adjustment(Adjustment::zoom,99);
    assert(settings::get().video_transform.zoom==125);
    settings::change_video_adjustment(Adjustment::zoom,1);
    settings::change_video_adjustment(Adjustment::zoom,1);
    assert(settings::get().video_transform.zoom==150);
    auto extreme=video::picture_rect(2147483647,2147483647,{9999,9999,9999,9999,-9999});
    assert(extreme.w<=video::viewport.w*3 && extreme.h<=video::viewport.h*3);
    settings::reset_video_adjustments(); settings::load();
    assert(settings::get().video_transform.zoom==100 && settings::get().video_transform.horizontal_pan==0);
    std::ofstream("download0/settings.txt") << "video_zoom=999999999999999\nvideo_vertical_pan=-999\n";
    settings::load();
    assert(settings::get().video_transform.zoom==100 && settings::get().video_transform.vertical_pan==0);
    assert(settings::get().wrap_lists);
    assert(!settings::get().reference_home);
    settings::get().reference_home=true; settings::save(); settings::load();
    assert(settings::get().reference_home);
    settings::get().reference_home=false; settings::save(); settings::load();
    assert(!settings::get().reference_home);
    settings::get().wrap_lists=false; settings::save(); settings::load(); assert(!settings::get().wrap_lists);
    using navigation::step_index;
    assert(step_index(0,-1,3,true)==2 && step_index(2,1,3,true)==0);
    assert(step_index(0,-1,3,false)==0 && step_index(2,1,3,false)==2);
    assert(step_index(0,-7,3,true)==0 && step_index(2,7,3,true)==2);
    assert(step_index(0,1,0,true)==0 && step_index(0,-1,1,true)==0);
    assert(step_index(1,2147483647,3,true)==2);
    using namespace movian::ui::settings_menu;
    constexpr Row rows[]{heading("a"),toggle("one"),heading("b"),toggle("two"),heading("c")};
    assert(next_row(rows,-1,1,true)==1);
    assert(next_row(rows,1,1,true)==3 && next_row(rows,3,1,true)==1);
    assert(next_row(rows,1,-1,true)==3 && next_row(rows,3,1,false)==3);
    assert(next_row(rows,1,-1,false)==1);
    constexpr Row only[]{heading("a"),toggle("one"),heading("b")};
    assert(next_row(only,1,1,true)==1);
    puts("Video geometry defaults, aspect fit, bounded presets, scaling/pan, persistence and reset; list wrapping and bounds passed");
}
