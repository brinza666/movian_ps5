// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "plugin_cookies.hpp"
#include "plugins.hpp"
#include "plugin_storage.hpp"
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <iterator>
#include <mutex>
#include <pthread.h>

namespace movian::plugins {
namespace cookie_bridge
{
inline constexpr std::size_t max_header=4095;
inline constexpr unsigned max_lifetime=7*86400;
inline constexpr char filename[]="httpcookies";
inline constexpr int dir_flags=O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
// Match the title's existing noexcept pthread lock wrapper. std::mutex::lock
// may throw and would pull unsupported exception-unwind symbols into PS5.
struct JarLock {
    pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
    void lock() noexcept {pthread_mutex_lock(&mutex);}
    void unlock() noexcept {pthread_mutex_unlock(&mutex);}
};
inline JarLock jar_locks[16];
// Bounded stripes: one plugin transaction never races an import/clear for
// that ID, while unrelated plugin workers need not all wait for one request.
inline JarLock &lock_for(const char *id) noexcept
{
    unsigned h=2166136261u;
    if(id)for(;*id;++id)h=(h^static_cast<unsigned char>(*id))*16777619u;
    return jar_locks[h%std::size(jar_locks)];
}
inline void wipe(void *p,std::size_t n) noexcept
{
    auto *bytes=static_cast<volatile unsigned char *>(p);
    while(n--) *bytes++=0;
}
struct SecretJar {
    CookieJar jar{};
    ~SecretJar(){wipe(&jar,sizeof jar);}
};
inline bool alnum_ascii(unsigned char c) noexcept
{
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
}
// Exact HTTPS authority only. No path, userinfo, URI escapes, query or fragment.
// An explicit port remains explicit so scope matches CookieJar::origin exactly.
inline bool authority(const char *origin,char (&out)[264]) noexcept
{
    if(!origin || std::strncmp(origin,"https://",8)) return false;
    const char *s=origin+8;
    const auto len=strnlen(s,sizeof out+1);
    if(!len || len>=sizeof out) return false;
    std::size_t n=len;
    if(s[n-1]=='/') --n;
    if(!n || n>=sizeof out) return false;
    std::size_t colon=n;
    for(std::size_t i=0;i<n;++i) {
        const auto c=static_cast<unsigned char>(s[i]);
        if(c==':') {if(colon!=n) return false;colon=i;}
        else if(!alnum_ascii(c)&&c!='.'&&c!='-') return false;
    }
    if(!colon || colon>253) return false;
    std::size_t label=0;
    for(std::size_t i=0;i<colon;++i) {
        const char c=s[i];
        if(c=='.') {
            if(!label||s[i-1]=='-') return false;
            label=0;
        } else {
            if(!label&&c=='-') return false;
            if(++label>63) return false;
        }
    }
    if(!label||s[colon-1]=='-') return false;
    if(colon<n) {
        const auto digits=n-colon-1;
        if(!digits||digits>5||s[colon+1]=='0') return false;
        unsigned port=0;
        for(std::size_t i=colon+1;i<n;++i) {
            if(s[i]<'0'||s[i]>'9') return false;
            port=port*10+unsigned(s[i]-'0');
        }
        if(!port||port>65535) return false;
    }
    for(std::size_t i=0;i<n;++i) out[i]=s[i]>='A'&&s[i]<='Z'?char(s[i]-'A'+'a'):s[i];
    out[n]=0;
    return true;
}
inline bool name_char(unsigned char c) noexcept
{
    return alnum_ascii(c)||std::strchr("!#$%&'*+-.^_`|~",c)!=nullptr;
}
inline bool cookie_octet(unsigned char c) noexcept
{
    return c==0x21 || (c>=0x23&&c<=0x2b) || (c>=0x2d&&c<=0x3a) ||
           (c>=0x3c&&c<=0x5b) || (c>=0x5d&&c<=0x7e);
}
// Browser Cookie request-header pairs only. No Set-Cookie attributes, no
// untrusted file/JSON format, no multiline input. Root path is intentionally
// explicit because a request Cookie header contains no Path metadata.
inline CookieBridgeResult parse(const char *origin,const char *header,std::size_t length,
                                std::int64_t now,unsigned ttl,CookieJar &incoming) noexcept
{
    char host[264]{};
    if(!authority(origin,host)||!header||!length||length>max_header||!ttl||
       ttl>max_lifetime||now<=0||now>std::numeric_limits<std::int64_t>::max()-ttl)
        return CookieBridgeResult::invalid_input;
    for(std::size_t i=0;i<length;++i)
        if(static_cast<unsigned char>(header[i])<0x20||static_cast<unsigned char>(header[i])>0x7e)
            return CookieBridgeResult::invalid_input;
    std::size_t start=0;
    if(length>=7&&!strncasecmp(header,"Cookie:",7)) start=7;
    unsigned count=0;
    std::size_t canonical_length=0;
    while(start<length) {
        while(start<length&&header[start]==' ') ++start;
        std::size_t end=start;while(end<length&&header[end]!=';') ++end;
        const auto next=end<length?end+1:end;
        while(end>start&&header[end-1]==' ') --end;
        std::size_t eq=start;while(eq<end&&header[eq]!='=') ++eq;
        if(eq==start||eq==end||end-start>=sizeof incoming.entries[0].pair)
            return CookieBridgeResult::invalid_input;
        for(std::size_t i=start;i<eq;++i) if(!name_char(header[i])) return CookieBridgeResult::invalid_input;
        // Attributes indicate a Set-Cookie line, not a browser Cookie header.
        const auto name_len=eq-start;
        for(const char *attr:{"Path","Domain","Expires","Max-Age","Secure","HttpOnly","SameSite","Partitioned"})
            if(std::strlen(attr)==name_len&&!strncasecmp(header+start,attr,name_len)) return CookieBridgeResult::invalid_input;
        for(std::size_t i=eq+1;i<end;++i) if(!cookie_octet(header[i])) return CookieBridgeResult::invalid_input;
        for(unsigned i=0;i<count;++i)
            if(!std::strncmp(incoming.entries[i].pair,header+start,eq-start+1)) return CookieBridgeResult::invalid_input;
        if(count>=std::size(incoming.entries)) return CookieBridgeResult::capacity;
        canonical_length+=end-start+(count?2:0);
        // Existing header() uses a bounded 4096-byte serialized buffer.
        if(canonical_length>max_header-2) return CookieBridgeResult::capacity;
        auto &e=incoming.entries[count++];
        std::strcpy(e.authority,host);std::strcpy(e.path,"/");
        std::memcpy(e.pair,header+start,end-start);e.pair[end-start]=0;
        e.expires=now+ttl;
        // A trailing semicolon/empty pair is not an accepted browser header.
        if(next==length&&end<length&&header[length-1]==';') return CookieBridgeResult::invalid_input;
        start=next;
    }
    return count?CookieBridgeResult::ok:CookieBridgeResult::invalid_input;
}
inline void clear_authority(CookieJar &jar,const char *host) noexcept
{
    for(auto &e:jar.entries) if(e.expires&&!strcasecmp(e.authority,host)) wipe(&e,sizeof e);
}
inline CookieBridgeStatus status(const CookieJar &jar,const char *host,std::int64_t now) noexcept
{
    CookieBridgeStatus result{};
    for(const auto &e:jar.entries) if(e.expires>now&&!strcasecmp(e.authority,host)) {
        ++result.count;
        if(!result.earliest_expiry||e.expires<result.earliest_expiry)result.earliest_expiry=e.expires;
    }
    return result;
}
inline CookieBridgeResult replace(CookieJar &jar,const CookieJar &incoming,const char *host,std::int64_t now) noexcept
{
    SecretJar next;next.jar=jar;next.jar.prune(now);clear_authority(next.jar,host);
    for(const auto &e:incoming.entries) if(e.expires>now) {
        bool placed=false;
        for(auto &slot:next.jar.entries) if(!slot.expires) {slot=e;placed=true;break;}
        if(!placed)return CookieBridgeResult::capacity;
    }
    jar=next.jar;return CookieBridgeResult::ok;
}
// Descriptor-relative, no symlink traversal. The root fd was captured by
// prepare_file_access; the caller checks catalog identity before mutation.
inline int store_dir(int profile,const char *id,bool create,
                     const storage::DescriptorOps &ops=storage::descriptor_ops()) noexcept
{
    if(profile<0||!storage::valid_id(id)){errno=EINVAL;return -1;}
    if(create?!ops.writable():!ops.readable()){errno=ENOSYS;return -1;}
    // Resolve before any creation; ENOSYS/ENOTSUP must not make directories.
    auto open_dir=[&](int parent,const char *name) {
        int fd=ops.open_relative(parent,name,dir_flags);
        if(fd<0&&create&&errno==ENOENT) {
            if(ops.mkdir_relative(parent,name,0700)&&errno!=EEXIST)return -1;
            fd=ops.open_relative(parent,name,dir_flags);
        }
        return fd;
    };
    storage::Fd root(open_dir(profile,"plugins-v23"));
    if(root.value<0)return -1;
    char folder[80];std::snprintf(folder,sizeof folder,"%s.stores",id);
    return open_dir(root.value,folder);
}
inline CookieBridgeResult read_jar(int dir,CookieJar &jar,
                                   const storage::DescriptorOps &ops=storage::descriptor_ops()) noexcept
{
    if(!ops.readable())return CookieBridgeResult::unavailable;
    storage::Fd fd(ops.open_relative(dir,filename,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    if(fd.value<0)return errno==ENOENT?CookieBridgeResult::ok:
        storage::descriptor_unavailable(errno)?CookieBridgeResult::unavailable:CookieBridgeResult::storage_error;
    struct stat st{};
    if(fstat(fd.value,&st)||!S_ISREG(st.st_mode)||st.st_nlink!=1||
       st.st_size!=static_cast<off_t>(sizeof jar))return CookieBridgeResult::storage_error;
    auto *p=reinterpret_cast<unsigned char *>(&jar);std::size_t done=0;
    while(done<sizeof jar) {
        const auto n=::read(fd.value,p+done,sizeof jar-done);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return CookieBridgeResult::storage_error;
        done+=static_cast<std::size_t>(n);
    }
    unsigned char extra;
    if(::read(fd.value,&extra,1)!=0)return CookieBridgeResult::storage_error;
    // Refuse malformed active records rather than silently dropping another origin.
    for(const auto &e:jar.entries) if(e.expires>0) {
        if(e.authority[sizeof e.authority-1]||e.path[sizeof e.path-1]||e.pair[sizeof e.pair-1]||
           !*e.authority||e.path[0]!='/'||std::strpbrk(e.pair,";\r\n")||!std::strchr(e.pair,'='))
            return CookieBridgeResult::storage_error;
    }
    return CookieBridgeResult::ok;
}
inline CookieBridgeResult save_jar(int dir,const CookieJar &jar,
                                   const storage::DescriptorOps &ops=storage::descriptor_ops()) noexcept
{
    if(!ops.writable())return CookieBridgeResult::unavailable;
    // Refuse existing symlinks/hardlinks rather than replace any unverified object.
    struct stat st{};
    if(!ops.stat_relative(dir,filename,&st,AT_SYMLINK_NOFOLLOW)) {
        if(!S_ISREG(st.st_mode)||st.st_nlink!=1)return CookieBridgeResult::storage_error;
    } else if(errno!=ENOENT)return storage::descriptor_unavailable(errno)?CookieBridgeResult::unavailable:CookieBridgeResult::storage_error;
    static std::atomic<unsigned> serial{0};
    char tmp[80];std::snprintf(tmp,sizeof tmp,".httpcookies.bridge.%ld.%u",static_cast<long>(getpid()),++serial);
    const int fd=ops.open_relative(dir,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return storage::descriptor_unavailable(errno)?CookieBridgeResult::unavailable:CookieBridgeResult::storage_error;
    const auto *p=reinterpret_cast<const unsigned char *>(&jar);std::size_t done=0;
    while(done<sizeof jar) {
        const auto n=::write(fd,p+done,sizeof jar-done);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        done+=static_cast<std::size_t>(n);
    }
    bool ok=done==sizeof jar&&!fsync(fd);
    if(::close(fd))ok=false;
    if(ok) {
        if(!ops.rename_relative(dir,tmp,dir,filename))return CookieBridgeResult::ok;
        const int error=errno;
        if(!ops.unlink_relative(dir,tmp,0)&&storage::descriptor_unavailable(error))
            return CookieBridgeResult::unavailable;
        return CookieBridgeResult::storage_error;
    }
    ops.unlink_relative(dir,tmp,0);
    return CookieBridgeResult::storage_error;
}
inline CookieBridgeResult import_session(int profile,const char *id,const char *origin,const char *header,
                                         std::size_t length,std::int64_t now,unsigned ttl,CookieBridgeStatus &result,
                                         const storage::DescriptorOps &ops=storage::descriptor_ops()) noexcept
{
    result={};
    if(!ops.writable())return CookieBridgeResult::unavailable;
    SecretJar incoming;
    const auto parsed=parse(origin,header,length,now,ttl,incoming.jar);
    if(parsed!=CookieBridgeResult::ok)return parsed;
    char host[264]{};if(!authority(origin,host)||!storage::valid_id(id))return CookieBridgeResult::invalid_input;
    const std::lock_guard<JarLock> lock(lock_for(id));
    storage::Fd dir(store_dir(profile,id,true,ops));
    if(dir.value<0)return storage::descriptor_unavailable(errno)?CookieBridgeResult::unavailable:CookieBridgeResult::storage_error;
    SecretJar existing;
    auto rc=read_jar(dir.value,existing.jar,ops);if(rc!=CookieBridgeResult::ok)return rc;
    rc=replace(existing.jar,incoming.jar,host,now);if(rc!=CookieBridgeResult::ok)return rc;
    rc=save_jar(dir.value,existing.jar,ops);
    if(rc==CookieBridgeResult::ok)result=status(existing.jar,host,now);
    return rc;
}
inline CookieBridgeResult inspect_session(int profile,const char *id,const char *origin,std::int64_t now,
                                          bool clear,CookieBridgeStatus &result,
                                          const storage::DescriptorOps &ops=storage::descriptor_ops()) noexcept
{
    result={};
    if(clear?!ops.writable():!ops.readable())return CookieBridgeResult::unavailable;
    char host[264]{};
    if(!authority(origin,host)||!storage::valid_id(id)||now<=0)return CookieBridgeResult::invalid_input;
    const std::lock_guard<JarLock> lock(lock_for(id));
    storage::Fd dir(store_dir(profile,id,false,ops));
    if(dir.value<0)return errno==ENOENT?CookieBridgeResult::ok:
        storage::descriptor_unavailable(errno)?CookieBridgeResult::unavailable:CookieBridgeResult::storage_error;
    SecretJar existing;
    auto rc=read_jar(dir.value,existing.jar,ops);if(rc!=CookieBridgeResult::ok)return rc;
    existing.jar.prune(now);
    result=status(existing.jar,host,now);
    if(clear&&result.count) {
        clear_authority(existing.jar,host);
        rc=save_jar(dir.value,existing.jar,ops);
        result={};
    }
    return rc;
}
} // namespace cookie_bridge
} // namespace movian::plugins
