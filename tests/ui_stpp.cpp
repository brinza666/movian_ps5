// SPDX-License-Identifier: GPL-3.0-or-later
// Shared production UI callbacks, exercised over a real loopback STPP socket.
// Replace only the shell boundary; the production shared UI and all worker
// lifecycle code below are compiled unchanged. A successful exit is inert here.
#define request_exit ui_test_request_exit
#include "ui.cpp"
#undef request_exit
#include <cassert>
#include <chrono>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

// Input and playback are inert: this test makes no audio/video claims.
static unsigned host_pressed;
static unsigned host_closes, host_exits;
static int host_exit_result=-1;
static pthread_t host_ui_thread;
static movian::keyboard::State host_keyboard=movian::keyboard::State::idle;
static bool host_bridge_keyboard_enabled=false,host_keyboard_masked=false,host_media_keyboard_enabled=false;
static char host_keyboard_text[481]{};

int movian::title_access::ui_test_request_exit() noexcept {
    assert(pthread_equal(pthread_self(),host_ui_thread));
    ++host_exits; return host_exit_result;
}
unsigned movian::pad::poll() noexcept { return host_pressed; }
movian::pad::Touch movian::pad::touch() noexcept { return {}; }
bool movian::keyboard::open(const char *, const char *, const char *initial, int length, bool masked) noexcept {
    if(!host_bridge_keyboard_enabled&&!host_media_keyboard_enabled)return false;
    assert(initial&&length==max_length);
    if(host_bridge_keyboard_enabled)assert(!initial[0]);
    host_keyboard_masked=masked;host_keyboard=State::open;return true;
}
movian::keyboard::State movian::keyboard::poll() noexcept { return host_keyboard; }
const char *movian::keyboard::text() noexcept { return host_bridge_keyboard_enabled||host_media_keyboard_enabled?host_keyboard_text:""; }
void movian::keyboard::clear() noexcept {
    if(host_bridge_keyboard_enabled||host_media_keyboard_enabled) {
        std::memset(host_keyboard_text,0,sizeof host_keyboard_text);
        host_keyboard=State::idle;
    }
}
#ifndef MOVIAN_UI_MEDIA_PLAYBACK_TEST
namespace movian::player {
Kind classify(const char *) noexcept { return Kind::none; }
bool open(const char *, char *, int, bool, const torrent::VerifiedFile *) noexcept { return false; }
bool open_remote(const char *, const char *, char *, int) noexcept { return false; }
void close() noexcept { ++host_closes; }
bool active() noexcept { return false; }
bool playing() noexcept { return false; }
void toggle_pause() noexcept {}
void seek_step_by(int) noexcept {}
const char *path() noexcept { return ""; }
const char *title() noexcept { return ""; }
double time() noexcept { return 0; }
double duration() noexcept { return 0; }
bool ended() noexcept { return false; }
int width() noexcept { return 0; }
int height() noexcept { return 0; }
bool handle(unsigned, bool (*)(int, bool)) noexcept { return false; }
bool tick() noexcept { return false; }
void draw(screen::Canvas &) noexcept {}
}
#endif
extern "C" int hwdec_ready() { return 0; }
extern "C" void hwdec_force_software(int) {}
extern "C" const char *hwdec_status() { return "Inert test decoder"; }
extern "C" int hwdec_open(hwdec_t **, int, int, int, int) { return -1; }
extern "C" void hwdec_headers(hwdec_t *, const uint8_t *, int) {}
extern "C" void hwdec_bind(hwdec_t *, uint8_t *, int, int) {}
extern "C" void hwdec_close(hwdec_t *) {}
extern "C" void hwdec_reset(hwdec_t *) {}
extern "C" int hwdec_flush(hwdec_t *) { return 0; }
extern "C" int hwdec_shown_width(const hwdec_t *) { return 0; }
extern "C" int hwdec_shown_height(const hwdec_t *) { return 0; }
extern "C" unsigned hwdec_mean_conversion_us(const hwdec_t *) { return 0; }
extern "C" int64_t hwdec_shown_pts(const hwdec_t *) { return -1; }
extern "C" int hwdec_visible_from_headers(int, const uint8_t *, int, int *, int *) { return -1; }
extern "C" int hwdec_feed(hwdec_t *, const uint8_t *, int, int64_t) { return -1; }
extern "C" int hwdec_extradata_annexb(int, const uint8_t *, int, uint8_t *, int, int *) { return -1; }
extern "C" int hwdec_packet_annexb(const uint8_t *, int, int, uint8_t *, int) { return -1; }

using Bytes = std::vector<uint8_t>;
static void put32(Bytes &b, uint32_t v) { for (int i=0;i<4;++i) b.push_back(v>>(8*i)); }
static uint32_t get32(const Bytes &b, size_t at) {
    assert(at+4<=b.size()); return uint32_t(b[at])|uint32_t(b[at+1])<<8|uint32_t(b[at+2])<<16|uint32_t(b[at+3])<<24;
}
static void add_path(Bytes &b, std::initializer_list<const char *> parts, bool end) {
    for(auto p:parts) { assert(strlen(p)<255); b.push_back(strlen(p)); b.insert(b.end(),p,p+strlen(p)); }
    if(end) b.push_back(0);
}
static void pump(unsigned ms=10) {
    const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(ms);
    do { (void)movian::ui::update(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
    while(std::chrono::steady_clock::now()<until);
}
struct Wire {
    int fd=-1; uint32_t next_sid=1; std::deque<Bytes> pending;
    explicit Wire(uint16_t port) {
        fd=socket(AF_INET,SOCK_STREAM,0); assert(fd>=0);
        sockaddr_in address{}; address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons(port);
        assert(connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof address)==0);
        const std::string request="GET /api/stpp HTTP/1.1\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Key: 1\r\n\r\n";
        send_all(Bytes(request.begin(),request.end()));std::string response;
        while(response.find("\r\n\r\n")==std::string::npos) { response.push_back(read(1)[0]);assert(response.size()<4096); }
        assert(response.starts_with("HTTP/1.1 101 "));
        send({0,3,0});auto hello=receive();assert(hello.size()==19&&hello[0]==0&&hello[1]==3);
    }
    ~Wire() { if(fd>=0) ::close(fd); }
    void send_all(const Bytes &b) {
        size_t at=0;while(at<b.size()) { auto n=::send(fd,b.data()+at,b.size()-at,MSG_NOSIGNAL);assert(n>0);at+=n; }
    }
    void send(const Bytes &b) {
        Bytes frame{130};if(b.size()<126) frame.push_back(b.size());
        else {frame.push_back(126);frame.push_back(b.size()>>8);frame.push_back(b.size());}
        frame.insert(frame.end(),b.begin(),b.end());send_all(frame);
    }
    Bytes read(size_t count) {
        Bytes b(count);size_t at=0;auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(at<count) {
            assert(std::chrono::steady_clock::now()<deadline);(void)movian::ui::update();pollfd p{fd,POLLIN,0};
            if(::poll(&p,1,5)>0) {auto n=recv(fd,b.data()+at,count-at,0);assert(n>0);at+=n;}
        }
        return b;
    }
    Bytes receive() {
        auto h=read(2);assert(h[0]==130&&!(h[1]&128));size_t n=h[1];
        if(n==126) {auto size=read(2);n=size_t(size[0])<<8|size[1];}
        assert(n<=65536);return read(n);
    }
    Bytes event(uint32_t sid,uint8_t kind) {
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        for(;;) {
            for(auto it=pending.begin();it!=pending.end();++it)
                if((*it)[1]==kind&&get32(*it,2)==sid) {auto result=*it;pending.erase(it);return result;}
            assert(std::chrono::steady_clock::now()<deadline);auto b=receive();assert(b.size()>=6&&b[0]==4);pending.push_back(std::move(b));
        }
    }
    uint32_t subscribe(uint32_t base,std::initializer_list<const char *> path) {
        const auto sid=next_sid++;Bytes b{1};put32(b,sid);put32(b,base);b.push_back(0);b.push_back(0);add_path(b,path,false);send(b);return sid;
    }
    std::string text(uint32_t sid) {auto b=event(sid,3);assert(b.size()>=7);return {b.begin()+7,b.end()};}
    std::vector<uint32_t> children(uint32_t sid) {
        event(sid,5);auto b=event(sid,6);std::vector<uint32_t> refs;
        for(size_t i=6;i<b.size();i+=4) refs.push_back(get32(b,i));return refs;
    }
    void open(const char *url) {
        Bytes b{5};put32(b,0);add_path(b,{"navigators","current","eventSink"},true);b.push_back(14);b.push_back(1);
        b.push_back(strlen(url));b.insert(b.end(),url,url+strlen(url));send(b);
    }
    void action(uint32_t base, const char *name, bool navigation=false) {
        Bytes b{5};put32(b,base);
        if(navigation) add_path(b,{"navigators","current","eventSink"},true);
        else add_path(b,{"eventSink"},true);
        b.push_back(1);b.push_back(strlen(name));b.insert(b.end(),name,name+strlen(name));send(b);
    }
    void dynamic(uint32_t base,const char *text) {
        Bytes b{5};put32(b,base);b.push_back(0);b.push_back(27);
        b.insert(b.end(),text,text+strlen(text));send(b);
    }
    void write_value(uint32_t base,const Bytes &payload) {
        Bytes b{3};put32(b,base);add_path(b,{"value"},true);b.insert(b.end(),payload.begin(),payload.end());send(b);
    }
    void integer(uint32_t base,int value) {
        Bytes payload{1};put32(payload,static_cast<uint32_t>(value));write_value(base,payload);
    }
    void string(uint32_t base,const std::string &value) {
        Bytes payload{3,0};payload.insert(payload.end(),value.begin(),value.end());write_value(base,payload);
    }
};
static volatile std::sig_atomic_t serving=1;
static void stop_serving(int) { serving=0; }
int main(int argc,char **argv) {
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    using namespace movian;using namespace movian::ui;
    host_ui_thread=pthread_self();
    assert(argc>=2&&font::load(argv[1]));assert(mkdir("download0",0700)==0||errno==EEXIST);
    settings::get()=settings::Data{};settings::save();
    g_place=Place::home;g_overlay=Overlay::none;
    const bool serve=argc>2&&std::string(argv[2])=="--serve";
    assert(g_property_server.start(serve?42011:0));publish_properties();
    if(serve) {
        std::signal(SIGINT,stop_serving);std::signal(SIGTERM,stop_serving);
        printf("Shared UI STPP listening on ws://127.0.0.1:%u/api/stpp\n",g_property_server.port());fflush(stdout);
        while(serving) pump();g_property_server.stop();return 0;
    }
    // Physical-controller boundary: same Home selections and chooser as PS5.
    auto button=[&](unsigned b){host_pressed=b; (void)ui::update(); host_pressed=0; (void)ui::update();};
    const char *capture_dir=std::getenv("MOVIAN_UI_HOME_CAPTURE_DIR");
    auto capture=[&](const char *name) {
        if(capture_dir) {
            const auto path=std::filesystem::path(capture_dir)/name;
            assert(screen::preview(ui::draw,path.c_str()));
        }
    };
#ifdef MOVIAN_UI_MEDIA_PLAYBACK_TEST
    if(argc>2&&std::string(argv[2])=="--local-media-only") {
        namespace testfs=std::filesystem;
        // Only disposable host paths; no external devices or user storage.
        const std::string folder=std::string(media_paths::library_media)+"/Films";
        char normalized[fs::max_path+1]{};
        assert(media_paths::normalize((folder+"/").c_str(),normalized)&&folder==normalized);
        assert(!media_paths::allowed("data/movian2")&&!media_paths::allowed("download0/plugins-v23"));
        assert(!media_paths::allowed("/mnt/sandbox")&&!media_paths::allowed("data/movian//Films"));
        assert(!media_paths::allowed("data/movian/../outside")&&!media_paths::allowed("data/movian/.hidden"));
        assert(!media_paths::allowed("https://temp.invalid/media"));
        testfs::create_directories(folder);
        testfs::create_directories(media_paths::title_media);
        testfs::create_directories("outside");
        std::ofstream("outside/Hidden.mp4")<<"outside fixture";
        std::ofstream(testfs::path(folder)/"readme.txt")<<"not media";
        std::ofstream(testfs::path(folder)/".hidden.mp4")<<"hidden";
        testfs::create_directory_symlink(testfs::absolute("outside"),testfs::path(folder)/"Linked folder");
        testfs::create_symlink(testfs::absolute("outside/Hidden.mp4"),testfs::path(folder)/"Linked video.mp4");
        assert(argc==4);
        const auto clip=testfs::path(folder)/"Synthetic clip.mpg";
        testfs::copy_file(argv[3],clip);
        settings::get().reference_home=true;
        // Home tiles preserve preexisting positions; local-media tile is last.
        g_home_tile=static_cast<int>(std::size(home_tiles))-1;
        button(pad::cross);assert(g_place==Place::videos&&!strcmp(g_stack[0].path,kMediaFoldersUri));
        auto row=[&](const char *path){for(int i=0;i<g_row_count;++i)if(!strcmp(g_rows[i].path,path))return i;assert(false);return -1;};
        assert(strstr(g_rows[row(media_paths::title_media)].detail,"Opened: no visible media"));
        assert(strstr(g_rows[row("usb0")].detail,"Unavailable"));
        capture("media-sources.ppm");
        // Remote commands cannot invoke the local path editor.
        property_open(kMediaAddUri);assert(!g_media_folder_keyboard);
        host_media_keyboard_enabled=true;
        auto fill=[&](const char *text){
            assert(g_media_folder_keyboard&&host_keyboard==keyboard::State::open);
            snprintf(host_keyboard_text,sizeof host_keyboard_text,"%s",text);
            host_keyboard=keyboard::State::accepted;pump(10);
            assert(!g_media_folder_keyboard&&host_keyboard==keyboard::State::idle);
        };
        g_stack[g_depth].selected=row(kMediaAddUri);button(pad::cross);fill("/user/home/private");
        assert(!settings::get().media_folder[0]);
        button(pad::cross);fill("data/movian/user-media/../outside");
        assert(!settings::get().media_folder[0]);
        button(pad::cross);fill("data/movian/user-media/Films/Linked folder");
        assert(!settings::get().media_folder[0]);
        button(pad::cross);fill(folder.c_str());assert(folder==settings::get().media_folder);
        settings::load();assert(folder==settings::get().media_folder);
        pump();assert(row(folder.c_str())>=0);
        g_stack[g_depth].selected=row(folder.c_str());button(pad::cross);pump();
        assert(g_stack[g_depth].media_only&&g_row_count==1&&!strcmp(g_rows[0].path,clip.c_str()));
        capture("media-folder.ppm");
        button(pad::cross);assert(player::active()&&player::playing());
        for(int i=0;i<30;++i)pump(30);
        assert(player::time()>0.4&&player::duration()>8.0);
        capture("media-playback.ppm");
        player::close();button(pad::circle);assert(g_depth==0);
        const auto descriptor=testfs::path(folder)/"QA.torrent";
        std::ofstream(descriptor)<<"synthetic metadata";
        testfs::create_symlink(testfs::absolute(descriptor),testfs::path(folder)/"Linked.torrent");
        assert(fs::media_file_accessible(descriptor.c_str(),nullptr));
        assert(!fs::media_file_accessible((testfs::path(folder)/"Linked.torrent").c_str(),nullptr));
        g_stack[0].selected=row(folder.c_str());button(pad::cross);pump();
        assert(g_row_count==2&&row(descriptor.c_str())>=0);
        button(pad::circle);assert(g_depth==0);
        g_stack[0].selected=row(media_paths::title_media);button(pad::cross);pump();
        assert(strstr(g_rows[0].title,"Folder opened"));capture("media-empty.ppm");
        button(pad::circle);g_stack[0].selected=row("usb0");button(pad::cross);pump();
        assert(strstr(g_rows[0].title,"unavailable"));capture("media-inaccessible.ppm");
        button(pad::circle);g_stack[0].selected=row(kMediaClearUri);button(pad::cross);pump();
        settings::load();assert(!settings::get().media_folder[0]&&testfs::exists(clip));
        // A crafted saved value cannot bypass the path allowlist on restart.
        std::ofstream("download0/settings.txt",std::ios::app)<<"media_folder=/user/home/private\n";
        settings::load();assert(!settings::get().media_folder[0]);
        host_media_keyboard_enabled=false;g_property_server.stop();
        puts("Local media controller: inaccessible vs empty, path validation, local-only save/reload, regular media filter, real MPEG-1 frames and non-destructive forget passed");
        return 0;
    }
#endif
    if(argc>2&&std::string(argv[2])=="--iptv-settings-only") {
        plugins::prepare_file_access();g_installed_count=plugins::catalog(g_installed_plugins);
        g_plugin_catalog_loaded=true;g_plugin_catalog_selection=0;
        for(int i=0;i<g_installed_count;++i)if(!strcmp(g_installed_plugins[i].id,"movian-ps5-samples"))g_plugin_catalog_selection=i+1;
        assert(g_plugin_catalog_selection>0);
        g_place=Place::plugins;button(pad::square);
        auto wait_page=[&](){for(int i=0;i<200&&g_plugin_job.busy;++i)pump(5);assert(!g_plugin_job.busy&&g_plugin_depth>0);};
        wait_page();auto choose=[&](){const auto &p=g_plugin_pages[g_plugin_depth-1];int row=-1;
            for(int i=0;i<p.count;++i)if(!strcmp(p.items[i].url,"iptv_url="))row=i;
            assert(row>=0);g_plugin_selection[g_plugin_depth-1]=row;button(pad::cross);
            assert(!strcmp(g_plugin_text_key,"iptv_url=")&&host_keyboard==keyboard::State::open);
        };
        host_media_keyboard_enabled=true;choose();
        property_open("page:home");assert(g_place==Place::plugins&&g_plugin_text_key[0]);
        snprintf(host_keyboard_text,sizeof host_keyboard_text,"%s","http://user:secret@fixture.invalid/channels.m3u");
        host_keyboard=keyboard::State::accepted;pump(10);
        assert(!g_plugin_text_key[0]&&host_keyboard==keyboard::State::idle&&!host_keyboard_text[0]);
        assert(!std::filesystem::exists("download0/plugins-v23/movian-ps5-samples.settings/iptv_url"));
        choose();
        std::string url="http://127.0.0.1:8765/"+std::string(70,'a')+"/channels.m3u";
        assert(url.size()>60&&url.size()<120);
        snprintf(host_keyboard_text,sizeof host_keyboard_text,"%s",url.c_str());
        host_keyboard=keyboard::State::accepted;pump(10);wait_page();
        assert(!g_plugin_text_key[0]&&host_keyboard==keyboard::State::idle&&!host_keyboard_text[0]);
        const auto &p=g_plugin_pages[g_plugin_depth-1];bool saved=false;
        for(int i=0;i<p.count;++i)if(!strcmp(p.items[i].url,"iptv_url="))saved=url==p.items[i].detail;
        assert(saved);capture("iptv-settings.ppm");
        std::ifstream in("download0/plugins-v23/movian-ps5-samples.settings/iptv_url");
        assert(std::string((std::istreambuf_iterator<char>(in)),{})==url);
        host_media_keyboard_enabled=false;g_property_server.stop();
        puts("My IPTV local controller: extended URL edit, credential refusal, remote guard, cleared input and persisted setting passed");
        return 0;
    }
    const bool bridge_temporary=argc>2&&std::string(argv[2])=="--cookie-bridge-temporary";
    if(bridge_temporary||(argc>2&&std::string(argv[2])=="--cookie-bridge-only")) {
        plugins::prepare_file_access();
        char error[128]{};
        assert(plugins::install("bridge-ui.zip",error,sizeof error));
        g_installed_count=plugins::catalog(g_installed_plugins);
        g_plugin_catalog_loaded=true;g_plugin_catalog_selection=0;
        for(int i=0;i<g_installed_count;++i)if(!strcmp(g_installed_plugins[i].id,"bridge-ui"))g_plugin_catalog_selection=i+1;
        assert(g_plugin_catalog_selection>0);
        g_place=Place::plugins;button(pad::cross);assert(g_overlay==Overlay::plugin_details);
        // No remote pad opening path, even if a future mapping emits Square.
        g_remote_pressed=pad::square;pump(20);assert(g_overlay==Overlay::plugin_details);
        button(pad::square);assert(g_overlay==Overlay::cookie_bridge);
        host_bridge_keyboard_enabled=true;
        assert(g_bridge.temporary==bridge_temporary);
        if(bridge_temporary) {
            assert(!plugins::storage::descriptor_ops().writable());
            capture("cookie-bridge-temporary.ppm");
            plugins::CookieBridgeStatus status{};
            assert(plugins::cookie_bridge_status(g_bridge.plugin,"https://synthetic.example",status)==plugins::CookieBridgeResult::unavailable);
        }
        auto fill=[&](const char *text,bool masked) {
            assert(host_keyboard==keyboard::State::open&&host_keyboard_masked==masked);
            snprintf(host_keyboard_text,sizeof host_keyboard_text,"%s",text);
            host_keyboard=keyboard::State::accepted;pump(10);
            assert(host_keyboard==keyboard::State::idle&&host_keyboard_text[0]==0);
        };
        auto row=[&](int n) {
            while(g_bridge.selection<n)button(pad::down);
            while(g_bridge.selection>n)button(pad::up);
            assert(g_bridge.selection==n);
        };
        auto zeroized=[](const char *p,std::size_t n){return std::all_of(p,p+n,[](char c){return c==0;});};
        button(pad::cross);fill("https://synthetic.example",false);
        assert(!strcmp(g_bridge.origin,"https://synthetic.example"));
        row(1);button(pad::left);assert(g_bridge.lifetime==0);
        row(2);button(pad::cross);fill("qa=synthetic-fixture",true);
        row(3);button(pad::cross);
        std::string long_chunk(110,'a');fill(long_chunk.c_str(),true);
        row(2);button(pad::cross);fill("second=only-synthetic",true);
        assert(g_bridge.length>120);
        capture("cookie-bridge-staged.ppm");
        // Rendering depends only on length, not content; compare two equally long staged values.
        if(capture_dir) {
            std::vector<uint32_t> pixels(screen::pixels(),screen::pixels()+screen::width*screen::height);
            const char save=g_bridge.header[3];g_bridge.header[3]='Z';capture("cookie-bridge-staged-alternate.ppm");
            g_bridge.header[3]=save;
            assert(std::equal(pixels.begin()+120*screen::width,pixels.end(),screen::pixels()+120*screen::width));
        }
        stpp::Command remote;remote.kind=stpp::Command::Kind::OpenURL;remote.binding="nav";remote.text="page:home";
        property_command(remote);assert(g_overlay==Overlay::cookie_bridge&&g_place==Place::plugins);
        remote.kind=stpp::Command::Kind::Dynamic;remote.binding="plugin:bridge-ui";remote.text="uninstall";
        property_command(remote);assert(!g_plugin_job.busy);
        row(6);button(pad::cross);assert(g_bridge.confirming);
        capture("cookie-bridge-confirm.ppm");
        button(pad::circle);assert(!g_bridge.confirming&&g_bridge.length==0&&zeroized(g_bridge.header,sizeof g_bridge.header));
        // Keyboard cancel must wipe all previously staged secret bytes.
        row(2);button(pad::cross);fill("qa=cancel-me",true);
        row(3);button(pad::cross);host_keyboard=keyboard::State::cancelled;pump(10);
        assert(g_bridge.length==0&&zeroized(g_bridge.header,sizeof g_bridge.header));
        row(2);button(pad::cross);fill("qa=timeout",true);
        g_bridge_last_input=screen::now_ms()-bridge_idle_ms;pump(10);
        assert(g_bridge.length==0&&zeroized(g_bridge.header,sizeof g_bridge.header));
        row(2);button(pad::cross);std::string at_limit(120,'x');fill(at_limit.c_str(),true);
        assert(g_bridge.length==0&&zeroized(g_bridge.header,sizeof g_bridge.header));
        // Complete import: multiple masked pair/chunk inputs, explicit local confirmation.
        row(2);button(pad::cross);fill("qa=synthetic-fixture",true);
        row(3);button(pad::cross);fill(long_chunk.c_str(),true);
        row(2);button(pad::cross);fill("second=synthetic",true);
        row(6);button(pad::cross);assert(g_bridge.confirming);
        remote.kind=stpp::Command::Kind::Action;remote.binding="nav";remote.text="Activate";
        property_command(remote);pump(20);assert(g_bridge.confirming&&!g_bridge_job.busy);
        button(pad::cross);
        auto wait_bridge=[&](){
            for(int i=0;i<200&&g_bridge_job.busy;++i)pump(5);
            assert(!g_bridge_job.busy&&g_bridge.status_known);
            assert(zeroized(g_bridge.header,sizeof g_bridge.header)&&zeroized(g_bridge_job.header,sizeof g_bridge_job.header));
        };
        wait_bridge();assert(g_bridge.status.count==2);
        assert(g_bridge.status.temporary_active==bridge_temporary);
        assert(g_bridge.status.earliest_expiry>=time(nullptr)+3500&&g_bridge.status.earliest_expiry<=time(nullptr)+3600);
        if(bridge_temporary)assert(!std::filesystem::exists("download0/plugins-v23/bridge-ui.stores"));
        capture("cookie-bridge-status.ppm");
        row(5);button(pad::cross);wait_bridge();assert(g_bridge.status.count==2);
        row(7);button(pad::cross);assert(g_bridge.confirming);
        capture("cookie-bridge-clear-confirm.ppm");
        button(pad::circle);
        plugins::CookieBridgeStatus status{};
        const auto check=bridge_temporary?plugins::temporary_cookie_bridge_status(g_bridge.plugin,g_bridge.origin,status):
                                          plugins::cookie_bridge_status(g_bridge.plugin,g_bridge.origin,status);
        assert(check==plugins::CookieBridgeResult::ok&&status.count==2);
        button(pad::cross);button(pad::cross);wait_bridge();assert(g_bridge.status.count==0&&!g_bridge.status.temporary_active);
        if(bridge_temporary)assert(!std::filesystem::exists("download0/plugins-v23/bridge-ui.stores"));
        capture("cookie-bridge-cleared.ppm");
        button(pad::circle);assert(g_overlay==Overlay::plugin_details&&!bridge_private());
        host_bridge_keyboard_enabled=false;g_property_server.stop();
        puts(bridge_temporary?"Temporary Cookie Bridge local consent, masked worker and clear, no disk storage, STPP refusal passed":
            "Cookie Bridge local-only controller, masked input, cancellation/zeroization, exact origin, worker import/status/clear and STPP refusal passed");
        return 0;
    }
    capture("classic-home.ppm");
    button(pad::right);button(pad::right);button(pad::cross);
    assert(g_overlay==Overlay::settings);
    for(int i=0;i<14&&g_settings_category!=5;++i) button(pad::down);
    assert(g_settings_category==5);
    button(pad::cross);
    for(int i=0;i<30&&selected_setting().action!=settings_menu::reference_home;++i) button(pad::down);
    assert(selected_setting().action==settings_menu::reference_home);
    button(pad::cross);assert(g_overlay==Overlay::setting_detail);
    button(pad::down);button(pad::circle);assert(!settings::get().reference_home);
    button(pad::cross);button(pad::down);button(pad::cross);assert(settings::get().reference_home);
    settings::load();assert(settings::get().reference_home);
    using settings_style::first_visible;
    assert(first_visible(0,14)==0 && first_visible(11,14)==0 && first_visible(13,14)==2 &&
           first_visible(1,2)==0);
    capture("reference-look.ppm");
    button(pad::circle);assert(!g_settings_in_category&&g_settings_category==5);
    for(int i=0;i<5;++i) button(pad::up);
    assert(g_settings_category==0);
    capture("reference-categories.ppm");
    // All categories and row types remain reachable using the unchanged input model.
    for(int i=0;i<static_cast<int>(settings_menu::categories.size());++i) {
        assert(g_settings_category==i&&!g_settings_in_category);
        button(pad::cross);
        assert(g_settings_in_category&&selected_setting().kind!=settings_menu::Kind::section);
        if(i==0) {
            capture("reference-general.ppm");
            button(pad::cross);assert(g_overlay==Overlay::setting_detail);
            capture("reference-pending.ppm");
            button(pad::circle);assert(g_overlay==Overlay::settings);
        } else if(i==1) {
            capture("reference-video-top.ppm");
            for(int j=0;j<20&&selected_setting().action!=settings_menu::seek_forward;++j) button(pad::down);
            assert(selected_setting().action==settings_menu::seek_forward);
            capture("reference-video-scrolled.ppm");
            button(pad::cross);assert(g_overlay==Overlay::setting_detail);
            capture("reference-chooser.ppm");
            const int before=settings::seek_override_choice(1);
            button(pad::down);button(pad::circle);assert(settings::seek_override_choice(1)==before);
        } else if(i==4) {
            button(pad::down);assert(selected_setting().action==settings_menu::time_format);
            const bool before=settings::get().clock_24h;
            button(pad::cross);button(before?pad::down:pad::up);button(pad::cross);
            settings::load();assert(settings::get().clock_24h!=before);
            button(pad::cross);button(before?pad::up:pad::down);button(pad::cross);
            settings::load();assert(settings::get().clock_24h==before);
        } else if(i==7) {
            const int parent=g_settings_row;
            button(pad::cross);assert(g_settings_subpage!=nullptr);
            capture("reference-subpage.ppm");
            button(pad::circle);assert(g_settings_subpage==nullptr&&g_settings_row==parent);
        } else if(i==9) {
            // Real long chooser: disk cache offers all thirteen target-bounded presets.
            auto select_action=[&](int action) {
                for(int n=0;n<40&&selected_setting().action!=action;++n) button(pad::down);
                assert(selected_setting().action==action);
            };
            const auto baseline=settings::get();
            char display[64];setting_value(settings_menu::tracker_protocols,display,sizeof display);
            assert(!strcmp(display,"TCP & UDP"));
            setting_value(settings_menu::remote_control,display,sizeof display);
            assert(!strcmp(display,baseline.remote_control?"On":"Off"));
            select_action(settings_menu::peer_connections);
            button(pad::cross);assert(g_overlay==Overlay::setting_detail);
            button(pad::right);capture("reference-numeric-preview.ppm");
            assert(settings::get().torrent_connections==baseline.torrent_connections);
            button(pad::circle);assert(settings::get().torrent_connections==baseline.torrent_connections);
            select_action(settings_menu::cache);
            button(pad::cross);assert(g_overlay==Overlay::setting_detail);
            button(pad::down);button(pad::cross);
            settings::load();assert(settings::get().torrent_cache_path==1);
            select_action(settings_menu::cache_size);
            button(pad::cross);assert(setting_choices(settings_menu::cache_size)==13);
            capture("reference-long-chooser-top.ppm");
            for(int n=0;n<12;++n) button(pad::down);
            assert(g_setting_choice==12&&dialog_style::first_visible(g_setting_choice,13)==3);
            capture("reference-long-chooser-bottom.ppm");
            button(pad::circle);assert(settings::get().torrent_cache_mib==baseline.torrent_cache_mib);
            button(pad::cross);button(pad::down);button(pad::cross);
            settings::load();assert(settings::get().torrent_cache_mib==8);
            button(pad::cross);button(pad::up);button(pad::cross);
            settings::load();assert(settings::get().torrent_cache_mib==baseline.torrent_cache_mib);
            select_action(settings_menu::cache);
            button(pad::cross);button(pad::up);button(pad::cross);
            settings::load();assert(settings::get().torrent_cache_path==baseline.torrent_cache_path);
            assert(dialog_style::slider_offset(0,1,100)==0);
            puts("Long chooser all 13 presets visible by scroll; cancel, commit, persisted restore and numeric preview passed");
        }
        button(pad::circle);assert(!g_settings_in_category&&g_settings_category==i);
        if(i+1<static_cast<int>(settings_menu::categories.size())) button(pad::down);
    }
    capture("reference-categories-scrolled.ppm");
    assert(g_settings_category==13);
    for(int i=0;i<8;++i) button(pad::up);
    assert(g_settings_category==5);
    button(pad::cross);
    for(int i=0;i<30&&selected_setting().action!=settings_menu::reference_home;++i) button(pad::down);
    assert(selected_setting().action==settings_menu::reference_home);
    button(pad::circle);button(pad::circle);assert(g_overlay==Overlay::none&&g_home_tile==2);
    puts("Reference Settings all categories, nested focus return, pending/choice cancellation, persisted setting restore and scroll passed");
    capture("reference-home.ppm");
    button(pad::up);assert(g_home_search_focused);capture("reference-search.ppm");
    button(pad::down);button(pad::left);button(pad::left);assert(g_home_tile==0);
    // Synthetic installed catalog; no repository/provider requests, no private plugin data.
    g_plugin_catalog_loaded=true;g_installed_count=10;g_plugin_catalog_selection=0;
    for(int i=0;i<g_installed_count;++i) {
        auto &plugin=g_installed_plugins[i];plugin={};
        snprintf(plugin.id,sizeof plugin.id,"qa-local-%02d",i);
        snprintf(plugin.title,sizeof plugin.title,"Local fixture %02d",i+1);
        copy_text(plugin.synopsis,sizeof plugin.synopsis,"Synthetic metadata only; no external media or credentials.");
        copy_text(plugin.version,sizeof plugin.version,"1.0");
        copy_text(plugin.author,sizeof plugin.author,"Local QA");
    }
    button(pad::cross);assert(g_place==Place::plugins);
    capture("reference-plugin-catalog.ppm");
    button(pad::cross);assert(g_repo_categories);
    capture("reference-plugin-categories.ppm");
    button(pad::right);assert(g_repo_category==1);
    // Populate the same bounded Page model a worker would produce, without fetching a repository.
    g_plugin_depth=1;g_plugin_page_repo[0]=true;g_plugin_selection[0]=0;
    auto &repo=g_plugin_pages[0];repo={};
    copy_text(repo.title,sizeof repo.title,"Local QA repository");
    repo.count=9;
    for(int i=0;i<repo.count;++i) {
        auto &item=repo.items[i];
        snprintf(item.id,sizeof item.id,"qa-package-%02d",i);
        snprintf(item.title,sizeof item.title,"Synthetic package %02d",i+1);
        copy_text(item.type,sizeof item.type,"package");copy_text(item.version,sizeof item.version,"2.0");
        copy_text(item.detail,sizeof item.detail,"Synthetic package listing");
    }
    for(int i=0;i<8;++i) button(pad::down);
    assert(g_plugin_selection[0]==8);
    capture("reference-repository-page.ppm");
    button(pad::cross);assert(g_overlay==Overlay::plugin_details&&g_plugin_detail==PluginDetail::repository);
    assert(!strcmp(g_detail_item.id,"qa-package-08"));
    button(pad::circle);assert(g_plugin_selection[0]==8);
    button(pad::circle);assert(g_plugin_depth==0&&g_repo_categories);
    button(pad::circle);assert(!g_repo_categories&&g_plugin_catalog_selection==0);
    repo={};g_plugin_page_repo[0]=false;g_plugin_selection[0]=0;
    for(int i=0;i<9;++i) button(pad::down);
    assert(g_plugin_catalog_selection==9);
    capture("reference-plugin-scrolled.ppm");
    button(pad::cross);assert(g_overlay==Overlay::plugin_details&&g_plugin_detail==PluginDetail::installed);
    assert(!strcmp(g_detail_plugin.id,"qa-local-08"));
    capture("reference-plugin-details.ppm");
    button(pad::circle);assert(g_overlay==Overlay::none&&g_plugin_catalog_selection==9);
    // ZIP picker uses the normal local source/folder browser. Do not install a dummy package.
    button(pad::triangle);assert(g_plugin_import);
    capture("reference-zip-picker.ppm");
    button(pad::down);button(pad::cross);assert(g_zip_depth==1);
    button(pad::circle);assert(g_zip_depth==0&&g_plugin_zip_selection==1);
    button(pad::circle);assert(!g_plugin_import&&g_plugin_catalog_selection==9);
    button(pad::circle);assert(g_place==Place::home&&g_overlay==Overlay::none&&g_home_tile==0);
    // Real directory enumeration on disposable fixture: scroll, open/back, grid, restore focus.
    namespace testfs=std::filesystem;
    const auto fixture=testfs::path(MOVIAN_DATA_DIR);
    testfs::create_directories(fixture/"A folder");
    for(int i=0;i<22;++i) {
        char name[64];snprintf(name,sizeof name,"Clip %02d.mp4",i+1);
        std::ofstream(fixture/name) << "Synthetic filename fixture, not media";
    }
    for(int i=0;i<3;++i) button(pad::right);
    button(pad::cross);assert(g_place==Place::videos);
    assert(g_row_count>=23&&g_rows[g_stack[g_depth].selected].kind==RowKind::folder);
    capture("reference-directory-list.ppm");
    button(pad::cross);assert(g_depth==1);
    button(pad::circle);assert(g_depth==0&&g_rows[g_stack[g_depth].selected].kind==RowKind::folder);
    for(int i=0;i<13;++i) button(pad::down);
    pump(350);
    assert(g_stack[g_depth].selected==13&&g_stack[g_depth].first>0);
    capture("reference-directory-scrolled.ppm");
    const std::string focused=g_rows[g_stack[g_depth].selected].path;
    button(pad::options);assert(g_overlay==Overlay::sidebar);
    for(int i=0;i<20&&g_sidebar_visible[g_sidebar_row].id!=MenuAction::page_layout;++i) button(pad::down);
    assert(g_sidebar_visible[g_sidebar_row].id==MenuAction::page_layout);
    button(pad::cross);assert(g_overlay==Overlay::browser_choice);
    capture("reference-browser-choice.ppm");
    button(pad::down);capture("reference-browser-choice-preview.ppm");button(pad::circle);
    assert(!browser_grid()&&g_overlay==Overlay::sidebar);
    button(pad::cross);assert(g_overlay==Overlay::browser_choice);
    button(pad::down);button(pad::cross);
    assert(browser_grid()&&!strcmp(g_rows[g_stack[g_depth].selected].path,focused.c_str()));
    button(pad::circle);assert(g_overlay==Overlay::none);
    capture("reference-directory-grid.ppm");
    button(pad::circle);assert(g_place==Place::home&&g_home_tile==3);
    testfs::remove_all(fixture);
    g_installed_count=0;g_plugin_catalog_loaded=false;g_plugin_catalog_selection=0;g_repo_category=0;g_active_plugin=0;
    button(pad::left);button(pad::left);button(pad::left);assert(g_home_tile==0);
    puts("Reference catalog/details/categories/ZIP picker and local list/grid, scroll and return-focus passed");
    button(pad::right);button(pad::right);button(pad::cross);
    assert(g_overlay==Overlay::settings&&g_settings_category==5);
    button(pad::cross);
    for(int i=0;i<30&&selected_setting().action!=settings_menu::reference_home;++i) button(pad::down);
    assert(selected_setting().action==settings_menu::reference_home);
    button(pad::cross);button(pad::up);button(pad::cross);settings::load();
    assert(!settings::get().reference_home);
    capture("restored-classic-settings.ppm");
    button(pad::circle);button(pad::circle);assert(g_overlay==Overlay::none&&g_home_tile==2);
    capture("restored-classic.ppm");
    g_home_tile=0;
    puts("Controller Home appearance choose/cancel/reload and rollback, search focus and Plugins route passed");
    if(argc>2 && std::string(argv[2])=="--home-only") {
        g_property_server.stop();
        return 0;
    }
    Wire wire(g_property_server.port());
    auto url=wire.subscribe(0,{"navigators","current","currentpage","url"});assert(wire.text(url)=="page:home");
    auto pages=wire.subscribe(0,{"navigators","current","pages"});auto home=wire.children(pages);assert(home.size()==1);
    assert(get32(wire.event(pages,10),6)==home[0]);
    auto page_url=wire.subscribe(home[0],{"url"});assert(wire.text(page_url)=="page:home");
    auto type=wire.subscribe(0,{"navigators","current","currentpage","model","type"});assert(wire.text(type)=="home");
    auto services=wire.subscribe(0,{"services","stable"});auto roots=wire.children(services);assert(roots.size()==std::size(home_tiles));
    bool settings_root=false,plugins_root=false;
    for(auto ref:roots) {auto s=wire.subscribe(ref,{"url"});auto value=wire.text(s);settings_root|=value=="settings:";plugins_root|=value=="movian:plugins";}
    assert(settings_root&&plugins_root);puts("Home services, current-page alias and selected-page reference passed");
    wire.open("settings:");assert(wire.text(url)=="settings:");assert(g_overlay==Overlay::settings&&!g_settings_in_category);
    const auto settings_ref=get32(wire.event(pages,10),6);assert(settings_ref!=home[0]);
    wire.open("settings:general");assert(wire.text(url)=="settings:general");assert(g_settings_in_category&&g_settings_category==0);
    const auto general_ref=get32(wire.event(pages,10),6);assert(general_ref!=settings_ref);
    assert(wire.text(wire.subscribe(general_ref,{"url"}))=="settings:general");
    auto rows_sid=wire.subscribe(0,{"navigators","current","currentpage","model","nodes"});auto rows=wire.children(rows_sid);
    uint32_t extension=0,quit_ref=0;
    for(auto ref:rows) {auto s=wire.subscribe(ref,{"metadata","title"});auto title=wire.text(s);if(title=="Show filename extensions") extension=ref;if(title=="Quit") quit_ref=ref;}
    assert(extension);auto value=wire.subscribe(extension,{"value"});assert(get32(wire.event(value,1),6)==1);
    wire.integer(extension,0);assert(get32(wire.event(value,1),6)==0);assert(!settings::get().show_extensions);
    settings::get().show_extensions=true;settings::load();assert(!settings::get().show_extensions);
    puts("Remote OpenURL and real boolean setting write persisted and pushed");
    // An independent local handler must update the same subscribed remote value.
    setting_nudge(settings_menu::extensions,1);assert(settings::get().show_extensions);
    assert(get32(wire.event(value,1),6)==1);settings::get().show_extensions=false;settings::load();assert(settings::get().show_extensions);
    // Out-of-range values and wrong types cannot change the shared persisted setting.
    wire.integer(extension,-1);wire.integer(extension,2);wire.integer(extension,INT32_MAX);
    wire.write_value(extension,{2,0,0,192,63}); // A valid float is still the wrong setting type.
    wire.write_value(extension,{3,0,'x'});wire.write_value(extension,{0});pump(250);
    assert(settings::get().show_extensions);settings::load();assert(settings::get().show_extensions);
    wire.integer(extension,0);assert(get32(wire.event(value,1),6)==0);assert(!settings::get().show_extensions);
    wire.integer(extension,1);assert(get32(wire.event(value,1),6)==1);assert(settings::get().show_extensions);
    puts("Independent local changes, bounded writes, restore and bidirectional pushes passed");
    // Native Movian sends tag 13 rather than an explicit replacement boolean.
    wire.write_value(extension,{13});assert(get32(wire.event(value,1),6)==0);assert(!settings::get().show_extensions);
    settings::get().show_extensions=true;settings::load();assert(!settings::get().show_extensions);
    wire.write_value(extension,{13});assert(get32(wire.event(value,1),6)==1);assert(settings::get().show_extensions);
    puts("Native boolean toggle updates the shared persisted setting and pushes both directions");
    {
        wire.open("settings:languages");assert(wire.text(url)=="settings:languages");
        auto list=wire.subscribe(0,{"navigators","current","currentpage","model","nodes"});
        auto items=wire.children(list);
        assert(items.size()>1 && wire.text(wire.subscribe(items[1],{"metadata","title"}))=="Time format");
        auto selected=[&](uint32_t sid){return get32(wire.event(sid,10),6);};
        assert(selected(list)==items[0]);
        wire.action(0,"Down",true);assert(selected(list)==items[1]);
        auto preview=wire.subscribe(items[1],{"preview"});
        auto current=wire.subscribe(items[1],{"current","title"});
        auto options=wire.subscribe(items[1],{"options"});
        auto refs=wire.children(options);
        auto highlight=[&](){return static_cast<int32_t>(get32(wire.event(preview,1),6));};
        const int from=!settings::get().clock_24h, to=1-from;
        auto check=[&](int index){
            assert(selected(options)==refs.at(index));
            assert(wire.text(current)==(index?"12 Hour":"24 Hour"));
            assert(current_choice(settings_menu::time_format)==index);
            settings::load();assert((!settings::get().clock_24h)==index);
        };
        assert(highlight()==-1);check(from);
        auto choose=[&](int start,const char *finish){
            wire.action(0,"Activate",true);assert(highlight()==start);
            wire.action(0,start?"Up":"Down",true);assert(highlight()==1-start);
            assert(current_choice(settings_menu::time_format)==start);
            wire.action(0,finish,true);assert(highlight()==-1);
        };
        choose(from,"Activate");check(to);
        choose(to,"Back");assert(g_overlay==Overlay::settings);
        settings::load();assert(current_choice(settings_menu::time_format)==to);
        choose(to,"Activate");check(from);
        puts("Time format dropdown commit, preview, Back and persisted restore passed");
    }
    wire.open("settings:bittorrent");
    assert(wire.text(url)=="settings:bittorrent");
    uint32_t connections=0;
    for(auto ref:wire.children(wire.subscribe(0,{"navigators","current","currentpage","model","nodes"})))
        if(wire.text(wire.subscribe(ref,{"metadata","title"}))=="Max number of connections") connections=ref;
    assert(connections);
    auto limit=wire.subscribe(connections,{"value"});
    const int first=get32(wire.event(limit,1),6);
    assert(first>=0&&first<8);
    assert(first==static_cast<int>(settings::get().torrent_connections)-1);
    const int other=first==6?2:6;
    wire.integer(connections,other);
    assert(get32(wire.event(limit,1),6)==other);
    assert(settings::get().torrent_connections==static_cast<unsigned>(other+1));
    settings::load();
    assert(settings::get().torrent_connections==static_cast<unsigned>(other+1));
    wire.integer(connections,-1);wire.integer(connections,8);wire.integer(connections,INT32_MAX);
    wire.write_value(connections,{2,0,0,192,63});
    wire.write_value(connections,{3,0,'x'});wire.write_value(connections,{0});
    pump(250);
    assert(settings::get().torrent_connections==static_cast<unsigned>(other+1));
    settings::load();
    assert(settings::get().torrent_connections==static_cast<unsigned>(other+1));
    wire.integer(connections,first);
    assert(get32(wire.event(limit,1),6)==first);
    assert(settings::get().torrent_connections==static_cast<unsigned>(first+1));
    settings::load();
    assert(settings::get().torrent_connections==static_cast<unsigned>(first+1));
    puts("Remote numeric connection limit write, bounds and restore persisted and pushed");
    {
        auto slurp=[](const char *path) {
            std::ifstream in(path,std::ios::binary);assert(in);
            return std::string(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());
        };
        const std::string original=network::config().system_name;
        const bool extensions=settings::get().show_extensions;
        const auto settings_before=slurp("download0/settings.txt");
        wire.open("settings:network");
        assert(wire.text(url)=="settings:network");
        uint32_t name_node=0;
        for(auto ref:wire.children(wire.subscribe(0,{"navigators","current","currentpage","model","nodes"})))
            if(wire.text(wire.subscribe(ref,{"metadata","title"}))=="System name") name_node=ref;
        assert(name_node);
        auto name_value=wire.subscribe(name_node,{"value"});
        assert(wire.text(name_value)==network::config().system_name);
        const std::string fixture="ps5-caf\xc3\xa9-\xd1\x8f";
        wire.string(name_node,fixture);
        assert(wire.text(name_value)==fixture);
        assert(std::strcmp(network::config().system_name,fixture.c_str())==0);
        network::load();
        assert(std::strcmp(network::config().system_name,fixture.c_str())==0);
        assert(slurp("download0/settings.txt")==settings_before);
        wire.string(name_node,"bad\nname");
        wire.string(name_node,"\xc0\xaf");
        wire.string(name_node,"\xed\xa0\x80");
        wire.string(name_node,"\xf4\x90\x80\x80");
        wire.string(name_node,"\xe2\x82");
        wire.string(name_node,std::string(96,'a'));
        wire.integer(name_node,1);
        pump(250);
        for(const auto &event:wire.pending)
            if(event.size()>=7 && event[1]==3 && get32(event,2)==name_value)
                assert(std::string(event.begin()+7,event.end())==fixture);
        assert(std::strcmp(network::config().system_name,fixture.c_str())==0);
        network::load();
        assert(std::strcmp(network::config().system_name,fixture.c_str())==0);
        assert(settings::get().show_extensions==extensions);
        assert(slurp("download0/settings.txt")==settings_before);
        wire.string(name_node,original);
        assert(wire.text(name_value)==original);
        network::load();
        assert(std::strcmp(network::config().system_name,original.c_str())==0);
        assert(slurp("download0/settings.txt")==settings_before);
        puts("Remote text system name write, UTF-8, reject and restore persisted and pushed");
    }
    wire.open("page:home");assert(wire.text(url)=="page:home");assert(g_overlay==Overlay::none&&g_place==Place::home);
    assert(quit_ref);
    // General -> Quit uses the actual local row handler and persists state. The
    // inert shell provider fails once: the title remains usable and retryable.
    property_open("settings:general");
    for(unsigned i=0;i<settings_rows().size();++i)
        if(settings_rows()[i].action==settings_menu::quit) g_settings_row=i;
    settings::get().show_extensions=false;
    assert(handle_overlay(pad::cross));assert(g_quit==QuitState::draining);
    pump();assert(host_exits==1&&host_closes==1&&g_quit==QuitState::idle);
    settings::get().show_extensions=true;settings::load();assert(!settings::get().show_extensions);
    puts("Local Quit saves state, closes playback and recovers from shell refusal");

    // Native Movian action.view delivers Activate to this row's eventSink.
    // Hold four real pthreads; completion must be acquired and joined before
    // their objects can be cleared or the shell can be asked to exit.
    struct Held { std::atomic<bool> release{false};std::atomic<bool> *ready; };
    auto worker=[](void *arg)->void* {
        auto &held=*static_cast<Held*>(arg);
        while(!held.release.load(std::memory_order_acquire)) usleep(1000);
        held.ready->store(true,std::memory_order_release);return nullptr;
    };
    Held held[4];
    auto hold=[&](auto &job,int i) {
        job.busy=true;job.ready=false;held[i].ready=&job.ready;
        assert(!pthread_create(&job.thread,nullptr,worker,&held[i]));
    };
    publish_properties(); // reacquire exports removed by the preceding Home page
    auto quit_rows=wire.children(wire.subscribe(0,{"navigators","current","currentpage","model","nodes"}));
    quit_ref=0;
    for(auto ref:quit_rows)
        if(wire.text(wire.subscribe(ref,{"metadata","title"}))=="Quit") quit_ref=ref;
    assert(quit_ref);
    hold(g_plugin_job,0);hold(g_artwork_job,1);hold(g_file_inspection,2);hold(g_torrent_job,3);
    g_torrent_job.cancel=false;host_keyboard=keyboard::State::open;
    wire.action(quit_ref,"Activate");pump(50);
    assert(g_quit==QuitState::draining&&g_torrent_job.cancel.load()&&host_exits==1&&host_closes==2);
    for(int i=0;i<4;++i) { held[i].release=true;pump(20);assert(host_exits==1); }
    assert(!g_plugin_job.busy&&!g_artwork_job.busy&&!g_file_inspection.busy&&!g_torrent_job.busy);
    host_keyboard=keyboard::State::cancelled;pump();host_keyboard=keyboard::State::idle;
    assert(host_exits==2&&g_quit==QuitState::idle);
    puts("Native remote Quit cancels transfer, joins every owned worker and waits for IME");

    // Keep an actual FTP control socket in a partial command. Shutdown must
    // remain nonblocking on the UI thread while its bounded receive finishes.
    int probe=socket(AF_INET,SOCK_STREAM,0);assert(probe>=0);
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    // Linux's ephemeral allocator normally chooses 32768+, outside the
    // console's valid FTP range. Reserve a disposable valid local port.
    bool bound=false;
    for(unsigned attempt=0;attempt<32 && !bound;++attempt) {
        const auto port=static_cast<uint16_t>(22000+(static_cast<unsigned>(getpid())+attempt)%8000);
        if(!network::valid_ftp_port(port)) continue;
        address.sin_port=htons(port);
        bound=!bind(probe,reinterpret_cast<sockaddr*>(&address),sizeof address);
    }
    assert(bound);
    socklen_t address_size=sizeof address;assert(!getsockname(probe,reinterpret_cast<sockaddr*>(&address),&address_size));
    ::close(probe);
    auto &cfg=network::config();cfg.ftp_server=true;cfg.ftp_port=ntohs(address.sin_port);
    strcpy(cfg.ftp_user,"fixture");strcpy(cfg.ftp_password,"fixture-pass");assert(network::restart_server());
    int ftp=socket(AF_INET,SOCK_STREAM,0);assert(ftp>=0);
    assert(!connect(ftp,reinterpret_cast<sockaddr*>(&address),sizeof address));
    pollfd ftp_ready{ftp,POLLIN,0};assert(::poll(&ftp_ready,1,2000)>0);
    char greeting[256];assert(recv(ftp,greeting,sizeof greeting,0)>0);assert(send(ftp,"US",2,MSG_NOSIGNAL)==2);
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    wire.action(0,"Quit",true);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(host_exits==2) {
        const auto before=std::chrono::steady_clock::now();(void)ui::update();
        assert(std::chrono::steady_clock::now()-before<std::chrono::milliseconds(100));
        assert(std::chrono::steady_clock::now()<deadline);
        if(g_quit==QuitState::draining) {
            fs::Entry entry{};int count=0,error=0;
            assert(network::list("net://0/",&entry,1,&count,&error,false,fs::SortOrder::filename,true)<0&&error==ECANCELED);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    assert(cfg.ftp_server&&network::server_running()&&g_quit==QuitState::idle);::close(ftp);
    network::begin_shutdown();while(!network::is_quiescent()) usleep(1000);
    cfg.ftp_server=false;assert(network::cancel_shutdown());
    puts("FTP shutdown drains a live partial command without blocking UI or changing enabled preference");

    // A separate FTP fixture withholds its greeting while the real asynchronous
    // listing worker owns the connection. Quit must wait, then join it when the
    // fixture closes; a fresh listing must remain rejected throughout shutdown.
    struct SilentFTP { int listener;std::atomic<bool> accepted{false},release{false}; } silent;
    silent.listener=socket(AF_INET,SOCK_STREAM,0);assert(silent.listener>=0);
    address.sin_port=0;assert(!bind(silent.listener,reinterpret_cast<sockaddr*>(&address),sizeof address));
    address_size=sizeof address;assert(!getsockname(silent.listener,reinterpret_cast<sockaddr*>(&address),&address_size));
    assert(!listen(silent.listener,1));
    pthread_t silent_thread;
    assert(!pthread_create(&silent_thread,nullptr,[](void *arg)->void* {
        auto &fixture=*static_cast<SilentFTP*>(arg);
        int client=accept(fixture.listener,nullptr,nullptr);assert(client>=0);
        fixture.accepted.store(true,std::memory_order_release);
        while(!fixture.release.load(std::memory_order_acquire)) usleep(1000);
        ::close(client);::close(fixture.listener);return nullptr;
    },&silent));
    snprintf(cfg.connections[0].url,sizeof cfg.connections[0].url,"ftp://127.0.0.1:%u/",ntohs(address.sin_port));
    strcpy(cfg.connections[0].user,"fixture");strcpy(cfg.connections[0].password,"fixture-pass");
    fs::Entry listing{};int list_count=0,list_error=0;
    assert(network::list("net://0/",&listing,1,&list_count,&list_error,false,fs::SortOrder::filename,true)<0&&list_error==EAGAIN);
    const auto connect_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(!silent.accepted.load(std::memory_order_acquire)) {
        assert(std::chrono::steady_clock::now()<connect_deadline);pump(5);
    }
    wire.action(0,"Quit",true);pump(50);
    assert(g_quit==QuitState::draining&&host_exits==3&&!network::is_quiescent());
    assert(network::list("net://0/",&listing,1,&list_count,&list_error,false,fs::SortOrder::filename,true)<0&&list_error==ECANCELED);
    silent.release=true;pthread_join(silent_thread,nullptr);
    const auto list_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(host_exits==3) { assert(std::chrono::steady_clock::now()<list_deadline);pump(5); }
    assert(host_exits==4&&g_quit==QuitState::idle);
    puts("Quit waits for the real network listing worker and rejects replacement jobs");

    // Real ZIP installation, Duktape routes/stores, worker removal and native
    // pluginInfo properties. No personal profile or external network is used.
    namespace fsys=std::filesystem;
    fsys::create_directories("app0/assets/plugins");
    fsys::copy_file(fsys::path(argv[1])/"../assets/plugins/host.js",
                   "app0/assets/plugins/host.js",fsys::copy_options::overwrite_existing);
    auto install_fixture=[](const char *id) {
        const std::string input=std::string(id)+".zip";
        char error[256];assert(plugins::install(input.c_str(),error,sizeof error));
        plugins::Plugin plugin{};const std::string archive=std::string("download0/plugins-v23/")+id+".zip";
        assert(plugins::inspect_package(archive.c_str(),plugin));
        assert(plugins::set_option(plugin,"retention=private"));
        plugins::Page page{};assert(plugins::open(plugin,nullptr,page,error,sizeof error)&&page.count==1);
        assert(fsys::exists(std::string("download0/plugins-v23/")+id+".stores/retention.json"));
        return plugin;
    };
    const auto local_plugin=install_fixture("remove-local");
    const auto remote_plugin=install_fixture("remove-remote");
    const auto keep_plugin=install_fixture("keep-fixture");
    g_installed_count=plugins::catalog(g_installed_plugins);assert(g_installed_count==3);g_plugin_catalog_loaded=true;
    g_place=Place::plugins;g_plugin_import=g_repo_categories=false;g_plugin_depth=2;
    g_plugin_pages[1].count=1;strcpy(g_plugin_pages[1].items[0].url,"fixture:stale");
    g_detail_plugin=local_plugin;g_plugin_detail=PluginDetail::installed;g_overlay=Overlay::plugin_details;
    auto detail=plugin_detail_actions();assert(detail.size()==1&&detail[0].id==MenuAction::plugin_remove);
    if(const char *capture=std::getenv("MOVIAN_UI_PLUGIN_CAPTURE")) assert(screen::preview(ui::draw,capture));
    run_plugin_detail(detail[0]);assert(g_plugin_job.busy);
    const auto local_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
    while(g_plugin_job.busy) {assert(std::chrono::steady_clock::now()<local_deadline);pump(5);}
    assert(!installed_by_id(local_plugin.id)&&installed_by_id(keep_plugin.id));
    assert(!fsys::exists(local_plugin.archive)&&!fsys::exists("download0/plugins-v23/remove-local.settings")&&
           !fsys::exists("download0/plugins-v23/remove-local.stores"));
    assert(g_plugin_depth==0&&g_plugin_pages[1].count==0);
    property_open("movian:plugin:remove-local");assert(!g_plugin_job.busy);
    wire.open("movian:plugins");pump(50);assert(publish_properties());
    assert(g_place==Place::plugins&&g_plugin_depth==0&&g_overlay==Overlay::none);
    Wire plugin_wire(g_property_server.port());
    puts("Inspecting native plugin catalog exports");
    auto plugin_nodes=plugin_wire.children(plugin_wire.subscribe(0,{"navigators","current","currentpage","model","nodes"}));
    printf("Inspecting %zu plugin catalog rows\n",plugin_nodes.size());
    assert(plugin_nodes.size()==static_cast<unsigned>(g_installed_count+2));
    uint32_t removal_ref=0;
    for(auto ref:plugin_nodes) if(plugin_wire.text(plugin_wire.subscribe(ref,{"url"}))=="movian:plugin:remove-remote") removal_ref=ref;
    assert(removal_ref&&plugin_wire.text(plugin_wire.subscribe(removal_ref,{"type"}))=="plugin");
    puts("Inspecting native plugin detail status");
    const auto remote_status=plugin_wire.subscribe(removal_ref,{"status","statustxt"});
    assert(plugin_wire.text(remote_status)=="Installed");
    assert(plugin_wire.text(plugin_wire.subscribe(removal_ref,{"metadata","author"}))=="Local test");
    assert(get32(plugin_wire.event(plugin_wire.subscribe(removal_ref,{"status","canUninstall"}),1),6)==1);
    puts("Sending native dynamic uninstall");
    plugin_wire.dynamic(removal_ref,"uninstall");pump(50);
    const auto remote_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
    while(g_plugin_job.busy) {assert(std::chrono::steady_clock::now()<remote_deadline);pump(5);}
    assert(!installed_by_id(remote_plugin.id)&&installed_by_id(keep_plugin.id));
    assert(!fsys::exists(remote_plugin.archive)&&fsys::exists(keep_plugin.archive));
    assert(plugin_wire.text(remote_status)=="Not installed");
    // A removed reference must not get reassigned to another installed plugin.
    plugin_wire.dynamic(removal_ref,"uninstall");pump(30);assert(!g_plugin_job.busy&&fsys::exists(keep_plugin.archive));
    plugins::Page kept{};char plugin_error[256];
    assert(plugins::open(keep_plugin,nullptr,kept,plugin_error,sizeof plugin_error)&&kept.count==1);
    g_overlay=Overlay::none;g_place=Place::home;
    puts("Local and native remote Uninstall remove real ZIP/settings/stores, invalidate pages and preserve other plugins");
    // The snapshot still names the plugin page until the publish throttle runs.
    pump(200);
    auto nav_url=wire.subscribe(0,{"navigators","current","currentpage","url"});
    assert(wire.text(nav_url)=="page:home");
    wire.open("movian:plugins");
    assert(wire.text(nav_url)=="movian:plugins");
    wire.open("movian:plugin:keep-fixture");
    assert(wire.text(nav_url)=="movian:plugin:keep-fixture");
    assert(g_plugin_depth==1&&g_plugin_pages[0].count==1);
    wire.action(0,"Back",true);
    assert(wire.text(nav_url)=="movian:plugins");
    assert(g_place==Place::plugins&&g_plugin_depth==0&&g_overlay==Overlay::none);
    wire.action(0,"Back",true);
    assert(wire.text(nav_url)=="page:home");
    assert(g_place==Place::home&&g_plugin_depth==0);
    {
        std::ifstream page_log("download0/movian-dns.txt");
        assert(page_log);
        std::string page_line;std::vector<std::string> page_urls;
        const std::string page_prefix="[movian-stpp] page url=";
        while(std::getline(page_log,page_line))
            if(page_line.rfind(page_prefix,0)==0) page_urls.push_back(page_line.substr(page_prefix.size()));
        assert(page_urls.size()>=5);
        assert(page_urls[page_urls.size()-5]=="page:home");
        assert(page_urls[page_urls.size()-4]=="movian:plugins");
        assert(page_urls[page_urls.size()-3]=="movian:plugin:keep-fixture");
        assert(page_urls[page_urls.size()-2]=="movian:plugins");
        assert(page_urls.back()=="page:home");
    }
    puts("Remote plugin OpenURL and Back restored catalog then page:home");

    run_sidebar_action({MenuAction::exit,"Exit"});pump(50);
    assert(host_exits==5&&g_quit==QuitState::idle);
    puts("Sidebar Exit uses the same orderly shutdown callback");
    host_exit_result=0;wire.action(0,"Quit",true);pump(50);
    assert(host_exits==6&&g_quit==QuitState::requested&&!g_property_server.port());
    const auto closes=host_closes;pump(50);assert(host_exits==6&&host_closes==closes);
    // Successful asynchronous exit stays in the live main loop and cannot
    // relaunch jobs, consume inputs or repeat the shell request.
    host_pressed=pad::cross;pump(20);host_pressed=0;
    assert(host_exits==6&&g_quit==QuitState::requested&&!g_property_server.port());
    g_property_server.stop();puts("Shared UI STPP host acceptance passed (inert playback; no PS5/audio claims)");
}
