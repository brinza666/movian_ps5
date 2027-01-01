// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugin_http.hpp"
#include "plugin_http_trace.hpp"
#include "plugin_recent_year.hpp"
#include "plugin_cookies.hpp"
#include "diagnostics.hpp"
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
constexpr int refused = static_cast<int>(0x8041013du);
int init_calls=0, live=0, serial=0, read_count=0;
unsigned resolve_timeout=0, connect_timeout=0, send_timeout=0, recv_timeout=0;
const char *bad="";
std::string diagnostic;
std::vector<std::string> calls;
int call(const char *name, bool resource=false) {
    calls.emplace_back(name);
    if (!std::strcmp(bad,name)) return refused;
    if (resource) {++live;return ++serial;}
    return 0;
}
int drop(int id) {assert(id>0 && live>0);--live;return 0;}
}
void movian::diagnostics::record(const char *,const char *format,...) noexcept {
    char line[512];va_list args;va_start(args,format);vsnprintf(line,sizeof line,format,args);va_end(args);
    diagnostic=line;
}
extern "C" {
int sceNetInit() {++init_calls;return init_calls==1?refused:static_cast<int>(0x80410110u);}
int sceNetPoolCreate(const char *,int,int) {assert(init_calls==2);return call("pool create",true);}
int sceNetPoolDestroy(int id) {return drop(id);}
int sceSslInit(std::size_t) {return call("ssl init",true);}
int sceSslTerm(int id) {return drop(id);}
int sceHttpInit(int,int,std::size_t) {return call("http init",true);}
int sceHttpTerm(int id) {return drop(id);}
int sceHttpCreateTemplate(int,const char *,int,int) {return call("template create",true);}
int sceHttpDeleteTemplate(int id) {return drop(id);}
int sceHttpSetAutoRedirect(int,int) {return call("redirect option");}
int sceHttpSetResolveTimeOut(int, unsigned value) {resolve_timeout=value;return call("resolve timeout");}
int sceHttpSetConnectTimeOut(int, unsigned value) {connect_timeout=value;return call("connect timeout");}
int sceHttpSetSendTimeOut(int, unsigned value) {send_timeout=value;return call("send timeout");}
int sceHttpSetRecvTimeOut(int, unsigned value) {recv_timeout=value;return call("receive timeout");}
struct CaData { const char *data; std::size_t size; };
int sceHttpsLoadCert(int, int count, const CaData **certs, const CaData *, const CaData *) {
    assert(count == 1 && certs[0]->size == std::strlen(certs[0]->data));
    assert(std::strstr(certs[0]->data, "-----BEGIN CERTIFICATE-----"));
    return call("CA load");
}
int sceHttpsEnableOption(int,unsigned) {return call("tls options");}
int sceHttpCreateConnectionWithURL(int,const char *,int) {return call("connection create",true);}
int sceHttpDeleteConnection(int id) {return drop(id);}
int sceHttpCreateRequestWithURL(int,int,const char *,unsigned long) {return call("request create",true);}
int sceHttpDeleteRequest(int id) {return drop(id);}
int sceHttpAddRequestHeader(int,const char *,const char *,int) {return call("request header");}
int sceHttpSendRequest(int,const void *,std::size_t) {read_count=0;return call("send request");}
int sceHttpGetStatusCode(int,int *status) {*status=200;return call("status");}
int sceHttpGetAllResponseHeaders(int,char **out,std::size_t *size) {
    static char headers[]="Content-Type: text/plain\r\n";*out=headers;*size=sizeof headers-1;return 0;
}
int sceHttpReadData(int,void *out,std::size_t size) {
    if(!std::strcmp(bad,"response read")) return refused;
    if(read_count++) return 0;
    assert(size>=3);std::memcpy(out,"abc",3);return 3;
}
}
int main() {
    using movian::plugins::recent_year::hint;
    static_assert(hint(-1)==0&&hint(0)==0&&hint(1577836799LL)==0);
    static_assert(hint(1798761600LL)==2026); // 2027-01-01 UTC
    static_assert(hint(1799366399LL)==2026); // Jan 7 23:59:59
    static_assert(hint(1799366400LL)==2027); // Jan 8 UTC
    static_assert(hint(1709164800LL)==2024); // leap day
    static_assert(hint(4133980800LL)==0); // 2101 outside bounds
    assert(movian::plugins::recent_year::route("KinoZal.TV","KinoZal.TV:nfilms:"));
    assert(!movian::plugins::recent_year::route("KinoZal.TV","KinoZal.TV:films:search"));
    assert(movian::plugins::recent_year::version("0.1.7")&&!movian::plugins::recent_year::version("unknown"));
    movian::plugins::CookieJar jar{};
    constexpr char site[] = "https://mirror.example/top";
    char cookies[4096];
    movian::plugins::CookieJar dated{};
    assert(dated.update(site, "Set-Cookie: legacy=1; Expires=Thu, 01-Jan-1970 00:02:00 GMT", 100));
    auto reloaded = dated;
    reloaded.header(site, cookies, 119);
    assert(!std::strcmp(cookies, "legacy=1"));
    reloaded.header(site, cookies, 120);
    assert(!*cookies);
    assert(dated.http_date("Wed, 29-Feb-2023 00:00:00 GMT") == -1);
    assert(jar.update(site, "Set-Cookie: a=1; Path=/; Max-Age=10\r\n"
                            "set-cookie: b=2; Path=/clip; Secure\r\n", 100));
    assert(jar.http_date("Tue, 29 Feb 2000 12:00:00 GMT") == 951825600);
    assert(jar.http_date("Mon, 29 Feb 2100 12:00:00 GMT") == -1);
    auto restored = jar;
    for (auto other : {"http://mirror.example/", "https://mirror.example:444/",
                       "https://mirror.example.other/", "https://mirror.example@other/"}) {
        restored.header(other, cookies, 101);
        assert(!*cookies);
    }
    restored.header("https://mirror.example/clip?t", cookies, 101);
    assert(!std::strcmp(cookies, "b=2; a=1"));
    auto padded = restored;
    assert(padded.update(site, "Set-Cookie: a=4 \t; Path=/clip \t; Max-Age=2 ; Secure", 101));
    padded.header("https://mirror.example/clip/file", cookies, 102);
    assert(!std::strcmp(cookies, "b=2; a=4; a=1"));
    padded.header("https://mirror.example/clip/file", cookies, 103);
    assert(!std::strcmp(cookies, "b=2; a=1"));
    auto shadow = restored;
    assert(shadow.update(site, "Set-Cookie: a=3; Path=/clip; Max-Age=2", 101));
    shadow.header("https://mirror.example/clip/file", cookies, 102);
    assert(!std::strcmp(cookies, "b=2; a=3; a=1"));
    assert(shadow.prune(103));
    shadow.header("https://mirror.example/clip/file", cookies, 103);
    assert(!std::strcmp(cookies, "b=2; a=1"));
    restored.header("https://mirror.example/clips", cookies, 101);
    assert(!std::strcmp(cookies, "a=1"));
    assert(restored.prune(110));
    restored.header(site, cookies, 110);
    assert(!*cookies);
    assert(restored.update(site, "Set-Cookie: b=gone; Path=/clip; Max-Age=0", 111));
    restored.header("https://mirror.example/clip", cookies, 111);
    assert(!*cookies);
    assert(!restored.update(site, "Set-Cookie: x=1; Domain=other.example", 111));
    assert(restored.update(site, "Set-Cookie: x=1; Expires=Thu, 01 Jan 1970 00:00:00 GMT", 111));
    restored.header(site, cookies, 111);
    assert(!*cookies);
    // A long-lived session can receive new cookies after old ones expire.
    // Reclaim expired capacity without evicting any still-active cookie.
    movian::plugins::CookieJar rollover{};
    assert(rollover.update(site, "Set-Cookie: active=keep; Max-Age=100; Path=/", 100));
    for (int i = 0; i < 15; ++i) {
        char field[128];
        std::snprintf(field, sizeof field, "Set-Cookie: short%d=1; Max-Age=1; Path=/", i);
        assert(rollover.update(site, field, 100));
    }
    assert(!rollover.update(site, "Set-Cookie: extra=1; Path=/", 100));
    assert(rollover.update(site, "Set-Cookie: fresh=2; Path=/", 102));
    rollover.header(site, cookies, 102);
    assert(!std::strcmp(cookies, "active=keep; fresh=2"));
    rollover.header("https://other.example/top", cookies, 102);
    assert(!*cookies);
    using movian::plugins::remote_torrent_url;
    const std::string magnet = "magnet:?xt=urn:btih:0123456789012345678901234567890123456789&dn=A%20B";
    for (auto prefix : {"", "torrent:", "torrent:browse:", "torrent:video:"}) {
        const auto item = prefix + magnet;
        assert(remote_torrent_url(item.c_str()) == magnet);
    }
    assert(!remote_torrent_url("torrent:browse:file:///local.torrent"));
    assert(!remote_torrent_url("https://example.org/video"));
    assert(!std::strcmp(remote_torrent_url("torrent:video:https://example.org/a.torrent"),
                        "https://example.org/a.torrent"));
    using movian::plugins::absolute_torrent_item;
    char resolved[256];
    const char *origin = "https://kinozal.cloudns.nz";
    assert(absolute_torrent_item("torrent:browse:/download.php?id=1", origin, resolved, sizeof resolved));
    assert(!std::strcmp(resolved, "torrent:browse:https://kinozal.cloudns.nz/download.php?id=1"));
    assert(remote_torrent_url(resolved) == resolved + std::strlen("torrent:browse:"));
    assert(!std::strcmp(remote_torrent_url(resolved), "https://kinozal.cloudns.nz/download.php?id=1"));
    assert(absolute_torrent_item("torrent:browse:download.php?id=1", origin, resolved, sizeof resolved));
    assert(!std::strcmp(resolved, "torrent:browse:https://kinozal.cloudns.nz/download.php?id=1"));
    assert(absolute_torrent_item("torrent:video:/a.torrent", origin, resolved, sizeof resolved));
    assert(!std::strcmp(resolved, "torrent:video:https://kinozal.cloudns.nz/a.torrent"));
    const char *already = "torrent:browse:https://kinozal.cloudns.nz/download.php?id=1";
    assert(absolute_torrent_item(already, origin, resolved, sizeof resolved));
    assert(!std::strcmp(resolved, already));
    assert(!absolute_torrent_item("torrent:browse://other.example/a", origin, resolved, sizeof resolved));
    assert(!absolute_torrent_item("torrent:browse:/download.php?id=1", "http://kinozal.cloudns.nz",
                                  resolved, sizeof resolved));
    using movian::plugins::torrent_item_class;
    assert(!std::strcmp(torrent_item_class("torrent:browse:/download.php?id=1"), "browse-root"));
    assert(!std::strcmp(torrent_item_class("torrent:browse:download.php?id=1"), "browse-rel"));
    assert(!std::strcmp(torrent_item_class("torrent:browse:https://kinozal.cloudns.nz/download.php?id=1"),
                        "remote"));
    assert(!std::strcmp(torrent_item_class("torrent:browse://other.example/a"), "browse-scheme-rel"));
    assert(!std::strcmp(torrent_item_class("torrent:browse:"), "browse-empty"));
    assert(!std::strcmp(torrent_item_class("torrent:video:/a.torrent"), "video-root"));
    assert(!std::strcmp(torrent_item_class(
                            "magnet:?xt=urn:btih:0123456789012345678901234567890123456789"),
                        "magnet"));
    assert(!std::strcmp(torrent_item_class("https://example.org/a"), "other"));
    assert(!std::strcmp(torrent_item_class(nullptr), "other"));
    movian::plugins::HttpResponse redirect{};
    char url[64] = "https://mirror.example:443/download/0";
    redirect.status = 302;
    std::strcpy(redirect.headers, "HTTP/1.1 302 Found\r\nlocation:\t/clip.torrent?id=7 \r\n");
    assert(torrent_redirect(url, sizeof url, redirect));
    assert(!std::strcmp(url, "https://mirror.example:443/clip.torrent?id=7"));
    std::strcpy(redirect.headers, "Location: https://MIRROR.example:443/clip.torrent?id=7\r\n");
    std::strcpy(url, "https://mirror.example:443/next");
    assert(torrent_redirect(url, sizeof url, redirect));
    assert(!std::strcmp(url, "https://mirror.example:443/clip.torrent?id=7"));
    for (auto target : {"http://mirror.example:443/a", "https://mirror.example:4430/a",
                        "https://mirror.example:443@other.example/a", "https://mirror.example:443//x",
                        "", ".", "..?x", "../file", "file:x", "//other.example/", "https://other.example/", "/\\other", "/a b",
                        "/one\r\nLocation: /two", "/abcdefghijklmnopqrstuvwxyz0123456789abcd"}) {
        std::snprintf(redirect.headers, sizeof redirect.headers, "Location: %s\r\n", target);
        assert(!torrent_redirect(url, sizeof url, redirect));
        assert(!std::strcmp(url, "https://mirror.example:443/clip.torrent?id=7"));
    }
    std::strcpy(redirect.headers, "Location: ?id=8\r\n");
    const auto length = std::strlen(url);
    assert(!torrent_redirect(url, length, redirect));
    assert(!std::strcmp(url, "https://mirror.example:443/clip.torrent?id=7"));
    assert(torrent_redirect(url, length + 1, redirect));
    assert(!std::strcmp(url, "https://mirror.example:443/clip.torrent?id=8"));
    std::strcpy(url, "https://mirror.example/download/0");
    assert(torrent_redirect(url, sizeof url, redirect));
    assert(!std::strcmp(url, "https://mirror.example/download/0?id=8"));
    std::strcpy(url, "https://mirror.example/download/0?old=/x");
    std::strcpy(redirect.headers, "Location: file.torrent?q=/y\r\n");
    assert(torrent_redirect(url, sizeof url, redirect));
    assert(!std::strcmp(url, "https://mirror.example/download/file.torrent?q=/y"));
    redirect.status = 304;
    std::strcpy(redirect.headers, "Location: /other\r\n");
    assert(!torrent_redirect(url, sizeof url, redirect));
    using movian::plugins::range_total;
    assert(range_total("HTTP/1.1 206 OK\r\ncontent-range:\tbytes 0-4095/5000000000\r\n", 0, 4095) == 5000000000LL);
    for (auto value : {"*", "4095", "4096x", "-1", "9223372036854775808", "5000\r\nContent-Range: bytes 0-4095/5000"}) {
        const auto headers = std::string("Content-Range: bytes 0-4095/") + value + "\r\n";
        assert(!range_total(headers.c_str(), 0, 4095));
    }
    assert(!range_total("Content-Range: bytes 1-4095/5000\r\n", 0, 4095));
    using namespace movian::plugins;
    char body[16];HttpResponse response{};
    Header header{"Accept","text/plain"};
    auto request=[&] {return http_request("https://fixture.invalid/",false,&header,1,nullptr,0,body,sizeof body,response);};
    assert(request()==refused && init_calls==1 && calls.empty() && live==0);
    assert(diagnostic.find("stage=net init")!=std::string::npos);
    assert(request()==0 && init_calls==2 && live==0 && response.status==200 && response.length==3);
    assert(resolve_timeout==15000000u && connect_timeout==15000000u &&
           send_timeout==15000000u && recv_timeout==15000000u);
    for(const char *stage:{"pool create","ssl init","http init","template create","redirect option",
        "resolve timeout","connect timeout","send timeout","receive timeout","tls options",
        "connection create","request create","request header","send request","status","response read"}) {
        bad=stage;response.length=9;std::strcpy(response.headers,"stale");calls.clear();
        assert(request()==refused && init_calls==2 && live==0);
        assert(response.failure_stage && !std::strcmp(response.failure_stage, stage));
        assert(diagnostic.find(std::string("stage=")+stage+" ")!=std::string::npos);
        assert(diagnostic.find("fixture.invalid")==std::string::npos);
        if(std::strcmp(stage,"response read")) assert(response.length==0 && response.headers[0]==0);
    }
    bad="";assert(request()==0 && response.length==3 && live==0);
    assert(http_request(nullptr,false,nullptr,0,nullptr,0,body,sizeof body,response)==-1);
    assert(response.status==0 && response.length==0 && !response.failure_stage);
    const std::string fixture = std::string(test_retracker) + test_announce + "test";
    assert(http_request(fixture.c_str(),false,nullptr,0,nullptr,0,body,sizeof body,response)==-1);
    assert(diagnostic.find("stage=fixture CA")!=std::string::npos && live==0);
    Header range{"Range", "bytes=0-4095"};
    assert(http_request(test_range_https,false,&range,1,nullptr,0,body,sizeof body,response)==-1);
    assert(diagnostic.find("stage=fixture CA")!=std::string::npos && live==0);
    const std::string other = std::string(test_range_https) + ".other";
    assert(http_request(other.c_str(),false,&range,1,nullptr,0,body,sizeof body,response)==0 && live==0);
    for (auto url : {"https://kinozal.cloudns.nz/details.php?id=1",
                     "https://KINOZAL.CLOUDNS.NZ:443/"}) {
        calls.clear();
        assert(http_request(url, false, &header, 1, nullptr, 0, body, sizeof body, response) == 0);
        const auto trust = std::find(calls.begin(), calls.end(), "CA load");
        const auto send = std::find(calls.begin(), calls.end(), "send request");
        assert(trust != calls.end() && send != calls.end() && trust < send && live == 0);
    }
    bad = "CA load";
    for (auto url : {"https://kinozal.cloudns.nz.other/", "https://kinozal.cloudns.nz:444/",
                     "http://kinozal.cloudns.nz/"}) {
        assert(http_request(url, false, nullptr, 0, nullptr, 0, body, sizeof body, response) == 0);
    }
    calls.clear();
    assert(http_request("https://kinozal.cloudns.nz/takelogin.php", true, nullptr, 0, "test", 4,
                        body, sizeof body, response) == refused);
    assert(!std::strcmp(response.failure_stage, "KinoZal CA") && live == 0);
    assert(std::find(calls.begin(), calls.end(), "send request") == calls.end());
    using namespace movian::plugins::http_trace;
    assert(auth_pair("uid=fixture; pass=mock"));
    assert(!auth_pair("xuid=fixture; pass=mock"));
    assert(!auth_pair("uid=fixture; pass="));
    assert(!auth_pair("uid=fixture; note=pass=mock"));
    constexpr char html[]="<form action='takelogin.php'><input name='password'><table class=\"t_peer w100p\"><td class=\"nam\"><a href='details.php'>";
    const auto m=markers(html,sizeof html-1);assert(m.login&&m.browse&&m.details&&!m.logout);
    assert(!markers(html,4).login);assert(!markers(nullptr,0).browse);
    std::puts("Native HTTP initialization/retry, stage errors, response reset and resource cleanup passed");
}
