// SPDX-License-Identifier: GPL-3.0-or-later
// Real Duktape catalog and plugin route, controlled synthetic mocked HTTP only.
#include "plugins.hpp"
#include "plugin_http.hpp"
#include "plugin_temporary_session.hpp"
#include "plugin_recent_year.hpp"
#include "settings.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs=std::filesystem;
using namespace movian::plugins;
static unsigned requests=0;
int movian::plugins::http_request(const char *url,bool,const Header *headers,int count,const char *,
                                  std::size_t,char *body,std::size_t capacity,HttpResponse &response) noexcept {
    ++requests;response={};response.status=200;
    const char *cookie="";
    for(int i=0;i<count;++i)if(!strcasecmp(headers[i].name,"Cookie")){assert(!*cookie);cookie=headers[i].value;}
    const char *expected=nullptr,*set="";
    if(!strcmp(url,"https://temp.invalid/first")) {expected="qa=temporary";set="Set-Cookie: qa=rotated; Path=/; Max-Age=99999\r\n";}
    else if(!strcmp(url,"https://temp.invalid/next"))expected="qa=rotated";
    else if(!strcmp(url,"https://temp.invalid/explicit")){expected="explicit=only";set="Set-Cookie: qa=discarded; Path=/\r\n";}
    else if(!strcmp(url,"https://temp.invalid/legacy"))expected="old=legacy";
    else if(!strcmp(url,"https://temp.invalid/other-plugin"))expected="";
    else if(!strcmp(url,"https://other.invalid/legacy-write")){expected="";set="Set-Cookie: normal=server; Path=/\r\n";}
    else if(!strcmp(url,"https://temp.invalid:443/port"))expected="";
    else if(!strcmp(url,"http://temp.invalid/plain"))expected="";
    else if(!strcmp(url,"https://other.invalid/cross"))expected="other=legacy";
    else if(!strcmp(url,"https://temp.invalid/redirect")){expected="qa=rotated";response.status=302;set="Location: https://other.invalid/cross\r\nSet-Cookie: extra=derived; Path=/\r\n";}
    else if(!strncmp(url,"https://temp.invalid/browse.php?",sizeof("https://temp.invalid/browse.php?")-1)) {
        const int hint=recent_year::hint(static_cast<std::int64_t>(time(nullptr)));
        char want[128];snprintf(want,sizeof want,"https://temp.invalid/browse.php?s=&d=%d&w=3",hint>2021?hint:2021);
        assert(!strcmp(url,want));expected="qa=temporary";
    }
    assert(expected&&!strcmp(cookie,expected)); // No network, all destinations fixed.
    snprintf(response.headers,sizeof response.headers,"%sContent-Type: text/plain\r\n",set);
    constexpr char answer[]="fixture success";assert(capacity>=sizeof answer);
    memcpy(body,answer,sizeof answer-1);response.length=sizeof answer-1;
    return 0;
}
static std::string bytes(const char *path){std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});}
int main() {
    constexpr auto ok=CookieBridgeResult::ok,unavailable=CookieBridgeResult::unavailable;
    const char *origin="https://temp.invalid",*other="https://other.invalid";
    prepare_file_access();char err[256]{};
    assert(install("bridge-a.zip",err,sizeof err)&&install("bridge-b.zip",err,sizeof err)&&install("kino-qa.zip",err,sizeof err));
    Plugin entries[max_installed]{};const int count=catalog(entries);
    auto find=[&](const char *id){for(int i=0;i<count;++i)if(!strcmp(entries[i].id,id))return entries[i];assert(false);return Plugin{};};
    const auto a=find("bridge-a"),b=find("bridge-b"),k=find("KinoZal.TV");
    // Make a disposable legacy jar explicitly, using only synthetic cookies.
    storage::Fd profile(::open("download0",cookie_bridge::dir_flags));
    CookieBridgeStatus st{};
    assert(cookie_bridge::import_session(profile.value,a.id,origin,"old=legacy",10,time(nullptr),200,st)==ok);
    assert(cookie_bridge::import_session(profile.value,a.id,other,"other=legacy",12,time(nullptr),200,st)==ok);
    const char *path="download0/plugins-v23/bridge-a.stores/httpcookies";
    const auto before=bytes(path);assert(!before.empty());
    assert(temporary_cookie_bridge_import(a,origin,"qa=temporary",12,100,st)==ok&&st.temporary_active);
    assert(temporary_cookie_bridge_status(b,origin,st)==ok&&!st.temporary_active);
    Plugin spoof=a;strcpy(spoof.archive,"not-the-selected-package.zip");
    assert(temporary_cookie_bridge_import(spoof,origin,"qa=temporary",12,100,st)==unavailable);
    auto route=[&](const Plugin &plugin,const char *name) {
        char url[128];snprintf(url,sizeof url,"%s:%s",plugin.id,name);Page p{};
        if(!open(plugin,url,p,err,sizeof err))fprintf(stderr,"fixture route %s failed: %s\n",name,err);
        assert(p.count==1&&!strcmp(p.items[0].title,"fixture success"));
        assert(bytes(path)==before);
    };
    route(a,"first");route(a,"next");route(a,"explicit");route(a,"next");
    route(a,"cross");route(a,"port");route(a,"plain");route(b,"other-plugin");
    route(a,"redirect"); // Real host.js follows redirect without leaking temp cookie.
    assert(temporary_cookie_bridge_status(a,origin,st)==ok&&st.count==2);
    assert(!fs::exists("download0/plugins-v23/bridge-b.stores"));
    route(b,"legacy-write"); // unrelated normal HTTP session writes still work.
    assert(bytes("download0/plugins-v23/bridge-b.stores/httpcookies").find("normal=server")!=std::string::npos);
    assert(temporary_cookie_bridge_import(k,origin,"qa=temporary",12,100,st)==ok);
    assert(kinozal_restore_session("https://temp.invalid/first")); // Synthetic exact match, no keyring read or request.
    movian::settings::get().debug_log=true;
    route(k,"nfilms:"); // Known version recent route, Date deliberately forbidden inside fixture.
    assert(!kinozal_restore_session("https://other.invalid/cross"));
    assert(!fs::exists("download0/plugins-v23/KinoZal.TV.stores"));
    assert(temporary_cookie_bridge_clear(a,origin,st)==ok&&!st.temporary_active);route(a,"legacy");
    const auto log=bytes("download0/plugin-http.log");
    assert(log.find("qa=temporary")==std::string::npos&&log.find("qa=rotated")==std::string::npos&&log.find("extra=derived")==std::string::npos);
    for(const char *stage:{"route-js-begin","native-http-entry","before-restore","after-restore","before-session","after-session","route-js-return","route-page-return"})
        assert(log.find(std::string("plugin recent stage=")+stage)!=std::string::npos);
    assert(log.find("https://temp.invalid/browse.php")==std::string::npos);
    assert(requests==13);
    temporary_cookie_bridge_clear_all();
    assert(temporary_cookie_bridge_status(k,origin,st)==ok&&!st.temporary_active);
    puts("Temporary native-host API and Duktape HTTP: rotation, redacted JS headers, explicit header, HTTPS scope/redirect, legacy jar unchanged, clear, auto-login matching and native recent-year hint passed");
}
