// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugin_temporary_session.hpp"
#include <cassert>
#include <cstdio>
using namespace movian::plugins;
using namespace movian::plugins::temporary_session;
int main() {
    constexpr auto ok=CookieBridgeResult::ok,bad=CookieBridgeResult::invalid_input,cap=CookieBridgeResult::capacity;
    const char *origin="https://temp.invalid";CookieBridgeStatus status{};
    auto put=[&](const char *id,const char *url,unsigned ttl=50) {
        return import(id,url,"qa=first",8,1000,100,ttl,status);
    };
    assert(put("first",origin)==ok&&status.temporary_active&&status.temporary_expires==1050&&status.count==1);
    assert(put("first","https://temp.invalid:443")==ok);
    assert(put("another",origin)==ok);
    char out[4096]{},headers[8192]{};
    auto token=begin("first","https://TEMP.invalid/a",1001,200,out,false);
    assert(token&&!strcmp(out,"qa=first"));
    assert(!begin("first","http://temp.invalid/a",1001,200,out,false)&&!*out);
    assert(!begin("first","https://other.invalid/a",1001,200,out,false)&&!*out);
    assert(!begin("unknown","https://temp.invalid/a",1001,200,out,false)&&!*out);
    assert(begin("first","https://temp.invalid/a",1001,200,out,true)==token&&!*out);
    strcpy(headers,"Location: /ok\r\nSet-Cookie: qa=rotated; Path=/; Max-Age=99999\r\n Set-Cookie2: nope=bad\r\n\tcontinued\r\nSet-Cookie : malformed=redact\r\nCookie: echo=redact\r\nContent-Type: text/plain\r\n");
    finish("first","https://temp.invalid/a",token,headers,1001,200,true);
    assert(!strcmp(headers,"Location: /ok\r\nContent-Type: text/plain\r\n"));
    assert(begin("first","https://temp.invalid/a",1002,300,out,false)==token&&!strcmp(out,"qa=rotated"));
    assert(begin("another","https://temp.invalid/a",1002,300,out,false)&&!strcmp(out,"qa=first"));
    assert(inspect("first",origin,1002,300,false,status)==ok&&status.earliest_expiry==1050);
    // Explicit header response cannot overwrite the temporary session.
    strcpy(headers,"Set-Cookie: qa=ignored; Path=/\r\n");
    finish("first","https://temp.invalid/a",token,headers,1002,300,false);
    assert(!*headers&&begin("first","https://temp.invalid/a",1003,400,out,false)==token&&!strcmp(out,"qa=rotated"));
    // Server logout keeps an active empty slot until local clear/TTL.
    strcpy(headers,"Set-Cookie: qa=; Path=/; Max-Age=0\r\n");
    finish("first","https://temp.invalid/a",token,headers,1003,400,true);
    assert(begin("first","https://temp.invalid/a",1004,500,out,false)==token&&!*out);
    assert(inspect("first",origin,1004,500,false,status)==ok&&status.temporary_active&&status.count==0);
    assert(inspect("first",origin,1004,500,true,status)==ok&&!status.temporary_active);
    strcpy(headers,"Set-Cookie: qa=late; Path=/\r\n");
    finish("first","https://temp.invalid/a",token,headers,1004,500,true);
    assert(!*headers&&!begin("first","https://temp.invalid/a",1004,500,out,false));
    assert(put("first",origin)==ok);
    const auto replacement=begin("first","https://temp.invalid/a",1004,500,out,false);
    assert(replacement&&replacement!=token&&!strcmp(out,"qa=first"));
    strcpy(headers,"Set-Cookie: qa=late; Path=/\r\n");
    finish("first","https://temp.invalid/a",token,headers,1004,500,true);
    assert(begin("first","https://temp.invalid/a",1004,500,out,false)==replacement&&!strcmp(out,"qa=first"));
    // Monotonic expiry remains authoritative even if wall time goes backwards.
    prune(999,50100);
    assert(!active("first","https://temp.invalid/a",999,50100));
    for(auto &slot:slots) {
        assert(!slot.generation);
        const auto *p=reinterpret_cast<const unsigned char*>(&slot);
        for(std::size_t n=0;n<sizeof slot;++n)assert(!p[n]);
    }
    for(unsigned i=0;i<max_slots;++i){char id[16];snprintf(id,sizeof id,"id-%u",i);assert(put(id,origin)==ok);}
    assert(put("extra",origin)==cap);
    assert(put("id-0",origin)==ok); // Replacement never requires an extra slot.
    assert(put("id-0",origin,cookie_bridge::max_lifetime+1)==bad);
    clear_plugin("id-0");assert(!active("id-0","https://temp.invalid/a",1000,100));
    clear_all();for(auto &slot:slots)assert(!slot.generation);
    cookie_bridge::wipe(out,sizeof out);cookie_bridge::wipe(headers,sizeof headers);
    puts("Temporary slots: strict scope, TTL/monotonic expiry, capacity, redacted response, rotation, stale generation and wipe passed");
}
