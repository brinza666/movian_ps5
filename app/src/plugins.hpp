// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image.hpp"
#include <cstddef>
#include <cstdint>

namespace movian::plugins
{
void prepare_file_access() noexcept;
constexpr int max_items = 16;
constexpr int max_installed = 16;

struct Plugin
{
    char id[64];
    char title[96];
    char synopsis[160];
    char version[24];
    char archive[384];
    char icon[512];
    char author[128];
};

struct Item
{
    char title[96];
    char url[1024];
    char type[16];
    char detail[160];
    char icon[512];
    char id[64];
    char version[24];
    char author[128];
};

struct Page
{
    char title[96];
    char notice[1536];
    Item items[max_items];
    int count;
};

enum class Category { tv, video, music, subtitles, keyboards, regional_tv, other, all };
inline constexpr const char *category_names[] = {
    "Online TV", "Video streaming", "Music streaming", "Subtitles",
    "On Screen Keyboards", "TV Video (RU)", "Uncategorized", "All plugins"
};

int catalog(Plugin (&entries)[max_installed]) noexcept;
bool inspect_package(const char *path, Plugin &plugin) noexcept;
bool install(const char *path, char *error, int capacity) noexcept;
bool removable(const Plugin &plugin) noexcept;
// Metadata only: a validated title seed can be shadowed by a user-installed
// package with the same ID. Never expose the archive path to callers.
bool included_version(const char *id, char *out, int capacity) noexcept;
bool uninstall(const Plugin &plugin, char *error, int capacity) noexcept;
bool open(const Plugin &plugin, const char *url, Page &page, char *error, int capacity) noexcept;
bool fetch_torrent(const Plugin &plugin, const char *url) noexcept;
bool torrent_path(const Plugin &plugin, char *path, std::size_t capacity) noexcept;
bool set_option(const Plugin &plugin, const char *assignment) noexcept;
bool repository(const char *url, unsigned offset, Page &page, char *error, int capacity,
                bool refresh = false, Category category = Category::all) noexcept;
bool install_remote(const char *url, char *error, int capacity) noexcept;
bool artwork(const Plugin &plugin, const char *url, image::Image &out) noexcept;
// Local native Cookie Bridge. Worker-only functions: verify selected catalog
// identity, exact HTTPS authority, and use the same private session jar as HTTP.
// No values are returned; this interface is not exported to JS or STPP.
enum class CookieBridgeResult { ok, invalid_input, unavailable, storage_error, capacity };
struct CookieBridgeStatus {
    unsigned count=0; std::int64_t earliest_expiry=0;
    bool temporary_active=false; std::int64_t temporary_expires=0;
};
CookieBridgeResult cookie_bridge_import(const Plugin &plugin,const char *origin,const char *header,
                                        std::size_t length,unsigned ttl_seconds,CookieBridgeStatus &status) noexcept;
CookieBridgeResult cookie_bridge_status(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept;
CookieBridgeResult cookie_bridge_clear(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept;
// Explicit local-only temporary mode: does not read or modify disk sessions.
CookieBridgeResult temporary_cookie_bridge_import(const Plugin &plugin,const char *origin,const char *header,
    std::size_t length,unsigned ttl_seconds,CookieBridgeStatus &status) noexcept;
CookieBridgeResult temporary_cookie_bridge_status(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept;
CookieBridgeResult temporary_cookie_bridge_clear(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept;
void temporary_cookie_bridge_tick() noexcept;
void temporary_cookie_bridge_clear_all() noexcept;
bool kinozal_login_origin(char (&origin)[264]) noexcept;
bool kinozal_login(const char *origin, const char *username, const char *password,
                   char *error, int capacity) noexcept;
// Re-POSTs the stored keyring login when the plugin's session cookies for
// url are missing or expired. Returns true when restored or a matching temporary
// session shadows the request; not proof of provider authentication.
bool kinozal_restore_session(const char *url) noexcept;
} // namespace movian::plugins
