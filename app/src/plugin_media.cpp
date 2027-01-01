// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugin_media.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <new>
#include <strings.h>

namespace movian::plugins {
MediaSource media_source(const char *uri) noexcept
{
    if (!uri || !*uri || std::strlen(uri)>1023) return {};
    bool hls=false;
    const char *url=uri;
    if (!std::strncmp(url,"hls:",4)) { hls=true; url+=4; }
    else if (!std::strncmp(url,"hlsv:",5)) { hls=true; url+=5; }
    const bool https=!std::strncmp(url,"https://",8);
    if (!https && std::strncmp(url,"http://",7)) return {};
    const char *authority=url+(https?8:7);
    const auto len=std::strcspn(authority,"/?#");
    if (!len || std::memchr(authority,'@',len)) return {};
    for (const unsigned char *p=reinterpret_cast<const unsigned char *>(url);*p;++p)
        if (*p<=32 || *p>=127 || *p=='\\' || *p=='#') return {};
    const char *question=std::strchr(url,'?');
    const char *end=question?question:url+std::strlen(url);
    if (end-url>=5 && !strncasecmp(end-5,".m3u8",5)) hls=true;
    return {hls ? (https?MediaKind::https_hls:MediaKind::http_hls) :
                  (https?MediaKind::https_file:MediaKind::http_file),url};
}

bool RangeMedia::open(const char *url) noexcept
{
    close();
    const auto source=media_source(url);
    if (!request_ || (source.kind!=MediaKind::https_file && source.kind!=MediaKind::http_file)) return false;
    std::snprintf(url_,sizeof url_,"%s",source.url);
    unsigned char first=0;
    const Header headers[]{{"Range","bytes=0-0"},{"Accept-Encoding","identity"}};
    for (int attempt=0;attempt<3;++attempt) {
        HttpResponse result{};
        const int rc=request_(url_,false,headers,2,nullptr,0,reinterpret_cast<char *>(&first),1,result);
        if (!rc && result.status==206 && result.length==1) {
            total_=range_total(result.headers,0,0);
            if (total_>0) {
                cache_.reset(new(std::nothrow) unsigned char[cache_bytes]);
                if (cache_) return true;
            }
            break;
        }
        // Only same-origin relative redirects, bounded depth. Never retry
        // arbitrary responses or follow a redirect with credentials.
        if (!torrent_redirect(url_,sizeof url_,result)) break;
    }
    close(); return false;
}

int RangeMedia::read(std::int64_t total,std::int64_t offset,unsigned char *out,int size) noexcept
{
    if (!cache_ || total<=0 || total!=total_ || offset<0 || offset>total_ || !out || size<=0) return -EINVAL;
    if (offset==total_) return 0;
    if (offset<start_ || offset-start_>=cached_) {
        cached_=0;
        start_=offset;
        const int count=static_cast<int>(std::min<std::int64_t>(cache_bytes,total_-offset));
        char range[80];
        std::snprintf(range,sizeof range,"bytes=%lld-%lld",static_cast<long long>(offset),static_cast<long long>(offset+count-1));
        const Header headers[]{{"Range",range},{"Accept-Encoding","identity"}};
        HttpResponse result{};
        const int rc=request_(url_,false,headers,2,nullptr,0,reinterpret_cast<char *>(cache_.get()),count,result);
        if (rc || result.status!=206 || result.length!=static_cast<std::size_t>(count) ||
            range_total(result.headers,offset,offset+count-1)!=total_) return -EIO;
        cached_=count;
    }
    const int position=static_cast<int>(offset-start_);
    const int n=std::min(size,cached_-position);
    std::memcpy(out,cache_.get()+position,static_cast<std::size_t>(n));
    return n;
}
void RangeMedia::close() noexcept
{
    cached_=0; total_=0; start_=0; cache_.reset();
    std::memset(url_,0,sizeof url_);
}
}
