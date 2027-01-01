// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paths.hpp"
#include "fs.hpp"
#include <cstring>

namespace movian::media_paths {
// User-facing roots already intended for local media. Never enumerate general
// /data, /user, /mnt/sandbox, system partitions, other title saves or app0.
inline constexpr char title_media[]=MOVIAN_DOWNLOAD0 "/user-media";
inline constexpr char library_media[]=MOVIAN_DATA_DIR "/user-media";
struct Root { const char *path; const char *label; };
inline constexpr Root roots[]{
    {MOVIAN_DATA_DIR,"Movian library"},
    {title_media,"Title media folder"},
#ifdef MOVIAN_HOST_PREVIEW
    {"usb0","USB 0"},{"usb1","USB 1"},
#else
    {"/mnt/usb0","USB 0"},{"/mnt/usb1","USB 1"},{"/mnt/usb2","USB 2"},{"/mnt/usb3","USB 3"},
    {"/mnt/usb4","USB 4"},{"/mnt/usb5","USB 5"},{"/mnt/usb6","USB 6"},{"/mnt/usb7","USB 7"},
    {"/mnt/ext0","External 0"},{"/mnt/ext1","External 1"},
#endif
};
inline const Root *root_for(const char *path) noexcept {
    if(!path||!*path||strnlen(path,fs::max_path+1)>fs::max_path)return nullptr;
    for(const auto &root:roots) {
        const auto n=std::strlen(root.path);
        if(!std::strncmp(root.path,path,n)&&(path[n]=='/'||!path[n]))return &root;
    }
    return nullptr;
}
inline bool allowed(const char *path) noexcept {
    const auto *root=root_for(path);
    if(!root)return false;
    const char *p=path+std::strlen(root->path);
    while(*p) {
        if(*p++!='/')return false;
        const char *start=p;
        while(*p&&*p!='/') {
            const auto c=static_cast<unsigned char>(*p++);
            if(c<32||c==127||c=='\\'||c==':'||c=='\t')return false;
        }
        // Reject hidden components, dot/dotdot, empty and oversized names.
        if(p==start||*start=='.'||p-start>255)return false;
    }
    return true;
}
inline bool normalize(const char *input,char (&out)[fs::max_path+1]) noexcept {
    out[0]=0;
    if(!input)return false;
    auto n=strnlen(input,sizeof out);
    if(!n||n>=sizeof out)return false;
    // One trailing separator allowed on input; canonical stored paths omit it.
    if(input[n-1]=='/')--n;
    if(!n)return false;
    std::memcpy(out,input,n);out[n]=0;
    if(!allowed(out)){out[0]=0;return false;}
    return true;
}
} // namespace movian::media_paths
