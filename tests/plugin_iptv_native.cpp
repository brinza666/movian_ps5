// SPDX-License-Identifier: GPL-3.0-or-later
// Actual bundled service + setting path + Duktape bridge; no real HTTP.
#include "plugins.hpp"
#include "plugin_http.hpp"
#include "plugin_iptv_url.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs=std::filesystem;
using namespace movian::plugins;
constexpr char url[]="http://127.0.0.1:8765/channels.m3u";
constexpr char route[]="movian-ps5-samples:my-iptv";
static unsigned requests;
static int response_status=200;
static std::string response_text;
int movian::plugins::http_request(const char *target,bool post,const Header *,int count,
    const char *,std::size_t,char *body,std::size_t capacity,HttpResponse &response) noexcept {
    assert(!strcmp(target,url)&&!post&&count==0);
    ++requests;response={};response.status=response_status;
    strcpy(response.headers,response_status==302?"Location: https://blocked.invalid/playlist.m3u\r\n":"Content-Type: application/x-mpegURL\r\n");
    assert(response_text.size()<capacity);
    memcpy(body,response_text.data(),response_text.size());response.length=response_text.size();
    return 0;
}
std::string bytes(const char *path){std::ifstream in(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});}
int main() {
    assert(iptv_url::allowed(url));
    for(auto invalid:{"http://user:pw@fixture.invalid/a","https://fixture.invalid/a?token=x","http://fixture.invalid//a",
                      "http://fixture.invalid/../a","http://fixture.invalid:99999/a","http://fixture.invalid/a\n",
                      "https://fixture.invalid/a#frag","http://fixture.invalid/%61","file:///tmp/a","http://-test.invalid/a"})
        assert(!iptv_url::allowed(invalid));
    prepare_file_access();
    Plugin list[max_installed]{},sample{};
    const int count=catalog(list);assert(count==1);
    for(int i=0;i<count;++i)if(!strcmp(list[i].id,"movian-ps5-samples"))sample=list[i];
    assert(sample.id[0]&&!sample.archive[0]&&!removable(sample));
    char error[128]{};Page page{};
    auto visit=[&](const char *where){assert(open(sample,where,page,error,sizeof error));};
    visit(route);assert(!requests&&strstr(page.notice,"Set your authorized"));
    visit(nullptr);assert(!requests);
    bool menu=false;for(int i=0;i<page.count;++i)menu|=!strcmp(page.items[i].title,"My IPTV / M3U playlist");
    assert(menu);
    assert(!set_option(sample,"iptv_url=http://user:secret@fixture.invalid/a"));
    assert(!set_option(sample,"iptv_url=http://fixture.invalid/a?password=secret"));
    const char *path="download0/plugins-v23/movian-ps5-samples.settings/iptv_url";
    assert(!fs::exists(path));
    std::string assignment=std::string("iptv_url=")+url;
    assert(set_option(sample,assignment.c_str())&&bytes(path)==url);
    visit("#settings");
    bool option=false;for(int i=0;i<page.count;++i)if(!strcmp(page.items[i].url,"iptv_url="))
        option=!strcmp(page.items[i].detail,url);
    assert(option&&!requests);
    response_text="#EXTM3U\n#EXTINF:-1,First direct MP4\nclip.mp4\n#EXTINF:-1,Clear fMP4 HLS\nhls/stream.m3u8\n"
                  "#EXTINF:-1,HTTPS MP4\nhttps://fixture.invalid/clip.mp4\n#EXTINF:-1,HTTPS HLS\nhttps://fixture.invalid/live.m3u8\n"
                  "#EXTINF:-1,Wrong scheme\nfile:///tmp/ignore.mp4\n#EXTINF:-1,DRM\n#KODIPROP:license_key=invalid\nclip.mp4\n";
    for(int i=0;i<32;++i){char row[96];snprintf(row,sizeof row,"#EXTINF:-1,Channel %d\nclip%d.mp4\n",i,i);response_text+=row;}
    visit(route);assert(requests==1&&page.count==16);
    assert(!strcmp(page.items[0].url,"http://127.0.0.1:8765/clip.mp4")&&!strcmp(page.items[0].type,"stream"));
    assert(!strcmp(page.items[1].url,"hls:http://127.0.0.1:8765/hls/stream.m3u8")&&!strcmp(page.items[1].type,"stream"));
    assert(!strcmp(page.items[2].url,"https://fixture.invalid/clip.mp4"));
    assert(!strcmp(page.items[3].type,"notice")&&strstr(page.items[3].title,"HTTPS HLS"));
    assert(!strcmp(page.items[15].type,"next")&&strstr(page.notice,"2 unsupported"));
    std::string next=page.items[15].url;visit(next.c_str());
    assert(requests==2&&page.count==16&&!strcmp(page.items[0].title,"Channel 11"));
    next=page.items[15].url;visit(next.c_str());
    assert(requests==3&&page.count==6&&!strcmp(page.items[0].title,"Channel 26"));
    response_status=302;visit(route);assert(requests==4&&!page.count&&strstr(page.notice,"redirects"));
    response_status=200;
    response_text="#EXTM3U\n#EXT-X-KEY:METHOD=AES-128\nclip.mp4";
    visit(route);assert(requests==5&&!page.count&&strstr(page.notice,"not an HLS"));
    // Invalid manually edited setting never appears in settings, nor reaches mock.
    std::ofstream(path)<<"http://name:secret@fixture.invalid/channels.m3u";
    visit("#settings");for(int i=0;i<page.count;++i)assert(!strstr(page.items[i].detail,"secret"));
    visit(route);assert(requests==5&&!page.count&&strstr(page.notice,"Set your authorized"));
    assert(set_option(sample,"iptv_url=")&&bytes(path).empty());
    visit(route);assert(requests==5);
    puts("My IPTV actual native-host catalog, persisted credential-free setting, Duktape route/replay, direct rows, redirect/DRM refusal and invalid setting redaction passed");
}
