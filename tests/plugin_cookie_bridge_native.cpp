// SPDX-License-Identifier: GPL-3.0-or-later
// Native catalog and local bridge API only, disposable plugin archives.
#include "plugin_cookie_bridge.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>

int main()
{
    using namespace movian::plugins;
    constexpr auto ok=CookieBridgeResult::ok,unavailable=CookieBridgeResult::unavailable;
    const char *origin="https://synthetic.example";
    const char *cookie="session=synthetic-fixture";
    prepare_file_access();
    char error[128]{};
    assert(install("bridge-a.zip",error,sizeof error)&&install("bridge-b.zip",error,sizeof error));
    Plugin entries[max_installed]{};
    const int count=catalog(entries);
    auto find=[&](const char *id)->Plugin{
        for(int i=0;i<count;++i)if(!strcmp(entries[i].id,id))return entries[i];
        assert(false);return {};
    };
    auto a=find("bridge-a"),b=find("bridge-b");
    CookieBridgeStatus status{};
    assert(cookie_bridge_status(a,origin,status)==ok&&status.count==0);
    assert(cookie_bridge_import(a,origin,cookie,strlen(cookie),100,status)==ok&&status.count==1&&status.earliest_expiry>0);
    assert(cookie_bridge_status(b,origin,status)==ok&&status.count==0);
    assert(cookie_bridge_status(a,origin,status)==ok&&status.count==1);
    Plugin spoof=a;strcpy(spoof.archive,"not-the-selected-package.zip");
    assert(cookie_bridge_import(spoof,origin,cookie,strlen(cookie),100,status)==unavailable);
    strcpy(spoof.id,"unknown");
    assert(cookie_bridge_clear(spoof,origin,status)==unavailable);
    // Verify the exact existing jar format used by the native HTTP session path.
    storage::Fd profile(::open("download0",cookie_bridge::dir_flags));
    storage::Fd dir(cookie_bridge::store_dir(profile.value,a.id,false));
    cookie_bridge::SecretJar jar;
    assert(cookie_bridge::read_jar(dir.value,jar.jar)==ok);
    char sent[4096]{};
    jar.jar.header("https://synthetic.example/path",sent,time(nullptr));
    assert(!strcmp(sent,cookie));
    jar.jar.header("https://unrelated.example/path",sent,time(nullptr));
    assert(!*sent);
    cookie_bridge::wipe(sent,sizeof sent);
    assert(cookie_bridge_clear(a,origin,status)==ok&&status.count==0);
    assert(cookie_bridge_status(a,origin,status)==ok&&status.count==0);
    std::puts("Native catalog-selected Cookie Bridge import/status/clear and existing exact-origin jar integration passed");
}
