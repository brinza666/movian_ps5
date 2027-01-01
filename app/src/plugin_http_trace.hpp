// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstring>
#include <string_view>
namespace movian::plugins::http_trace {
struct Session { const char *source="none"; bool pair=false; };
// Exact cookie names only. Values are never returned or logged.
inline bool has_name(std::string_view header,std::string_view name) noexcept {
    while(!header.empty()) {
        const auto sep=header.find(';');auto part=header.substr(0,sep);
        while(!part.empty()&&(part.front()==' '||part.front()=='\t'))part.remove_prefix(1);
        const auto eq=part.find('=');
        if(eq!=std::string_view::npos&&part.substr(0,eq)==name&&eq+1<part.size())return true;
        if(sep==std::string_view::npos)break;
        header.remove_prefix(sep+1);
    }return false;
}
inline bool auth_pair(const char *header) noexcept {return header&&has_name(header,"uid")&&has_name(header,"pass");}
struct Markers {bool login=false, browse=false, details=false, logout=false, video=false, iframe=false, playerjs=false, challenge=false;};
inline Markers markers(const char *body,std::size_t n) noexcept {
    if(!body||!n)return {};
    const std::string_view v(body,n);
    const auto contains=[&](std::string_view s){return v.find(s)!=std::string_view::npos;};
    return {contains("takelogin.php")&&contains("password"),contains("t_peer w100p")&&contains("class=\"nam\""),contains("details.php"),contains("logout.php"),contains("<video")||contains("<source"),contains("<iframe"),contains("Playerjs"),contains("cf-chl-")||contains("challenge-platform")};
}
}
