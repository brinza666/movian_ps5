// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "plugin_cookie_bridge.hpp"

namespace movian::plugins::temporary_session {
// In-process only. Never serialize or hand a jar to JS, remote commands or
// the legacy disk session store. A slot shadows one exact plugin/authority.
inline constexpr unsigned max_slots=8;
struct Slot {
    std::uint64_t generation=0,deadline=0;
    std::int64_t expires=0;
    char id[64]{},host[264]{};
    CookieJar jar{};
};
inline Slot slots[max_slots]{};
inline cookie_bridge::JarLock mutex;
inline std::uint64_t serial=0;
inline void erase(Slot &slot) noexcept { cookie_bridge::wipe(&slot,sizeof slot); }
inline void prune_locked(std::int64_t now,std::uint64_t mono) noexcept {
    for(auto &slot:slots) if(slot.generation) {
        if(now<=0||!mono||now>=slot.expires||mono>=slot.deadline)erase(slot);
        else for(auto &e:slot.jar.entries)
            if(e.expires&&e.expires<=now)cookie_bridge::wipe(&e,sizeof e);
    }
}
inline void prune(std::int64_t now,std::uint64_t mono) noexcept {
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);
}
inline Slot *find_locked(const char *id,const char *host) noexcept {
    for(auto &slot:slots)
        if(slot.generation&&!std::strcmp(slot.id,id)&&!std::strcmp(slot.host,host))return &slot;
    return nullptr;
}
inline bool request_host(const char *url,char (&host)[264]) noexcept {
    char raw[264]{},origin[272]{};
    const char *path=nullptr;
    if(!url||!CookieJar::origin(url,raw,path))return false;
    std::snprintf(origin,sizeof origin,"https://%s",raw);
    return cookie_bridge::authority(origin,host);
}
inline CookieBridgeStatus describe(const Slot &slot,std::int64_t now) noexcept {
    auto result=cookie_bridge::status(slot.jar,slot.host,now);
    result.temporary_active=true;result.temporary_expires=slot.expires;
    return result;
}
inline CookieBridgeResult import(const char *id,const char *origin,const char *header,std::size_t length,
                                 std::int64_t now,std::uint64_t mono,unsigned ttl,CookieBridgeStatus &result) noexcept {
    result={};
    if(!storage::valid_id(id)||!mono||mono>UINT64_MAX-std::uint64_t(ttl)*1000)return CookieBridgeResult::invalid_input;
    cookie_bridge::SecretJar incoming;
    const auto rc=cookie_bridge::parse(origin,header,length,now,ttl,incoming.jar);
    if(rc!=CookieBridgeResult::ok)return rc;
    char host[264]{};
    if(!cookie_bridge::authority(origin,host))return CookieBridgeResult::invalid_input;
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);
    Slot *slot=find_locked(id,host);
    if(!slot)for(auto &candidate:slots)if(!candidate.generation){slot=&candidate;break;}
    if(!slot)return CookieBridgeResult::capacity; // No eviction of another session.
    erase(*slot);if(!++serial)++serial;
    slot->generation=serial;slot->deadline=mono+std::uint64_t(ttl)*1000;slot->expires=now+ttl;
    std::strcpy(slot->id,id);std::strcpy(slot->host,host);slot->jar=incoming.jar;
    result=describe(*slot,now);return CookieBridgeResult::ok;
}
inline CookieBridgeResult inspect(const char *id,const char *origin,std::int64_t now,std::uint64_t mono,
                                  bool clear,CookieBridgeStatus &result) noexcept {
    result={};char host[264]{};
    if(!storage::valid_id(id)||!cookie_bridge::authority(origin,host)||now<=0||!mono)return CookieBridgeResult::invalid_input;
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);
    if(auto *slot=find_locked(id,host)) {
        if(clear)erase(*slot);else result=describe(*slot,now);
    }
    return CookieBridgeResult::ok;
}
inline bool active(const char *id,const char *url,std::int64_t now,std::uint64_t mono) noexcept {
    char host[264]{};
    if(!storage::valid_id(id)||!request_host(url,host))return false;
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);return find_locked(id,host)!=nullptr;
}
inline std::uint64_t begin(const char *id,const char *url,std::int64_t now,std::uint64_t mono,
                           char (&out)[4096],bool explicit_cookie) noexcept {
    out[0]=0;char host[264]{};
    if(!storage::valid_id(id)||!request_host(url,host))return 0;
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);
    const auto *slot=find_locked(id,host);
    if(!slot)return 0;
    if(!explicit_cookie)slot->jar.header(url,out,now);
    // Keep an active zero-cookie slot after a server deletion so the legacy
    // persistent jar never silently resumes before expiry or local clear.
    return slot->generation;
}
inline void finish(const char *id,const char *url,std::uint64_t token,char (&headers)[8192],
                   std::int64_t now,std::uint64_t mono,bool derive) noexcept {
    // All matching temporary requests bypass legacy jar I/O, even if the
    // slot is cleared, replaced or expires while the transport is running.
    char host[264]{};
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    prune_locked(now,mono);
    Slot *slot=derive&&request_host(url,host)?find_locked(id,host):nullptr;
    if(slot&&slot->generation!=token)slot=nullptr;
    // Remove response Set-Cookie fields from the caller-visible headers.
    // The selected server can still send arbitrary body/redirect data.
    char *read=headers,*write=headers;bool skipped=false;
    const auto length=strnlen(headers,sizeof headers);
    if(length==sizeof headers){cookie_bridge::wipe(headers,sizeof headers);return;}
    while(*read) {
        const auto n=std::strcspn(read,"\r\n");
        auto *next=read+n;
        while(*next=='\r'||*next=='\n')++next;
        const auto leading=std::strspn(read," \t");
        const auto *line=read+leading;
        const auto *colon=static_cast<const char*>(std::memchr(line,':',n-leading));
        auto key_len=colon?static_cast<std::size_t>(colon-line):0;
        while(key_len&&(line[key_len-1]==' '||line[key_len-1]=='\t'))--key_len;
        const bool cookie=key_len==10&&!strncasecmp(line,"Set-Cookie",10);
        const bool cookie2=key_len==11&&!strncasecmp(line,"Set-Cookie2",11);
        const bool cookie_echo=key_len==6&&!strncasecmp(line,"Cookie",6);
        const bool redact=cookie||cookie2||cookie_echo||(skipped&&leading>0);
        const auto field_len=colon?static_cast<std::size_t>(read+n-colon-1):0;
        if(cookie&&slot&&colon==line+10&&field_len<2048) {
            char field[2048]{};
            std::memcpy(field,colon+1,field_len);
            slot->jar.set(url,field+std::strspn(field," \t"),now);
            cookie_bridge::wipe(field,sizeof field);
            for(auto &e:slot->jar.entries)if(e.expires>slot->expires)e.expires=slot->expires;
        }
        if(!redact) {
            const auto used=static_cast<std::size_t>(next-read);
            std::memmove(write,read,used);write+=used;
        }
        skipped=redact;read=next;
    }
    cookie_bridge::wipe(write,sizeof headers-static_cast<std::size_t>(write-headers));
}
inline void clear_plugin(const char *id) noexcept {
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    for(auto &slot:slots)if(slot.generation&&!std::strcmp(slot.id,id))erase(slot);
}
inline void clear_all() noexcept {
    const std::lock_guard<cookie_bridge::JarLock> lock(mutex);
    for(auto &slot:slots)erase(slot);
}
} // namespace movian::plugins::temporary_session
