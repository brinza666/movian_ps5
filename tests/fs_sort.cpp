// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs.hpp"
#include <cassert>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <cstdio>

namespace movian::network {
bool is_path(const char*) noexcept { return false; }
int list(const char*,movian::fs::Entry*,int,int*,int*,bool,movian::fs::SortOrder,bool,bool) noexcept { return -1; }
}
using namespace movian::fs;
int main()
{
    assert(compare_filename("The Alpha.mp4", "Beta.mp4", false) > 0);
    assert(compare_filename("The Alpha.mp4", "Beta.mp4", true) < 0);
    assert(compare_filename("tHE Alpha.mp4", "Beta.mp4", true) < 0);
    assert(compare_filename("Alpha.mp4", "The Alpha.mp4", true) < 0);
    assert(compare_filename("Theatre.mp4", "Beta.mp4", true) > 0);
    assert(compare_filename("The", "Beta", true) > 0);
    assert(compare_filename("T", "", true) > 0);
    assert(compare_filename("", "", true) == 0);
    std::filesystem::create_directory("media");
    for (auto *name : {"Beta.mp4","The Alpha.mp4","Theatre.mp4","Alpha.mp4"})
        std::ofstream(std::string("media/") + name) << "fixture";
    std::filesystem::create_directory("media/Folders");
    Entry items[8]; int count=0, err=0;
    assert(list_directory("media", items, 8, &count, &err, false, SortOrder::filename, true) == 0);
    assert(count==5 && err==0 && !std::strcmp(items[1].name,"Alpha.mp4") && !std::strcmp(items[2].name,"Beta.mp4"));
    assert(list_directory("media", items, 3, &count, &err, false, SortOrder::filename, true, nullptr, true) == 0);
    assert(count==3 && err==2); // bounded heap retains the new correct first entries
    assert(!std::strcmp(items[0].name,"Folders"));
    assert(!std::strcmp(items[1].name,"Alpha.mp4") && !std::strcmp(items[2].name,"The Alpha.mp4"));
    assert(!std::strcmp(items[2].path,"media/The Alpha.mp4"));
    assert(list_dir("media", items, 8, &count, &err, false, false, true)==0);
    assert(count==5 && !std::strcmp(items[2].name,"The Alpha.mp4"));
    const auto now = std::filesystem::file_time_type::clock::now();
    std::filesystem::last_write_time("media/Beta.mp4", now);
    std::filesystem::last_write_time("media/The Alpha.mp4", now - std::chrono::hours(24));
    std::filesystem::last_write_time("media/Alpha.mp4", now - std::chrono::hours(48));
    std::filesystem::last_write_time("media/Theatre.mp4", now - std::chrono::hours(72));
    assert(list_directory("media", items, 8, &count, &err, false, SortOrder::newest, true, nullptr, true) == 0);
    assert(!std::strcmp(items[1].name,"Beta.mp4"));
    assert(list_directory("media", items, 8, &count, &err, false, SortOrder::oldest, true, nullptr, true) == 0);
    assert(!std::strcmp(items[1].name,"Theatre.mp4")); // dates take precedence
    std::ofstream("media/QA.TORRENT") << "synthetic descriptor";
    assert(classify_name("QA.TORRENT",false)==Kind::torrent);
    assert(list_directory("media",items,8,&count,&err,false,SortOrder::filename,true)==0);
    bool found=false;for(int i=0;i<count;++i)if(items[i].kind==Kind::torrent&&!strcmp(items[i].name,"QA.TORRENT"))found=true;
    assert(found);
    puts("Filename article sorting: default, opt-in, deterministic ties, bounded selection, dates and paths passed");
}
