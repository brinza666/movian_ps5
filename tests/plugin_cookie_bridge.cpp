// SPDX-License-Identifier: GPL-3.0-or-later
// Native-neutral Cookie Bridge, solely synthetic strings in a disposable profile.
#include "plugin_cookie_bridge.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs=std::filesystem;
using namespace movian::plugins;
using namespace movian::plugins::cookie_bridge;
static int unsupported_open(int,const char*,int,...) {errno=ENOSYS;return -1;}
int main()
{
    constexpr auto ok=CookieBridgeResult::ok,bad=CookieBridgeResult::invalid_input;
    constexpr auto cap=CookieBridgeResult::capacity,io=CookieBridgeResult::storage_error;
    constexpr char site[]="https://qa.example";
    constexpr char other[]="https://other.example";
    constexpr std::int64_t now=1000;
    fs::create_directory("profile");
    storage::Fd profile(::open("profile",dir_flags));assert(profile.value>=0);
    CookieBridgeStatus result{};
    auto put=[&](const char *id,const char *origin,const char *header,unsigned ttl=50) {
        return import_session(profile.value,id,origin,header,std::strlen(header),now,ttl,result);
    };
    auto check=[&](const char *id,const char *origin,std::int64_t when,unsigned count) {
        assert(inspect_session(profile.value,id,origin,when,false,result)==ok&&result.count==count);
    };
    check("fixture",site,now,0); assert(!fs::exists("profile/plugins-v23"));
    const auto unavailable=CookieBridgeResult::unavailable;
    const auto available=storage::descriptor_ops();assert(available.writable());
    auto missing=available;
    missing.verified=false; // Even non-null SDK addresses do not verify a runtime.
    auto deny=[&](const storage::DescriptorOps &ops) {
        result={7,99};
        assert(import_session(profile.value,"fixture",site,"qa=x",4,now,50,result,ops)==unavailable);
        assert(!result.count&&!result.earliest_expiry);
        assert(inspect_session(profile.value,"fixture",site,now,true,result,ops)==unavailable);
        assert(!result.count&&!result.earliest_expiry);
        assert(!fs::exists("profile/plugins-v23"));
    };
    deny(missing); assert(inspect_session(profile.value,"fixture",site,now,false,result,missing)==unavailable);
    missing=available;missing.open_relative=nullptr;deny(missing);
    assert(inspect_session(profile.value,"fixture",site,now,false,result,missing)==unavailable);
    missing=available;missing.mkdir_relative=nullptr;deny(missing);
    missing=available;missing.stat_relative=nullptr;deny(missing);
    missing=available;missing.rename_relative=nullptr;deny(missing);
    missing=available;missing.unlink_relative=nullptr;deny(missing);
    // Non-null but unsupported open must be recognized without creating a root.
    missing=available;missing.open_relative=unsupported_open;
    deny(missing);assert(inspect_session(profile.value,"fixture",site,now,false,result,missing)==unavailable);
    missing=available;missing.mkdir_relative=[](int,const char*,mode_t) noexcept->int {errno=ENOTSUP;return -1;};
    assert(import_session(profile.value,"fixture",site,"qa=x",4,now,50,result,missing)==unavailable);
    assert(!fs::exists("profile/plugins-v23"));
    // A valid but inaccessible profile is not a successful empty status.
    assert(inspect_session(-1,"fixture",site,now,false,result)==io);
    assert(put("fixture",site,"Cookie: qa=alpha; empty=")==ok&&result.count==2&&result.earliest_expiry==1050);
    assert(put("fixture",other,"qa=other")==ok&&result.count==1);
    assert(put("second",site,"qa=separate")==ok&&result.count==1);
    check("fixture",site,now,2);check("fixture","https://QA.example/",now,2);
    check("fixture","https://qa.example:443",now,0);
    check("fixture","https://sub.qa.example",now,0);
    check("fixture",site,1050,0);
    assert(put("fixture",site,"qa=replace")==ok&&result.count==1);
    // Refused mutations on existing storage leave exact bytes unchanged.
    const std::string jar_path="profile/plugins-v23/fixture.stores/httpcookies";
    auto bytes=[&](){std::ifstream in(jar_path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(in)),{});};
    const auto before=bytes();assert(!before.empty());
    for(int which=0;which<6;++which) {
        missing=available;
        switch(which){case 0:missing.verified=false;break;case 1:missing.open_relative=nullptr;break;
            case 2:missing.mkdir_relative=nullptr;break;case 3:missing.stat_relative=nullptr;break;
            case 4:missing.rename_relative=nullptr;break;case 5:missing.unlink_relative=nullptr;break;}
        assert(import_session(profile.value,"fixture",site,"qa=bad",6,now,50,result,missing)==unavailable);
        assert(inspect_session(profile.value,"fixture",site,now,true,result,missing)==unavailable);
        assert(bytes()==before);
    }
    missing=available;missing.rename_relative=[](int,const char*,int,const char*) noexcept->int {errno=ENOSYS;return -1;};
    assert(import_session(profile.value,"fixture",site,"qa=bad",6,now,50,result,missing)==unavailable);
    assert(inspect_session(profile.value,"fixture",site,now,true,result,missing)==unavailable);
    assert(!result.count&&!result.earliest_expiry&&bytes()==before);
    for(const auto &file:fs::directory_iterator(fs::path(jar_path).parent_path()))assert(file.path().filename()=="httpcookies");

    storage::Fd dir(store_dir(profile.value,"fixture",false));
    SecretJar saved;assert(read_jar(dir.value,saved.jar)==ok);
    char header[4096]{};
    saved.jar.header("https://qa.example/video",header,now);assert(!strcmp(header,"qa=replace"));
    saved.jar.header("https://other.example/",header,now);assert(!strcmp(header,"qa=other"));
    saved.jar.header("http://qa.example/",header,now);assert(!*header);
    saved.jar.header("https://qa.example:443/",header,now);assert(!*header);
    saved.jar.header("https://sub.qa.example/",header,now);assert(!*header);
    struct stat mode{};assert(!fstatat(dir.value,filename,&mode,AT_SYMLINK_NOFOLLOW));
    assert((mode.st_mode&0777)==0600&&S_ISREG(mode.st_mode)&&mode.st_nlink==1);
    for(const char *origin:{"http://qa.example","https://qa.example/path","https://qa.example?x=1",
                            "https://a@qa.example","https://qa.example#x","https://qa.example:65536",
                            "https://qa.example:0","https://qa..example","https://qa.example/../x",
                            "https://-qa.example","https://qa.example.","https://qa.example\\x",
                            "https://qa.example:0443","https://qa.example\n","https://[::1]"}) {
        assert(put("fixture",origin,"qa=x")==bad);
    }
    for(const char *value:{"qa=1; qa=2","qa=1;","qa=1; ","qa=1; ;","qa","=no","qa=x\r\nX:1",
                           "qa=x; Path=/","qa=two words","qa=\"quoted\"","qa=x; Domain=qa.example",
                           "qa=1; SameSite=Lax","qa=x; Secure","qa=x; Max-Age=999","qa=x; bad name=v"})
        assert(put("fixture",site,value)==bad);
    assert(put("fixture",site,"qa=x",0)==bad);
    assert(put("fixture",site,"qa=x",max_lifetime+1)==bad);
    assert(put("../escape",site,"qa=x")==bad);
    std::string too_large(4096,'x');assert(put("fixture",site,too_large.c_str())==bad);
    std::string too_many;
    for(int i=0;i<17;++i){if(i)too_many+="; ";too_many+="n"+std::to_string(i)+"=x";}
    assert(put("fixture",site,too_many.c_str())==cap);
    // Capacity against unrelated authority, not eviction or partial import.
    std::string full;
    for(int i=0;i<16;++i){if(i)full+="; ";full+="n"+std::to_string(i)+"=x";}
    assert(put("fixture",site,full.c_str())==cap);
    check("fixture",site,now,1);check("fixture",other,now,1);
    assert(inspect_session(profile.value,"fixture",site,now,true,result)==ok&&result.count==0);
    check("fixture",site,now,0);check("fixture",other,now,1);check("second",site,now,1);
    // Refuse malformed/truncated jar and symlink/hardlink destinations.
    fs::create_directory("outside");
    std::ofstream("outside/marker")<<"safe";
    fs::create_directory("profile/plugins-v23/linked.stores");
    fs::create_symlink(fs::absolute("outside/marker"),"profile/plugins-v23/linked.stores/httpcookies");
    assert(put("linked",site,"qa=x")==io);
    fs::create_directory_symlink(fs::absolute("outside"),"profile/plugins-v23/dirlink.stores");
    assert(put("dirlink",site,"qa=x")==io);
    fs::create_directory("profile/plugins-v23/broken.stores");
    std::ofstream("profile/plugins-v23/broken.stores/httpcookies")<<"bad";
    assert(put("broken",site,"qa=x")==io);
    assert(fs::file_size("profile/plugins-v23/broken.stores/httpcookies")==3);
    // Correct-size corrupt active record must also be rejected without rewrite.
    fs::create_directory("profile/plugins-v23/corrupt.stores");
    CookieJar corrupt{};corrupt.entries[0].expires=now+3600;
    std::memset(corrupt.entries[0].authority,'x',sizeof corrupt.entries[0].authority);
    std::ofstream("profile/plugins-v23/corrupt.stores/httpcookies",std::ios::binary).write(reinterpret_cast<const char *>(&corrupt),sizeof corrupt);
    assert(put("corrupt",site,"qa=x")==io);
    CookieJar reread{};std::ifstream("profile/plugins-v23/corrupt.stores/httpcookies",std::ios::binary).read(reinterpret_cast<char *>(&reread),sizeof reread);
    assert(!std::memcmp(&corrupt,&reread,sizeof corrupt));

    fs::create_directory("profile/plugins-v23/hard.stores");
    fs::create_hard_link("outside/marker","profile/plugins-v23/hard.stores/httpcookies");
    assert(put("hard",site,"qa=x")==io&&fs::file_size("outside/marker")==4);
    wipe(header,sizeof header);
    std::puts("Cookie Bridge exact origin/TTL, atomic replacement, plugin isolation, masked status, input/capacity rejection, clear, link safety and fail-closed descriptor capabilities passed");
}
