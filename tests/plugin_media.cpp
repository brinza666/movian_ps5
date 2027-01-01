// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugin_media.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
using namespace movian::plugins;
namespace {
constexpr std::int64_t total=1'400'001;
int calls=0;
enum class Reply { good, bad_range, bad_length, full_body, cross_origin } reply=Reply::good;
int fixture(const char *,bool post,const Header *h,int count,const char *,std::size_t,char *body,std::size_t capacity,HttpResponse &r) noexcept {
    assert(!post && count==2 && !std::strcmp(h[0].name,"Range") && !std::strcmp(h[1].value,"identity")); ++calls;
    long long a=0,b=0;assert(std::sscanf(h[0].value,"bytes=%lld-%lld",&a,&b)==2);
    assert(a>=0 && b>=a && b<total && static_cast<std::size_t>(b-a+1)==capacity);
    if(reply==Reply::cross_origin) { r.status=302;std::strcpy(r.headers,"Location: https://other.example/file.mp4\r\n");return 0; }
    r.status=reply==Reply::full_body?200:206;
    r.length=reply==Reply::bad_length?capacity-1:capacity;
    std::snprintf(r.headers,sizeof r.headers,"Content-Range: bytes %lld-%lld/%lld\r\n",a,b,
                  static_cast<long long>(total+(reply==Reply::bad_range?1:0)));
    for(std::size_t i=0;i<capacity;++i)body[i]=static_cast<char>((a+i)%251);
    return 0;
}
}
int main() {
    assert(media_source("http://192.0.2.15/video").kind==MediaKind::http_file);
    assert(media_source("hls:http://192.0.2.15/live").kind==MediaKind::http_hls);
    assert(media_source("https://example.test/clip.mp4?token=xyz").kind==MediaKind::https_file);
    assert(media_source("https://example.test/live.M3U8?x=5").kind==MediaKind::https_hls);
    for(auto *u:{"","file:///etc/passwd","http://user:pass@host/","http://","http:///path","http://host/\nabc","https://host/#frag","hls:rtmp://host"})assert(media_source(u).kind==MediaKind::invalid);
    RangeMedia r(fixture);
    assert(r.open("https://example.test/video") && r.size()==total && calls==1);
    unsigned char buf[64]; assert(r.read(total,0,buf,64)==64 && calls==2 && buf[63]==63);
    assert(r.read(total,100,buf,64)==64 && calls==2 && buf[0]==100);
    assert(r.read(total,RangeMedia::cache_bytes+1,buf,64)==64 && calls==3);
    assert(r.read(total,total-3,buf,64)==3 && calls==4);
    assert(r.read(total,total,buf,64)==0 && calls==4);
    assert(r.read(total+1,0,buf,64)<0 && r.read(total,-1,buf,64)<0);
    for(auto failure:{Reply::bad_range,Reply::bad_length,Reply::full_body}) {
        reply=failure; std::memset(buf,0xCC,sizeof buf);
        assert(r.read(total,0,buf,64)<0 && buf[0]==0xCC);
    }
    reply=Reply::good; assert(r.read(total,0,buf,64)==64);
    reply=Reply::cross_origin; int before=calls; assert(!r.open("https://example.test/video") && calls==before+1);
    r.close();assert(r.size()==0);
    puts("Plugin HTTP source validation and bounded native range cache: hit, seek, EOF, response error and redirect isolation passed");
}
