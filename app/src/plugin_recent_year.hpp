// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>

namespace movian::plugins::recent_year {
constexpr bool leap(int year) noexcept {
    return year%4==0&&(year%100!=0||year%400==0);
}
// Convert the ordinary title time(nullptr) epoch with bounded integer UTC
// arithmetic; avoid Duktape's local-time Date path, gettimeofday, gmtime_s,
// localtime_s and mktime. Invalid clock disables the rewrite.
constexpr int hint(std::int64_t seconds) noexcept {
    if(seconds<1577836800LL||seconds>=4133980800LL)return 0; // 2020 .. 2100 UTC
    auto days=seconds/86400;
    for(int year=1970;year<=2100;++year) {
        const int length=leap(year)?366:365;
        if(days<length) {
            // Previous year's releases dominate the first seven days.
            const int adjusted=year-(days<7?1:0);
            return adjusted>=2020?adjusted:0;
        }
        days-=length;
    }
    return 0;
}
inline bool route(const char *id,const char *url) noexcept {
    return id&&url&&!std::strcmp(id,"KinoZal.TV")&&
        (!std::strcmp(url,"KinoZal.TV:nfilms:")||!std::strcmp(url,"KinoZal.TV:films:")||
         !std::strcmp(url,"KinoZal.TV:serials:"));
}
inline bool version(const char *v) noexcept {
    return v&&(!std::strcmp(v,"0.1.3.10")||!std::strcmp(v,"0.1.7"));
}
}
