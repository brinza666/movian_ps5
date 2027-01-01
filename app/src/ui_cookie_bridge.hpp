// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "plugin_cookie_bridge.hpp"
#include "keyboard.hpp"
#include <cstring>

namespace movian::ui::cookie_bridge_ui
{
inline constexpr unsigned lifetimes[]{3600,86400,7*86400};
inline constexpr const char *lifetime_labels[]{"1 hour","24 hours","7 days"};
enum class Input { none, origin, pair, chunk };
enum class Action { status, import, clear };
struct Draft
{
    plugins::Plugin plugin{};
    char origin[272]{};
    char header[plugins::cookie_bridge::max_header+1]{};
    std::size_t length=0;
    int lifetime=1;
    int selection=0;
    Input input=Input::none;
    bool confirming=false;
    bool temporary=false;
    Action action=Action::status;
    plugins::CookieBridgeStatus status{};
    bool status_known=false;
    void erase() noexcept
    {
        plugins::cookie_bridge::wipe(header,sizeof header);
        length=0;
    }
    void reset() noexcept
    {
        erase();plugin={};origin[0]=0;lifetime=1;selection=0;
        input=Input::none;confirming=false;temporary=false;action=Action::status;status={};status_known=false;
    }
    bool stage(const char *text,bool pair) noexcept
    {
        // IME at its hard limit might be silently truncated. Require chunks
        // shorter than that limit, and never echo the staged text.
        if(!text)return false;
        const auto n=strnlen(text,keyboard::max_length+1);
        if(!n || n>=static_cast<std::size_t>(keyboard::max_length)) return false;
        for(std::size_t i=0;i<n;++i)
            if(static_cast<unsigned char>(text[i])<0x20||static_cast<unsigned char>(text[i])>0x7e)
                return false;
        if(pair && std::strchr(text,';'))return false;
        const std::size_t separator=pair&&length?2:0;
        if(length+separator+n>plugins::cookie_bridge::max_header)return false;
        if(separator){header[length++]=';';header[length++]=' ';}
        std::memcpy(header+length,text,n);length+=n;header[length]=0;return true;
    }
    bool set_origin(const char *text) noexcept
    {
        if(!text||strnlen(text,keyboard::max_length+1)>=static_cast<std::size_t>(keyboard::max_length))
            return false;
        char authority[264]{};
        if(!plugins::cookie_bridge::authority(text,authority))return false;
        std::snprintf(origin,sizeof origin,"https://%s",authority);
        erase();status_known=false;status={};return true;
    }
};
} // namespace movian::ui::cookie_bridge_ui
