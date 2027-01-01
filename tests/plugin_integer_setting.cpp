// SPDX-License-Identifier: GPL-3.0-or-later
// Real Duktape/miniz ZIP, option persistence and route replay; no network.
#include "plugins.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>

int main()
{
    using namespace movian::plugins;
    prepare_file_access();
    Plugin a{}, b{};
    char error[256]{};
    assert(inspect_package("integer-a.zip",a)&&inspect_package("integer-b.zip",b));
    assert(install("integer-a.zip",error,sizeof error)&&install("integer-b.zip",error,sizeof error));
    Plugin plugins[max_installed]{};
    const int count=catalog(plugins);
    auto find=[&](const char *id)->Plugin {
        for(int i=0;i<count;++i) if(!strcmp(plugins[i].id,id)) return plugins[i];
        assert(false);return {};
    };
    a=find("integer-a");b=find("integer-b");
    auto verify=[&](const Plugin &plugin,const char *label,const char *next,const char *typed) {
        Page page{};
        if(!open(plugin,"#settings",page,error,sizeof error)) {
            std::fprintf(stderr,"Setting page refused: %s\n",error);assert(false);
        }
        assert(page.count==2&&!strcmp(page.items[0].type,"option"));
        assert(!strcmp(page.items[0].detail,label)&&!strcmp(page.items[0].url,next));
        assert(!strcmp(page.items[1].type,"notice")&&!page.items[1].url[0]);
        assert(open(plugin,nullptr,page,error,sizeof error)&&page.count==1);
        assert(!strcmp(page.items[0].title,"number")&&!strcmp(page.items[0].url,typed));
    };
    verify(a,"20 s","buffer=30","value:20");
    assert(set_option(a,"buffer=30"));
    verify(a,"30 s","buffer=35","value:30");
    verify(b,"20 s","buffer=30","value:20");
    assert(set_option(a,"buffer=35"));verify(a,"35 s","buffer=10","value:35");
    assert(set_option(a,"buffer=10"));verify(a,"10 s","buffer=20","value:10");
    assert(set_option(a,"buffer=bad"));verify(a,"20 s","buffer=30","value:20");
    assert(!set_option(a,"../invalid=3"));
    std::puts("Real Duktape ZIP integer setting callbacks, native option writes, replay, fixed read-only range, bounds and plugin isolation passed");
}
