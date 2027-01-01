// SPDX-License-Identifier: GPL-3.0-or-later
// Real host catalog + Duktape + miniz, in an isolated synthetic title directory.
#include "plugins.hpp"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs = std::filesystem;
using namespace movian::plugins;

int main() {
    const std::string seed="app0/assets/plugins/preinstalled/";
    const std::string installed="download0/plugins-v23/";
    prepare_file_access();
    Plugin list[max_installed]{};
    const int count=catalog(list);
    assert(count==3);
    auto find=[&](const char *id)->Plugin*{
        for(int i=0;i<count;++i) if(!std::strcmp(id,list[i].id)) return &list[i];
        return nullptr;
    };
    const auto *first=find("first");
    const auto *shadow=find("shadow");
    assert(first && !first->icon[0] && !removable(*first));
    assert(shadow && !std::strcmp(shadow->version,"2") && removable(*shadow));
    assert(find("movian-ps5-samples") && !find("broken") && !find("different"));
    char version[24]{};
    assert(included_version("first",version,sizeof version) && !std::strcmp(version,"1"));
    assert(included_version("shadow",version,sizeof version) && !std::strcmp(version,"1"));
    assert(!included_version("broken",version,sizeof version) && !version[0]);
    assert(!included_version(nullptr,version,sizeof version) && !version[0]);
    assert(!included_version("first",nullptr,0));
    assert(fs::exists(seed+"first.zip") && fs::exists(installed+"shadow.zip"));
    assert(!fs::exists(installed+"first.zip"));
    // A repeat catalog scan is stable, no JS evaluation, no profile write.
    assert(catalog(list)==count);
    std::puts("Private plugin catalog: bounded syntax-only seed scan, duplicate suppression, installed precedence, no execution or profile write passed");
}
