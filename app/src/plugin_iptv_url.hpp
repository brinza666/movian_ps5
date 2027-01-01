// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstring>
namespace movian::plugins::iptv_url {
inline constexpr char key[]="iptv_url";
inline constexpr std::size_t max_playlist_url=119;
// No credentials, query tokens, fragments, escapes or custom schemes.
// Match the same narrow parser in the bundled My IPTV menu. User chooses a
// direct credential-free URL; no automatic provider/account discovery.
inline bool allowed(const char *url,std::size_t limit=max_playlist_url) noexcept {
    if(!url)return false;
    const auto length=strnlen(url,limit+1);
    if(!length||length>limit)return false;
    const auto scheme=!std::strncmp(url,"https://",8)?8u:!std::strncmp(url,"http://",7)?7u:0u;
    if(!scheme)return false;
    const char *host=url+scheme;
    const char *path=std::strchr(host,'/');
    const char *end=path?path:url+length;
    const char *colon=nullptr;
    unsigned label=0;
    for(const char *p=host;p<end;++p) {
        const auto c=static_cast<unsigned char>(*p);
        if(c==':'){colon=p;break;}
        if(c=='.'){if(!label||p[-1]=='-')return false;label=0;continue;}
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-')||
           (!label&&c=='-')||++label>63)return false;
    }
    const auto *host_end=colon?colon:end;
    if(!label||host_end[-1]=='-'||host_end-host>253)return false;
    if(colon) {
        unsigned port=0,digits=0;
        for(const char *p=colon+1;p<end;++p) {
            if(*p<'0'||*p>'9'||++digits>5)return false;
            port=port*10+unsigned(*p-'0');
        }
        if(!port||port>65535||colon[1]=='0')return false;
    }
    if(!path)return true;
    const char *p=path;
    while(*p) {
        if(*p++!='/')return false;
        const char *start=p;
        while(*p&&*p!='/') {
            const unsigned char c=*p++;
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~'))return false;
        }
        const auto n=p-start;
        if(!n&&*p)return false;
        if((n==1&&start[0]=='.')||(n==2&&start[0]=='.'&&start[1]=='.'))return false;
    }
    return true;
}
}
