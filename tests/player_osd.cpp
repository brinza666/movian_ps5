// SPDX-License-Identifier: GPL-3.0-or-later
// Local synthetic MPEG-1 fixture: production decoder, controller and renderer.
// No hardware/audio-output claims. Test process runs in a disposable profile.
#include "player.cpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <thread>
#include <vector>

int main(int argc,char **argv)
{
    using namespace movian;
    using namespace movian::player;
    assert(argc==4 && font::load(argv[1]));
    settings::load();
    settings::get().banner_seconds=0;
    settings::get().playback_clock=false;
    char why[160]{};
    assert(open(argv[2],why,sizeof why,true));
    assert(active()&&playing()&&duration()>8.0);
    for(int i=0;i<30;++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        tick();
    }
    assert(time()>0.4 && g_picture.loaded());
    const auto pixel_count=static_cast<std::size_t>(g_picture.w)*g_picture.h;
    assert(std::all_of(g_picture.pixels,g_picture.pixels+pixel_count,
                       [](uint32_t p){return (p>>24)==255;}));
    assert(std::any_of(g_picture.pixels,g_picture.pixels+pixel_count,
                       [](uint32_t p){return (p&0xffffff)!=0;}));
    auto capture=[&](const char *name) {
        const auto path=std::filesystem::path(argv[3])/name;
        assert(screen::preview(draw,path.c_str()));
    };
    auto button=[](unsigned b) {assert(handle(b));};
    capture("classic-no-osd.ppm");
    std::vector<uint32_t> pixels(screen::pixels(),screen::pixels()+screen::width*screen::height);
    assert(std::any_of(pixels.begin(),pixels.end(),[&](uint32_t p){return p!=pixels.front();}));
    settings::get().reference_home=true;
    capture("reference-no-osd.ppm");
    // No controls/banner means the rendered picture is bit-for-bit unchanged.
    assert(std::equal(pixels.begin(),pixels.end(),screen::pixels()));
    button(pad::triangle);assert(g_panel==Panel::transport&&g_control==default_control);
    capture("reference-transport.ppm");
    const double pre_pause=time();
    button(pad::cross);assert(!playing());
    tick();assert(time()==pre_pause);
    capture("reference-paused-transport.ppm");
    button(pad::up);assert(g_scrubbing);
    const double committed=time();
    button(pad::right);assert(g_seek_preview>committed);
    capture("reference-scrub.ppm");
    button(pad::circle);assert(!g_scrubbing&&time()==committed);
    button(pad::up);button(pad::right);button(pad::right);button(pad::right);button(pad::cross);
    assert(!g_scrubbing && time()>committed);
    // Exact same control sequence opens audio/subtitles and the settings hierarchy.
    for(int i=0;i<3;++i) button(pad::left);
    button(pad::cross);assert(g_panel==Panel::audio);
    capture("reference-audio-picker.ppm");
    button(pad::circle);assert(g_panel==Panel::transport);
    for(int i=0;i<6;++i) button(pad::right);
    button(pad::cross);assert(g_panel==Panel::subtitles);
    capture("reference-subtitle-picker.ppm");
    button(pad::circle);button(pad::right);button(pad::cross);assert(g_panel==Panel::settings);
    button(pad::circle);assert(g_panel==Panel::transport);
    for(int i=0;i<4;++i) button(pad::left);
    button(pad::cross);assert(playing());
    button(pad::circle);assert(g_panel==Panel::hidden);
    assert(active());
    button(pad::cross);assert(!playing());
    capture("reference-quiet-paused.ppm");
    settings::get().reference_home=false;settings::save();settings::load();
    assert(!settings::get().reference_home);
    button(pad::triangle);assert(g_panel==Panel::transport);
    capture("classic-restored-transport.ppm");
    button(pad::circle);assert(g_panel==Panel::hidden);
    button(pad::circle);assert(!active());
    puts("Actual MPEG-1 decode frames; hidden pixel parity; transport pause/resume, seek preview/cancel/commit, track and settings menus, Classic rollback passed");
}
