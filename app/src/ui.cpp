/*
 * Movian for PS5 — DualSense shell with a Phase 1 Videos file browser.
 *
 * Honest about what this build does: DualSense navigation, four Movian
 * places, a real directory listing of /download0, /data/movian, and USB,
 * MPEG-1, FFmpeg playback and Videodec2. The Plugins tab hosts bundled
 * JavaScript services.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "ui.hpp"

#include "audio.hpp"
#include "build_info.hpp"
#include "diagnostics.hpp"
#include "avdec.hpp"
#include "fs.hpp"
#include "media_paths.hpp"
#include "network.hpp"
#include "network_discovery.hpp"
#include "network_runtime.hpp"
#include <cerrno>
#include "hwdec.h"
#include "input_file.hpp"
#include "keyboard.hpp"
#include "pad.hpp"
#include "paths.hpp"
#include "player.hpp"
#include "plugins.hpp"
#include "plugin_http.hpp"
#include "settings.hpp"
#include "settings_menu.hpp"
#include "ui_reference_home.hpp"
#include "ui_reference_settings.hpp"
#include "ui_reference_browser.hpp"
#include "ui_reference_dialog.hpp"
#include "ui_cookie_bridge.hpp"
#include "torrent.hpp"
#include "stpp.hpp"
#include "title_access.hpp"
#include <utility>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <cstdint>
#include <iterator>
#include <span>
#include <stdio.h>
#include <cstdio>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>

namespace movian::ui
{
namespace
{
using screen::Color;

enum class Place
{
    home,
    videos,
    bittorrent,
    plugins,
};
constexpr int place_count = 4;

const char *const place_name[place_count] = {"Home", "Videos", "BitTorrent", "Plugins"};
const char *const place_blurb[place_count] = {
    "Sources, continue watching, and settings.",
    "Local files, USB, and network folders.",
    "Open .torrent files and download from a direct peer.",
    "Installed JavaScript services.",
};

Place g_place = Place::home;
enum class HomeAction { plugins, network, settings, library, title_data, usb, resume, bookmarks, media_folders };

struct HomeTile
{
    HomeAction action;
    const char *title;
    const char *detail;
};

constexpr HomeTile home_tiles[] = {
    {HomeAction::plugins, "Plugins", "Installed services and repository"},
    {HomeAction::network, "Local network", "Shares and media servers"},
    {HomeAction::settings, "Settings", "Playback and preferences"},
    {HomeAction::library, "Movian library", "Browse files in /data/movian"},
    {HomeAction::title_data, "Title data", "Files in the Movian title"},
    {HomeAction::usb, "USB", "Browse the first USB device"},
    {HomeAction::resume, "Continue watching", ""},
    {HomeAction::bookmarks, "Bookmarks", "Saved videos and folders"},
    {HomeAction::media_folders,"Media folders","Accessible local media and a saved folder"},
};
constexpr int home_columns = 5;
constexpr int last_home_tile = static_cast<int>(std::size(home_tiles)) - 1;
int g_home_tile = 0;
bool g_home_search_focused = false;
bool g_home_keyboard = false;
bool g_media_folder_keyboard=false;
char g_home_query[keyboard::max_length * 4 + 1]{};
std::uint64_t g_started_ms = 0;
char g_status[96] = "shell ready";
int g_log_ok = 0;

constexpr const char *kTitleId = "PPSA99456";
constexpr const char *kBookmarksUri = "bookmarks:";
constexpr const char *kSearchUri = "movian:local-search";
constexpr const char *kMediaFoldersUri="movian:media-folders";
constexpr const char *kMediaAddUri="movian:media-folder-add";
constexpr const char *kMediaClearUri="movian:media-folder-clear";

// ---- Videos browser --------------------------------------------------------
constexpr int max_entries = 80;
constexpr int max_depth = 8;
constexpr int row_h = 76;
constexpr int list_x = 72;
constexpr int list_y = 280;
constexpr int list_w = 1776;
constexpr int list_h = 680;
constexpr int rows_in_view = list_h / row_h;
constexpr int library_columns = 5;
constexpr int library_grid_rows = 4;
constexpr int library_grid_page = library_columns * library_grid_rows;

#ifdef MOVIAN_HOST_PREVIEW
constexpr const char *kUsb0 = "usb0";
#else
constexpr const char *kUsb0 = "/mnt/usb0";
#endif

struct BrowseLevel
{
    char path[fs::max_path + 1];
    char title[48];
    int selected;
    int first;
    char focused_path[fs::max_path + 1];
    bool media_only=false;
};

enum class RowKind : unsigned char
{
    folder,
    file,
    message,
};

struct Row
{
    char title[96];
    char detail[96];
    char path[fs::max_path + 1];
    RowKind kind;
    bool openable;
    long long size;
    long long mtime;
};

BrowseLevel g_stack[max_depth];
int g_depth = 0;
Row g_rows[max_entries];
int g_row_count = 0;
int g_truncated = 0;
float g_scroll = 0;
bool g_videos_dirty = true;
char g_selected_note[160] = "";

enum class Overlay
{
    none,
    settings,
    setting_detail,
    resume_prompt,
    sidebar,
    plugin_details,
    cookie_bridge,
    browser_choice,
    menu_info,
    home_network,
    service_discovery,
    network_login,
    torrent_settings,
    item,
};

Overlay g_overlay = Overlay::none;
int g_settings_category = 0;
int g_settings_row = 0;
int g_setting_choice = 0;
const settings_menu::Row *g_settings_subpage = nullptr;
int g_settings_parent_row = 0;
bool g_settings_keyboard = false;
int g_network_keyboard = -1, g_network_slot = 0, g_network_row = 0;
int g_settings_text_action = -1;
network::Connection g_login_draft{};
int g_login_row=0;
char g_login_path[fs::max_path+1]{};
void open_network_login(const char *path) noexcept {
    if(!network::is_path(path) || path[6]<'0' || path[6]>='0'+network::max_connections) return;
    g_network_slot=path[6]-'0';
    g_login_draft=network::config().connections[g_network_slot];
    std::snprintf(g_login_path,sizeof g_login_path,"%s",path);
    g_login_row=0; g_overlay=Overlay::network_login;
}
char g_resume_path[fs::max_path + 1]{};
char g_resume_title[96]{};
int g_resume_choice = 0;
Overlay g_resume_parent = Overlay::none;
bool g_settings_in_category = false;
int g_torrent_settings_row = 0;
int g_item_row = 0;
int g_sidebar_row = 0;
bool g_settings_from_sidebar = false;
Overlay g_menu_parent = Overlay::none;
const char *g_menu_info_title = "";
constexpr int menu_info_lines = 8;
char g_menu_lines[menu_info_lines][192]{};

enum class MenuAction
{
    stop, previous, rewind, pause, forward, next, queue, repeat, shuffle,
    page_layout, include_library, sort_on, folders_first, supported_only, metadata_mode,
    seen_all, unseen_all, erase_playback, bookmark, paste, reload,
    volume, media, system, log, sleep, home, settings, screensaver, suspend, exit,
    start, resume, play_list, clipboard, copy, remove, unseen, seen, cast, open, file_info, path,
    plugin_open, plugin_settings, plugin_install, plugin_update, plugin_remove, plugin_changelog
};

struct MenuEntry
{
    MenuAction id;
    const char *label;
};

// The installed WSL sidebar defines transport first, then page and global actions.
constexpr MenuEntry sidebar_entries[] = {
    {MenuAction::stop, "Stop"}, {MenuAction::previous, "Previous"}, {MenuAction::rewind, "Rewind"},
    {MenuAction::pause, "Play / Pause"}, {MenuAction::forward, "Fast forward"}, {MenuAction::next, "Next"},
    {MenuAction::queue, "Play queue"}, {MenuAction::repeat, "Repeat"}, {MenuAction::shuffle, "Shuffle"},
    {MenuAction::page_layout, "Page layout"}, {MenuAction::include_library, "Include in library"},
    {MenuAction::sort_on, "Sort on"}, {MenuAction::folders_first, "Sort folders first"},
    {MenuAction::supported_only, "Show only supported files"}, {MenuAction::metadata_mode, "Metadata mode"},
    {MenuAction::seen_all, "Mark all as seen"}, {MenuAction::unseen_all, "Mark all as unseen"},
    {MenuAction::erase_playback, "Erase all playback info"},
    {MenuAction::bookmark, "Bookmark page"}, {MenuAction::paste, "Paste"}, {MenuAction::reload, "Reload page"},
    {MenuAction::volume, "Master volume"}, {MenuAction::media, "Media info"},
    {MenuAction::system, "System info"}, {MenuAction::log, "View log"},
    {MenuAction::sleep, "Activate sleep timer"},
    {MenuAction::home, "Home"}, {MenuAction::settings, "Settings"},
    {MenuAction::screensaver, "Screensaver"}, {MenuAction::suspend, "Suspend"}, {MenuAction::exit, "Exit"},
};
MenuEntry g_sidebar_visible[std::size(sidebar_entries)]{};
int g_sidebar_count = 0;
int g_browser_choice = 0;
constexpr MenuEntry video_item_entries[] = {
    {MenuAction::start, "Play from beginning"}, {MenuAction::resume, "Continue playback"},
    {MenuAction::play_list, "Play until end of list"}, {MenuAction::copy, "Copy to location"},
    {MenuAction::remove, "Delete"}, {MenuAction::unseen, "Mark as unseen"}, {MenuAction::seen, "Mark as seen"},
    {MenuAction::cast, "Video cast"}, {MenuAction::bookmark, "Bookmark"},
    {MenuAction::file_info, "File info"}, {MenuAction::path, "Show path"},
};
constexpr MenuEntry item_entries[] = {
    {MenuAction::queue, "Queue"}, {MenuAction::bookmark, "Bookmark"}, {MenuAction::clipboard, "Copy to clipboard"},
    {MenuAction::copy, "Copy to location"}, {MenuAction::remove, "Delete"}, {MenuAction::open, "Open"},
    {MenuAction::file_info, "File info"}, {MenuAction::path, "Show path"},
};
char g_item_path[fs::max_path + 1] = "";
char g_item_title[96] = "";
bool g_item_folder = false;
bool g_item_file = false;

constexpr int torrent_setting_count = 8;

char g_queue[max_entries][fs::max_path + 1];
char g_queue_title[max_entries][96];
int g_queue_n = 0;
int g_queue_i = 0;
bool g_auto_advanced = false;

plugins::Plugin g_installed_plugins[plugins::max_installed]{};
int g_installed_count = 0;
plugins::Plugin g_removed_plugins[plugins::max_installed]{};
int g_removed_count = 0;
int g_plugin_catalog_selection = 0;
int g_active_plugin = 0;
bool g_plugin_import = false;
fs::Entry g_plugin_zips[max_entries];
int g_plugin_zip_count = 0;
int g_plugin_zip_selection = 0;
struct ZipLevel { char path[fs::max_path + 1]; int selection; };
ZipLevel g_zip_stack[max_depth]{};
int g_zip_depth = 0;
bool g_repo_categories = false;
int g_repo_category = 0;
constexpr int repo_columns = 5;
constexpr int plugin_page_limit = 8;
enum class PluginDetail { installed, repository, local };
PluginDetail g_plugin_detail{};
plugins::Plugin g_detail_plugin{};
plugins::Item g_detail_item{};
int g_plugin_detail_row = 0;
constexpr MenuEntry installed_actions[] = {
    {MenuAction::plugin_remove, "Uninstall"},
};
constexpr MenuEntry package_actions[] = {
    {MenuAction::plugin_install, "Install"},
};
const plugins::Plugin *installed_by_id(const char *id) noexcept;
const plugins::Plugin *detail_installed() noexcept {
    return installed_by_id(g_plugin_detail==PluginDetail::repository ? g_detail_item.id : g_detail_plugin.id);
}
std::span<const MenuEntry> plugin_detail_actions() noexcept
{
    if (g_plugin_detail == PluginDetail::local) return package_actions;
    if (const auto *plugin=detail_installed())
        return plugins::removable(*plugin) ? std::span<const MenuEntry>(installed_actions) : std::span<const MenuEntry>{};
    return package_actions;
}
bool open_zip_details(const char *path) noexcept;
bool begin_file_inspection(const char *path, bool zip) noexcept;

plugins::Page g_plugin_pages[plugin_page_limit];
char g_plugin_page_urls[plugin_page_limit][1024]{};
int g_plugin_selection[plugin_page_limit]{};
bool g_plugin_page_repo[plugin_page_limit]{};
unsigned g_plugin_repo_offset[plugin_page_limit]{};
int g_plugin_depth = 0;
struct PluginJob
{
    enum class Action { page, torrent, repository, repository_refresh, install, install_local, catalog, login, remove };
    pthread_t thread{};
    std::atomic<bool> ready{false};
    bool busy = false;
    bool success = false;
    bool dismissed = false;
    Action action = Action::page;
    int target = 0;
    plugins::Plugin plugin{};
    char url[1024]{};
    unsigned offset = 0;
    plugins::Category category = plugins::Category::all;
    char username[256]{};
    char password[256]{};
    char error[160]{};
    plugins::Page page{};
    plugins::Plugin installed[plugins::max_installed]{};
    int installed_count = 0;
};
PluginJob g_plugin_job;
struct ArtworkJob
{
    pthread_t thread{};
    std::atomic<bool> ready{false};
    bool busy = false;
    char url[512]{};
    plugins::Plugin plugin{};
    image::Image result{};
};
ArtworkJob g_artwork_job;
image::Image g_plugin_artwork{};
char g_artwork_url[512]{};
char g_artwork_plugin[64]{};
std::uint64_t g_artwork_idle = 0;
char g_plugin_text_key[64]{};
char g_plugin_search_route[1024]{};
enum class LoginInput { none, username, password };
LoginInput g_login_input = LoginInput::none;
char g_login_origin[264]{};

cookie_bridge_ui::Draft g_bridge;
std::uint64_t g_bridge_last_input=0;
constexpr std::uint64_t bridge_idle_ms=5*60*1000;
struct BridgeJob
{
    pthread_t thread{};
    std::atomic<bool> ready{false};
    bool busy=false,temporary=false;
    cookie_bridge_ui::Action action=cookie_bridge_ui::Action::status;
    plugins::Plugin plugin{};
    char origin[272]{};
    char header[plugins::cookie_bridge::max_header+1]{};
    std::size_t length=0;
    unsigned ttl=0;
    plugins::CookieBridgeResult result=plugins::CookieBridgeResult::unavailable;
    plugins::CookieBridgeStatus status{};
};
BridgeJob g_bridge_job;

bool bridge_private() noexcept
{
    return g_overlay==Overlay::cookie_bridge || g_bridge.input!=cookie_bridge_ui::Input::none || g_bridge_job.busy;
}
const char *bridge_result_message(plugins::CookieBridgeResult result) noexcept
{
    using R=plugins::CookieBridgeResult;
    switch(result) {
    case R::ok:return "Cookie Bridge completed";
    case R::invalid_input:return "Invalid origin or Cookie header. No changes made.";
    case R::unavailable:return "Cookie Bridge unavailable for this runtime or plugin";
    case R::capacity:return "Cookie limit exceeded. No changes made.";
    default:return "Private session storage unavailable. No changes made.";
    }
}
void *bridge_worker(void *arg) noexcept
{
    auto &job=*static_cast<BridgeJob *>(arg);
    using A=cookie_bridge_ui::Action;
    if(job.temporary) {
        if(job.action==A::import)job.result=plugins::temporary_cookie_bridge_import(job.plugin,job.origin,job.header,job.length,job.ttl,job.status);
        else if(job.action==A::clear)job.result=plugins::temporary_cookie_bridge_clear(job.plugin,job.origin,job.status);
        else job.result=plugins::temporary_cookie_bridge_status(job.plugin,job.origin,job.status);
    } else if(job.action==A::import)
        job.result=plugins::cookie_bridge_import(job.plugin,job.origin,job.header,job.length,job.ttl,job.status);
    else if(job.action==A::clear)
        job.result=plugins::cookie_bridge_clear(job.plugin,job.origin,job.status);
    else job.result=plugins::cookie_bridge_status(job.plugin,job.origin,job.status);
    plugins::cookie_bridge::wipe(job.header,sizeof job.header);
    job.length=0;
    job.ready.store(true,std::memory_order_release);
    return nullptr;
}
bool begin_bridge_job(cookie_bridge_ui::Action action) noexcept
{
    if(!g_bridge.temporary&&!plugins::storage::descriptor_ops().writable()) {
        g_bridge.erase();g_bridge.confirming=false;g_bridge.status_known=false;
        screen::notify("Persistent Cookie Bridge storage unavailable");
        return false;
    }
    if(g_bridge_job.busy||g_plugin_job.busy||g_artwork_job.busy||!g_bridge.origin[0]) {
        g_bridge.erase();
        g_bridge.confirming=false;
        screen::notify("Wait for plugin activity and choose an HTTPS origin");
        return false;
    }
    auto &job=g_bridge_job;
    job.action=action;job.plugin=g_bridge.plugin;job.temporary=g_bridge.temporary;
    std::snprintf(job.origin,sizeof job.origin,"%s",g_bridge.origin);
    job.ttl=cookie_bridge_ui::lifetimes[g_bridge.lifetime];
    job.status={};job.length=0;job.ready.store(false);
    if(action==cookie_bridge_ui::Action::import) {
        job.length=g_bridge.length;
        std::memcpy(job.header,g_bridge.header,job.length);
    }
    g_bridge.erase();g_bridge.confirming=false;g_bridge.status_known=false;
    pthread_attr_t attr;
    const int initialized=pthread_attr_init(&attr);
    if(!initialized) {
        const int stack=pthread_attr_setstacksize(&attr,2*1024*1024);
        const int created=stack?stack:pthread_create(&job.thread,&attr,bridge_worker,&job);
        pthread_attr_destroy(&attr);
        job.busy=created==0;
        if(job.busy)return true;
    }
    job.busy=false;plugins::cookie_bridge::wipe(job.header,sizeof job.header);job.length=0;
    screen::notify("Cookie Bridge worker unavailable");return false;
}
bool finish_bridge_job() noexcept
{
    auto &job=g_bridge_job;
    if(!job.busy||!job.ready.load(std::memory_order_acquire))return false;
    pthread_join(job.thread,nullptr);job.busy=false;
    g_bridge.status_known=job.result==plugins::CookieBridgeResult::ok;
    g_bridge.status=g_bridge.status_known?job.status:plugins::CookieBridgeStatus{};
    g_bridge.erase();
    screen::notify(job.temporary&&job.result==plugins::CookieBridgeResult::ok?"Temporary session action completed":bridge_result_message(job.result));
    return true;
}
bool bridge_available() noexcept
{
    const auto *selected=detail_installed();
    return g_plugin_detail!=PluginDetail::local&&selected&&plugins::storage::valid_id(selected->id);
}
bool open_cookie_bridge() noexcept
{
    if(!bridge_available()||g_plugin_job.busy||g_artwork_job.busy||g_bridge_job.busy) return false;
    g_bridge.reset();g_bridge.plugin=*detail_installed();
    g_bridge.temporary=!plugins::storage::descriptor_ops().writable();
    g_bridge_last_input=screen::now_ms();
    g_overlay=Overlay::cookie_bridge;
    return true;
}
void bridge_input(cookie_bridge_ui::Input field) noexcept
{
    using I=cookie_bridge_ui::Input;
    if(field!=I::origin&&!g_bridge.origin[0]) {screen::notify("Set the exact HTTPS origin first");return;}
    const char *title=field==I::origin?"Exact HTTPS origin":field==I::pair?"Add cookie pair (masked)":"Append cookie chunk (masked)";
    const char *placeholder=field==I::origin?"https://example.com":"Enter fewer than 120 characters";
    if(keyboard::open(title,placeholder,"",keyboard::max_length,field!=I::origin))g_bridge.input=field;
    else {g_bridge.erase();screen::notify("Keyboard unavailable; staged cookies discarded");}
}
void handle_cookie_bridge(unsigned pressed) noexcept
{
    using A=cookie_bridge_ui::Action;
    using I=cookie_bridge_ui::Input;
    if(g_bridge_job.busy)return; // A confirmed atomic operation cannot be interrupted.
    if(g_bridge.confirming) {
        if(pressed&(pad::circle|pad::options|pad::left)) {
            g_bridge.confirming=false;g_bridge.erase();return;
        }
        if(pressed&pad::cross)begin_bridge_job(g_bridge.action);
        return;
    }
    if(pressed&(pad::circle|pad::options)) {
        g_bridge.reset();g_overlay=Overlay::plugin_details;return;
    }
    if(pressed&pad::up)g_bridge.selection=std::max(0,g_bridge.selection-1);
    else if(pressed&pad::down)g_bridge.selection=std::min(7,g_bridge.selection+1);
    else if(g_bridge.selection==1&&(pressed&(pad::left|pad::right|pad::cross))) {
        const int direction=pressed&pad::left?-1:1;
        g_bridge.lifetime=(g_bridge.lifetime+direction+3)%3;
    } else if(pressed&pad::cross) {
        switch(g_bridge.selection) {
        case 0:bridge_input(I::origin);break;
        case 2:bridge_input(I::pair);break;
        case 3:bridge_input(I::chunk);break;
        case 4:g_bridge.erase();break;
        case 5:begin_bridge_job(A::status);break;
        case 6: {
            plugins::cookie_bridge::SecretJar incoming;
            const auto checked=plugins::cookie_bridge::parse(g_bridge.origin,g_bridge.header,g_bridge.length,
                time(nullptr),cookie_bridge_ui::lifetimes[g_bridge.lifetime],incoming.jar);
            if(checked!=plugins::CookieBridgeResult::ok) {
                g_bridge.erase();screen::notify(bridge_result_message(checked));break;
            }
            g_bridge.action=A::import;g_bridge.confirming=true;break;
        }
        case 7:
            if(!g_bridge.origin[0]){screen::notify("Set the exact HTTPS origin first");break;}
            g_bridge.erase();g_bridge.action=A::clear;g_bridge.confirming=true;break;
        }
    }
}

void clear_login(PluginJob &job) noexcept
{
    volatile char *username = job.username;
    volatile char *password = job.password;
    for (std::size_t i = 0; i < sizeof job.username; ++i) username[i] = 0;
    for (std::size_t i = 0; i < sizeof job.password; ++i) password[i] = 0;
}
bool g_plugin_catalog_loaded = false;
fs::Entry g_torrent_sources[24];
int g_torrent_source_count = 0;
int g_torrent_selected = 0;
bool g_torrent_scanned = false;
char g_torrent_descriptor[384]{};
torrent::Metadata g_torrent_metadata{};
struct FileInspection {
    pthread_t thread{};
    std::atomic<bool> ready{false};
    bool busy = false, dismissed = false, zip = false, ok = false;
    char path[384]{};
    plugins::Plugin plugin{};
    torrent::Metadata metadata{};
} g_file_inspection;
struct TorrentJob
{
    pthread_t thread{};
    std::atomic<bool> ready{false}, cancel{false};
    std::atomic<unsigned> progress{0};
    torrent::VerifiedFile stream;
    torrent::CacheStorage storage = torrent::CacheStorage::ram;
    torrent::TransferOptions options{};
    bool busy = false;
    bool ok = false;
    bool playback_attempted = false;
    bool playback_started = false;
    char descriptor[384]{}, peer[96]{}, path[384]{}, error[128]{};
} g_torrent_job;
bool g_torrent_peer_input = false;

void append_log(const char *line) noexcept
{
    static FILE *held = nullptr;
    if (!held)
        held = fopen(MOVIAN_LOG_PATH, "a");
    if (!held)
        return;
    const time_t now = time(nullptr);
    fprintf(held, "%lld %s\n", static_cast<long long>(now), line);
    fflush(held);
    g_log_ok = 1;
}

void copy_text(char *dst, std::size_t cap, const char *src) noexcept
{
    if (!dst || cap == 0)
        return;
    if (!src)
    {
        dst[0] = 0;
        return;
    }
    snprintf(dst, cap, "%s", src);
}

bool path_is_dir(const char *path) noexcept
{
    if (!path || !path[0] || std::strcmp(path, kBookmarksUri) == 0)
        return false;
    struct stat st{};
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

using settings::format_clock;

void format_bytes(char *dst, std::size_t cap, long long bytes) noexcept
{
    if (bytes < 0)
        bytes = 0;
    if (bytes < 1024)
        snprintf(dst, cap, "%lld B", bytes);
    else if (bytes < 1024 * 1024)
        snprintf(dst, cap, "%.1f KB", static_cast<double>(bytes) / 1024.0);
    else
        snprintf(dst, cap, "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
}

void format_mtime(char *dst, std::size_t cap, long long t) noexcept
{
    if (t <= 0)
    {
        copy_text(dst, cap, "");
        return;
    }
    const time_t raw = static_cast<time_t>(t);
    const struct tm *tm = localtime(&raw);
    if (!tm)
    {
        copy_text(dst, cap, "");
        return;
    }
    snprintf(dst, cap, "%04d-%02d-%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);
}

void format_resume_detail(char *dst, std::size_t cap, const settings::Resume &r) noexcept
{
    if (!r.valid)
    {
        copy_text(dst, cap, "Nothing saved yet — play an MPEG-1 file.");
        return;
    }
    const int t = static_cast<int>(r.time);
    const int d = static_cast<int>(r.duration);
    if (d > 0)
        snprintf(dst, cap, "%s  %d:%02d / %d:%02d", r.title, t / 60, t % 60, d / 60, d % 60);
    else
        snprintf(dst, cap, "%s  %d:%02d", r.title, t / 60, t % 60);
}

void queue_add(const char *path, const char *title) noexcept
{
    if (!path || !path[0] || g_queue_n >= max_entries)
        return;
    const player::Kind k = player::classify(path);
    if (k != player::Kind::mpeg1 && k != player::Kind::ffmpeg)
        return;
    copy_text(g_queue[g_queue_n], sizeof g_queue[g_queue_n], path);
    copy_text(g_queue_title[g_queue_n], sizeof g_queue_title[g_queue_n],
              title && title[0] ? title : path);
    ++g_queue_n;
}

void rebuild_queue_from_rows(const char *playing) noexcept
{
    g_queue_n = 0;
    g_queue_i = 0;
    for (int i = 0; i < g_row_count; ++i)
    {
        if (g_rows[i].kind != RowKind::file)
            continue;
        queue_add(g_rows[i].path, g_rows[i].title);
        if (playing && std::strcmp(g_rows[i].path, playing) == 0)
            g_queue_i = g_queue_n - 1;
    }
}

void rebuild_queue_from_parent(const char *file_path) noexcept
{
    if (!file_path || !file_path[0])
        return;
    const char *slash = std::strrchr(file_path, '/');
    if (!slash || slash == file_path)
        return;
    char dir[fs::max_path + 1];
    const int n = static_cast<int>(slash - file_path);
    if (n <= 0 || n >= static_cast<int>(sizeof dir))
        return;
    memcpy(dir, file_path, static_cast<std::size_t>(n));
    dir[n] = 0;
    fs::Entry entries[max_entries];
    int count = 0;
    int err = 0;
    if (fs::list_dir(dir, entries, max_entries, &count, &err, false, settings::get().newest_first, settings::get().ignore_leading_the) != 0)
        return;
    g_queue_n = 0;
    g_queue_i = 0;
    for (int i = 0; i < count; ++i)
    {
        queue_add(entries[i].path, entries[i].name);
        if (std::strcmp(entries[i].path, file_path) == 0)
            g_queue_i = g_queue_n - 1;
    }
}

void ensure_queue(const char *playing) noexcept
{
    if (playing && playing[0])
    {
        for (int i = 0; i < g_queue_n; ++i)
        {
            if (std::strcmp(g_queue[i], playing) == 0)
            {
                g_queue_i = i;
                return;
            }
        }
    }
    rebuild_queue_from_rows(playing);
    if (g_queue_n == 0)
        rebuild_queue_from_parent(playing);
}

bool open_torrent_descriptor(const char *path) noexcept
{
    if (network::is_path(path)) return begin_file_inspection(path, false);
    if (!torrent::inspect(path, g_torrent_metadata))
    {
        screen::notify("Unsupported or damaged torrent file");
        return false;
    }
    copy_text(g_torrent_descriptor, sizeof g_torrent_descriptor, path);
    g_torrent_selected = 0;
    g_place = Place::bittorrent;
    append_log("v59 opened torrent file list");
    return true;
}

bool play_selected_torrent() noexcept;

bool open_torrent_action(const char *path, bool video) noexcept;

bool open_local_torrent_uri(const char *uri) noexcept
{
    if (std::strncmp(uri, "torrent:", 8))
        return false;
    const char *path = uri + 8;
    const bool video = !std::strncmp(path, "video:", 6);
    if (video)
        path += 6;
    else if (!std::strncmp(path, "browse:", 7))
        path += 7;
    const char *ext = std::strrchr(path, '.');
    if ((std::strncmp(path, "/app0/", 6) && std::strncmp(path, "/download0/", 11)) ||
        std::strstr(path, "/../") || std::strlen(path) >= sizeof g_torrent_descriptor ||
        !ext || strcasecmp(ext, ".torrent"))
    {
        screen::notify("Expected a local .torrent under /app0 or /download0");
        return false;
    }
    return open_torrent_action(path, video);
}

bool open_torrent_action(const char *path, bool video) noexcept
{
    if (g_torrent_job.busy || !open_torrent_descriptor(path))
        return false;
    int candidates = 0;
    int best = -1;
    const auto &m = g_torrent_metadata;
    for (int i = 0; i < m.count; ++i)
    {
        const auto kind = player::classify(m.files[i].path);
        if ((kind == player::Kind::ffmpeg || kind == player::Kind::mpeg1) &&
            m.files[i].size)
        {
            ++candidates;
            if (best < 0 || m.files[i].size > m.files[best].size)
                best = i;
        }
    }
    char event[96];
    snprintf(event, sizeof event, "Torrent files=%d video_candidates=%d largest_row=%d",
             m.count, candidates, best + 1);
    append_log(event);
    if (!video)
        return true;
    if (best < 0)
    {
        screen::notify("No supported video in this torrent");
        return false;
    }
    g_torrent_selected = best;
    return play_selected_torrent();
}

bool play_path(const char *path, const char *title, bool from_start,
               const torrent::VerifiedFile *stream = nullptr) noexcept;

bool play_delta(int delta, bool wrap) noexcept
{
    const char *cur = player::path();
    ensure_queue(cur && cur[0] ? cur : g_item_path);
    if (g_queue_n <= 0)
        return false;
    const settings::Data &d = settings::get();
    if (d.repeat == 1 && delta != 0 && player::active() && !wrap)
        return play_path(g_queue[g_queue_i], g_queue_title[g_queue_i], true);
    int next = g_queue_i;
    if (d.shuffle && g_queue_n > 1)
    {
        int hops = (delta < 0 ? -delta : delta);
        if (hops < 1)
            hops = 1;
        for (int h = 0; h < hops; ++h)
        {
            int cand = static_cast<int>(screen::now_ms() + static_cast<std::uint64_t>(h) * 17u) %
                       g_queue_n;
            if (cand == next)
                cand = (cand + 1) % g_queue_n;
            next = cand;
        }
    }
    else
    {
        next = g_queue_i + delta;
        const bool folder_wrap = wrap || d.repeat == 2;
        if (folder_wrap)
        {
            next %= g_queue_n;
            if (next < 0)
                next += g_queue_n;
        }
        else if (next < 0 || next >= g_queue_n)
            return false;
    }
    if (next == g_queue_i && player::active() && d.repeat != 1)
        return false;
    g_queue_i = next;
    return play_path(g_queue[g_queue_i], g_queue_title[g_queue_i], true);
}

bool play_path(const char *path, const char *title, bool from_start,
               const torrent::VerifiedFile *stream) noexcept
{
    if (!path || !path[0])
        return false;
    const char *extension = std::strrchr(path, '.');
    const bool local_media=g_place==Place::videos&&g_stack[g_depth].media_only&&media_paths::allowed(path)&&!stream;
    if (!stream && extension && !strcasecmp(extension, ".torrent")) {
        if(local_media&&!fs::media_file_accessible(path,nullptr)) {
            screen::notify("Torrent descriptor unavailable or not permitted");
            return false;
        }
        return open_torrent_descriptor(path); // Parse only; user selects a file to start playback.
    }
    char why[128];
    const player::Kind pk = player::classify(path);
    if(pk==player::Kind::mpeg1||pk==player::Kind::ffmpeg) {
        if(local_media) {
            int error=0;
            if(!fs::media_file_accessible(path,&error)){
                screen::notify("Media file unavailable or not permitted");
                diagnostics::record("local-media","playback path unavailable errno=%d",error);
                return false;
            }
            append_log("open local media video");
        } else {
            char event[fs::max_path + 64];
            snprintf(event,sizeof event,"v59 open video %s",path);
            append_log(event);
        }
    }
    if ((pk == player::Kind::mpeg1 || pk == player::Kind::ffmpeg) &&
        player::open(path, why, sizeof why, from_start, stream))
    {
        snprintf(g_status, sizeof g_status, "playing %s", title && title[0] ? title : path);
        append_log(local_media?"local media playback started":g_status);
        screen::notify(from_start ? "Play from start"
                                  : (pk == player::Kind::ffmpeg ? avdec::mode() : "MPEG-1"));
        g_overlay = Overlay::none;
        g_auto_advanced = false;
        if (stream)
            g_queue_n = 0;
        else
            ensure_queue(path);
        return true;
    }
    if (pk == player::Kind::mpeg1)
    {
        snprintf(g_selected_note, sizeof g_selected_note, "%s", why);
        screen::notify(why);
    }
    else if (pk == player::Kind::ffmpeg)
    {
        snprintf(g_selected_note, sizeof g_selected_note, "%s", why);
        screen::notify(why);
    }
    else if (pk == player::Kind::later)
    {
        snprintf(g_selected_note, sizeof g_selected_note,
                 "%s — H.264/MP4 needs FFmpeg (not linked yet).", title ? title : path);
        screen::notify("Needs FFmpeg");
    }
    else
    {
        snprintf(g_selected_note, sizeof g_selected_note, "Cannot play %s", title ? title : path);
        screen::notify("Not a video");
    }
    return false;
}

void setting_value(int row, char *dst, std::size_t cap) noexcept
{
    const settings::Data &d = settings::get();
    switch (row)
    {
    case 0:
        copy_text(dst, cap, !d.resume ? "Never" : d.resume_ask ? "Ask" : "Always");
        break;
    case 1:
        copy_text(dst, cap, d.auto_next ? "on" : "off");
        break;
    case 2:
        copy_text(dst, cap, settings::repeat_label());
        break;
    case 3:
        copy_text(dst, cap, d.shuffle ? "on" : "off");
        break;
    case 4:
        snprintf(dst, cap, "%d seconds", d.seek_step);
        break;
    case 5:
        snprintf(dst, cap, "%d%%", d.volume);
        break;
    case 6:
        copy_text(dst, cap, d.clock_24h ? "24h" : "12h");
        break;
    case 7:
        copy_text(dst, cap, d.debug_log ? "on" : "off");
        break;
    case 8:
        copy_text(dst, cap, hwdec_ready() ? (d.hw_decode ? "libSceVideodec2" : "software H.264")
                                         : "software H.264 (chip not loaded)");
        break;
    case 9:
        copy_text(dst, cap, d.show_all ? "on" : "media only");
        break;
    case 10:
        copy_text(dst, cap, d.newest_first ? "newest" : "A–Z");
        break;
    case 11:
        copy_text(dst, cap, "Installed services");
        break;
    case 12:
        copy_text(dst, cap, settings::repo_label());
        break;
    case 13:
        copy_text(dst, cap, d.torrent_trackers ? "on" : "off");
        break;
    case 14:
        copy_text(dst, cap, d.torrent_progressive ? "on" : "off");
        break;
    case 15:
        copy_text(dst, cap, d.torrent_cache_path == 2 ? "USB" :
                            d.torrent_cache_path == 1 ? "PS5 storage (HDD)" : "RAM");
        break;
    case 16:
        copy_text(dst, cap, d.remote_diagnostics ?
            (diagnostics::lan_enabled() ? "LAN port 12020" : "FTP log") : "off");
        break;
    case settings_menu::seek_backward: case settings_menu::seek_forward: {
        const int choice = settings::seek_override_choice(row == settings_menu::seek_backward ? -1 : 1);
        if (!choice) copy_text(dst, cap, "Use shared seek step");
        else snprintf(dst, cap, "%d seconds", settings::directional_seek_steps[choice]);
        break;
    }
    case settings_menu::cache_size:
        if (!d.torrent_cache_mib) copy_text(dst, cap, "Auto");
        else snprintf(dst, cap, "%u MiB", std::min(d.torrent_cache_mib,
              torrent::cache_limit_mib(static_cast<torrent::CacheStorage>(d.torrent_cache_path))));
        break;
    case settings_menu::clear_torrent_cache:
        copy_text(dst, cap, "Inactive transfer only");
        break;
    case settings_menu::up_down_control:
        copy_text(dst, cap, d.up_down_mode == 1 ? "Master volume" : "Seek (PS5)");
        break;
    case settings_menu::video_zoom: case settings_menu::video_vscale: case settings_menu::video_vpan:
    case settings_menu::video_hscale: case settings_menu::video_hpan:
        snprintf(dst, cap, "%d%%", video::value(d.video_transform,static_cast<video::Adjustment>(row-settings_menu::video_zoom))); break;
    case settings_menu::banner_duration:
        if (d.banner_seconds == 0) copy_text(dst, cap, "Off");
        else snprintf(dst, cap, "%d seconds", d.banner_seconds);
        break;
    case settings_menu::reference_home:
        copy_text(dst, cap, d.reference_home ? "M7-inspired" : "Classic PS5"); break;
    case settings_menu::wrap_lists:
        copy_text(dst, cap, d.wrap_lists ? "On" : "Off"); break;
    case settings_menu::ignore_the:
        copy_text(dst, cap, d.ignore_leading_the ? "On" : "Off");
        break;
    case settings_menu::banner_title:
        copy_text(dst, cap, d.banner_title ? "On" : "Off");
        break;
    case settings_menu::banner_tracks:
        copy_text(dst, cap, d.banner_audio_subtitles ? "On" : "Off");
        break;
    case settings_menu::extensions:
        copy_text(dst, cap, d.show_extensions ? "On" : "Off");
        break;
    case settings_menu::playback_clock:
        copy_text(dst, cap, d.playback_clock ? "On" : "Off");
        break;
    case settings_menu::system_name: copy_text(dst,cap,network::config().system_name); break;
    case settings_menu::smb_large: copy_text(dst,cap,network::config().smb_large_buffer?"On":"Off"); break;
    case settings_menu::smb_attributes: copy_text(dst,cap,"Pending attribute storage"); break;
    case settings_menu::ftp_enabled: copy_text(dst,cap,network::server_running()?"On":"Off"); break;
    case settings_menu::ftp_port: snprintf(dst,cap,"%u",network::config().ftp_port); break;
    case settings_menu::ftp_user: copy_text(dst,cap,network::config().ftp_user); break;
    case settings_menu::ftp_password: copy_text(dst,cap,network::config().ftp_password[0]?"********":"Not set"); break;
    case settings_menu::network_servers: copy_text(dst,cap,"Open"); break;
    case settings_menu::custom_repository:
        copy_text(dst, cap, d.custom_repo_url[0] ? "Custom HTTPS URL" : "Use repository preset");
        break;
    case settings_menu::peer_connections:
        snprintf(dst, cap, "%u", d.torrent_connections);
        break;
    case settings_menu::peer_requests:
        snprintf(dst, cap, "%u", d.torrent_requests);
        break;
    case settings_menu::retrackers:
        copy_text(dst, cap, settings_menu::retracker_labels[d.torrent_retrackers]);
        break;
    case settings_menu::tracker_protocols: {
        constexpr const char *labels[]{"TCP & UDP","TCP","UDP"};
        copy_text(dst,cap,labels[std::min(d.torrent_tracker_protocols,2u)]);
        break;
    }
    case settings_menu::remote_control:
        copy_text(dst,cap,d.remote_control?"On":"Off"); break;
    case 17:
        copy_text(dst, cap, "Cache and peers");
        break;
    case 19:
        snprintf(dst, cap, "%d saved", settings::bookmark_count());
        break;
    default:
        copy_text(dst, cap, kVersion);
        break;
    }
}

void enter_videos() noexcept;
void push_folder(const char *path, const char *title) noexcept;

void setting_nudge(int row, int delta) noexcept
{
    settings::Data &d = settings::get();
    switch (row)
    {
    case 0:
        d.resume = !d.resume;
        settings::save();
        screen::notify(d.resume ? "Resume on" : "Resume off");
        break;
    case 1:
        d.auto_next = !d.auto_next;
        settings::save();
        screen::notify(d.auto_next ? "Auto-next on" : "Auto-next off");
        break;
    case 2:
        settings::cycle_repeat(delta == 0 ? 1 : delta);
        screen::notify("Repeat");
        break;
    case 3:
        d.shuffle = !d.shuffle;
        settings::save();
        screen::notify(d.shuffle ? "Shuffle on" : "Shuffle off");
        break;
    case 4:
        settings::cycle_seek(delta == 0 ? 1 : delta);
        screen::notify("Seek step");
        break;
    case 5:
        settings::cycle_volume(delta == 0 ? 1 : delta);
        audio::set_volume(settings::get().volume);
        screen::notify("Volume");
        break;
    case 6:
        d.clock_24h = !d.clock_24h;
        settings::save();
        break;
    case 7:
        d.debug_log = !d.debug_log;
        settings::save();
        screen::notify(d.debug_log ? "Debug log on" : "Debug log off");
        break;
    case 8:
        d.hw_decode = !d.hw_decode;
        hwdec_force_software(d.hw_decode ? 0 : 1);
        settings::save();
        screen::notify(d.hw_decode ? "Prefer Videodec2" : "Software H.264");
        break;
    case 9:
        d.show_all = !d.show_all;
        settings::save();
        g_videos_dirty = true;
        screen::notify(d.show_all ? "Showing all files" : "Media files only");
        break;
    case 10:
        d.newest_first = !d.newest_first;
        settings::save();
        g_videos_dirty = true;
        screen::notify(d.newest_first ? "Newest first" : "Name A–Z");
        break;
    case 11:
        g_overlay = Overlay::none;
        g_place = Place::plugins;
        g_plugin_import = false;
        g_plugin_depth = 0;
        g_repo_categories = false;
        g_plugin_catalog_selection = g_installed_count ? 1 : 0;
        screen::notify("Select a plugin, then press Square for settings");
        break;
    case 12:
        settings::cycle_repo(delta == 0 ? 1 : delta);
        break;
    case 13:
        d.torrent_trackers = !d.torrent_trackers;
        settings::save();
        break;
    case 14:
        d.torrent_progressive = !d.torrent_progressive;
        settings::save();
        break;
    case 15:
        d.torrent_cache_path = (d.torrent_cache_path + (delta < 0 ? 2 : 1)) % 3;
        settings::save();
        break;
    case 16:
        if (diagnostics::enable(!d.remote_diagnostics))
        {
            d.remote_diagnostics = !d.remote_diagnostics;
            settings::save();
            screen::notify(!d.remote_diagnostics ? "Remote diagnostics off" :
                diagnostics::lan_enabled() ? "Remote diagnostics listening on port 12020" :
                                             "Remote diagnostics on through FTP");
        }
        else
            screen::notify("Could not start LAN or FTP diagnostics");
        break;
    case settings_menu::seek_backward: case settings_menu::seek_forward: {
        const int direction = row == settings_menu::seek_backward ? -1 : 1;
        const int choice = (settings::seek_override_choice(direction) + (delta < 0 ? 4 : 1)) % 5;
        settings::set_seek_override(direction, choice);
        break;
    }
    case settings_menu::clear_torrent_cache: {
        auto &job = g_torrent_job;
        const auto result = torrent::clear_inactive_cache(job.stream, job.busy, player::active());
        if (result == torrent::ClearCacheResult::busy)
            screen::notify("Stop playback and wait for the transfer before clearing its cache");
        else if (result == torrent::ClearCacheResult::empty)
            screen::notify("No inactive torrent cache");
        else {
            job.path[0] = 0;
            job.playback_started = job.playback_attempted = false;
            job.progress = 0;
            job.ok = false;
            screen::notify("Inactive transfer cache released");
        }
        break;
    }
    case settings_menu::up_down_control:
        d.up_down_mode = d.up_down_mode == 1 ? 0 : 1;
        settings::save();
        break;
    case settings_menu::ignore_the:
        d.ignore_leading_the = !d.ignore_leading_the; g_videos_dirty = true; settings::save(); break;
    case settings_menu::banner_title:
        d.banner_title = !d.banner_title; settings::save(); break;
    case settings_menu::banner_tracks:
        d.banner_audio_subtitles = !d.banner_audio_subtitles; settings::save(); break;
    case settings_menu::extensions:
        d.show_extensions = !d.show_extensions;
        g_videos_dirty = true;
        settings::save();
        break;
    case settings_menu::playback_clock:
        d.playback_clock = !d.playback_clock;
        settings::save();
        break;
    case 17:
        g_torrent_settings_row = 0;
        g_overlay = Overlay::torrent_settings;
        break;
    case 19:
        g_overlay = Overlay::none;
        g_place = Place::videos;
        enter_videos();
        push_folder(kBookmarksUri, "Bookmarks");
        break;
    default:
        screen::notify("Movian PS5 native title");
        break;
    }
}

void nudge_torrent_setting(int row, int delta) noexcept
{
    auto &d = settings::get();
    switch (row)
    {
    case 0:
        setting_nudge(15, delta);
        return;
    case 1:
    {
        const auto &sizes = settings::torrent_cache_presets;
        const auto limit = torrent::cache_limit_mib(static_cast<torrent::CacheStorage>(d.torrent_cache_path));
        const auto current = std::min(d.torrent_cache_mib, limit);
        const auto *end = std::upper_bound(std::begin(sizes), std::end(sizes), limit);
        const auto *position = std::lower_bound(std::begin(sizes), end, current);
        if (delta > 0)
        {
            position = std::upper_bound(std::begin(sizes), end, current);
            if (position == end) --position;
        }
        else if (position != std::begin(sizes))
            --position;
        d.torrent_cache_mib = *position;
        break;
    }
    case 2:
        d.torrent_read_ahead = std::clamp(static_cast<int>(d.torrent_read_ahead) + 5 * delta, 5, 100);
        break;
    case 3:
        if (d.torrent_preload < 0)
            d.torrent_preload = delta > 0 ? 0 : -1;
        else
            d.torrent_preload = std::clamp(d.torrent_preload + 5 * delta, -1, 100);
        break;
    case 4:
        d.torrent_connections = std::clamp(static_cast<int>(d.torrent_connections) + delta, 1, 8);
        break;
    case 5:
        d.torrent_requests = std::clamp(static_cast<int>(d.torrent_requests) + 4 * delta, 4, 32);
        break;
    case 6:
        d.torrent_block_timeout = std::clamp(static_cast<int>(d.torrent_block_timeout) + delta, 3, 30);
        break;
    case 7:
        d.torrent_retrackers = (d.torrent_retrackers + (delta < 0 ? 3 : 1)) % 4;
        break;
    }
    settings::save();
}

std::span<const MenuEntry> context_entries() noexcept
{
    return g_item_file && fs::classify_name(g_item_path, false) == fs::Kind::video
        ? std::span<const MenuEntry>(video_item_entries) : std::span<const MenuEntry>(item_entries);
}

void menu_info(const char *title, const char *message = "") noexcept
{
    g_menu_parent = g_overlay;
    g_menu_info_title = title;
    std::memset(g_menu_lines, 0, sizeof g_menu_lines);
    copy_text(g_menu_lines[0], sizeof g_menu_lines[0], message);
    g_overlay = Overlay::menu_info;
}

void *inspect_network_file(void *data) noexcept
{
    auto &job = *static_cast<FileInspection *>(data);
    job.ok = job.zip ? plugins::inspect_package(job.path, job.plugin)
                     : torrent::inspect(job.path, job.metadata);
    job.ready.store(true, std::memory_order_release);
    return nullptr;
}

bool begin_file_inspection(const char *path, bool zip) noexcept
{
    auto &job = g_file_inspection;
    if (job.busy) { screen::notify("A network file is still being read"); return false; }
    if (std::strlen(path) >= sizeof job.path) return false;
    copy_text(job.path, sizeof job.path, path);
    job.zip = zip; job.dismissed = false; job.ok = false;
    job.ready.store(false, std::memory_order_relaxed);
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) return false;
    pthread_attr_setstacksize(&attr, 512 * 1024);
    job.busy = pthread_create(&job.thread, &attr, inspect_network_file, &job) == 0;
    pthread_attr_destroy(&attr);
    if (!job.busy) { screen::notify("Could not start network file reader"); return false; }
    menu_info(zip ? "Plugin package" : "Torrent file", "Reading network file...  Circle  Cancel");
    return true;
}

bool finish_file_inspection() noexcept
{
    auto &job = g_file_inspection;
    if (!job.busy || !job.ready.load(std::memory_order_acquire)) return false;
    pthread_join(job.thread, nullptr);
    job.busy = false;
    if (job.dismissed) return true;
    g_overlay = Overlay::none;
    if (!job.ok) {
        menu_info(job.zip ? "Plugin package" : "Torrent file",
                  "Could not read a supported file. Check the connection, permissions and file size.");
        append_log("v59 network package/descriptor read failed");
    } else if (job.zip) {
        g_detail_plugin = job.plugin;
        g_plugin_detail = PluginDetail::local;
        g_plugin_detail_row = 0;
        g_overlay = Overlay::plugin_details;
        append_log("v59 network plugin ZIP ready");
    } else {
        g_torrent_metadata = job.metadata;
        copy_text(g_torrent_descriptor, sizeof g_torrent_descriptor, job.path);
        g_torrent_selected = 0;
        g_place = Place::bittorrent;
        append_log("v59 network torrent file list ready");
    }
    return true;
}

const char *kind_label(fs::Kind k) noexcept
{
    switch (k)
    {
    case fs::Kind::directory:
        return "folder";
    case fs::Kind::video:
        return "video";
    case fs::Kind::audio:
        return "audio";
    case fs::Kind::torrent:
        return "torrent descriptor";
    case fs::Kind::package:
        return "plugin ZIP";
    default:
        return "file";
    }
}

bool browser_grid() noexcept
{
    return settings::browser_prefs(g_stack[g_depth].path).grid;
}

void keep_in_view() noexcept
{
    auto &lv = g_stack[g_depth];
    if (g_row_count <= 0)
    {
        lv.selected = lv.first = 0;
        lv.focused_path[0] = 0;
        return;
    }
    lv.selected = std::clamp(lv.selected, 0, g_row_count - 1);
    copy_text(lv.focused_path, sizeof lv.focused_path, g_rows[lv.selected].path);
    if (browser_grid())
    {
        const int row = lv.selected / library_columns;
        const int last = (g_row_count - 1) / library_columns;
        int first = std::clamp(lv.first / library_columns, 0, std::max(0, last - library_grid_rows + 1));
        if (row < first) first = row;
        if (row >= first + library_grid_rows) first = row - library_grid_rows + 1;
        lv.first = first * library_columns;
    }
    else
    {
        if (lv.selected < lv.first) lv.first = lv.selected;
        if (lv.selected >= lv.first + rows_in_view) lv.first = lv.selected - rows_in_view + 1;
        lv.first = std::clamp(lv.first, 0, std::max(0, g_row_count - rows_in_view));
    }
}

void add_message_row(const char *title, const char *detail) noexcept
{
    if (g_row_count >= max_entries)
        return;
    Row &r = g_rows[g_row_count++];
    copy_text(r.title, sizeof r.title, title);
    copy_text(r.detail, sizeof r.detail, detail);
    r.path[0] = 0;
    r.kind = RowKind::message;
    r.openable = false;
    r.size = 0;
    r.mtime = 0;
}

void add_folder_row(const char *title, const char *detail, const char *path, bool openable) noexcept
{
    if (g_row_count >= max_entries)
        return;
    Row &r = g_rows[g_row_count++];
    copy_text(r.title, sizeof r.title, title);
    copy_text(r.detail, sizeof r.detail, detail);
    copy_text(r.path, sizeof r.path, path);
    r.kind = RowKind::folder;
    r.openable = openable;
    r.size = 0;
    r.mtime = 0;
}

void add_file_row(const fs::Entry &e) noexcept
{
    if (g_row_count >= max_entries)
        return;
    Row &r = g_rows[g_row_count++];
    const char *dot = settings::get().show_extensions ? nullptr : std::strrchr(e.name, '.');
    if (dot && dot != e.name)
        snprintf(r.title, sizeof r.title, "%.*s", static_cast<int>(dot - e.name), e.name);
    else
        copy_text(r.title, sizeof r.title, e.name);
    const player::Kind pk = player::classify(e.path);
    char bytes[24];
    char when[16];
    format_bytes(bytes, sizeof bytes, e.size);
    format_mtime(when, sizeof when, e.mtime);
    if(e.kind==fs::Kind::torrent)
        snprintf(r.detail,sizeof r.detail,"Torrent descriptor  %s  %s",bytes,when);
    else if (pk == player::Kind::mpeg1)
        snprintf(r.detail, sizeof r.detail, "MPEG-1  %s  %s", bytes, when);
    else if (pk == player::Kind::ffmpeg)
        snprintf(r.detail, sizeof r.detail, "FFmpeg/HW  %s  %s", bytes, when);
    else if (pk == player::Kind::later)
        snprintf(r.detail, sizeof r.detail, "%s — needs FFmpeg  %s  %s", kind_label(e.kind), bytes,
                 when);
    else
        snprintf(r.detail, sizeof r.detail, "%s  %s  %s", kind_label(e.kind), bytes, when);
    copy_text(r.path, sizeof r.path, e.path);
    r.kind = RowKind::file;
    r.openable = false;
    r.size = e.size;
    r.mtime = e.mtime;
}

const char *errno_hint(int err) noexcept
{
    switch (err)
    {
    case ENOENT:
        return "path not found";
    case EACCES:
    case EPERM:
        return "sandbox cannot open this path";
    case ENOTDIR:
        return "not a directory";
    case EIO:
        return "I/O error";
    case ENOSYS:
    case ENOTSUP:
        return "directory listing unavailable";
    case ELOOP:
        return "folder link is not permitted";
    default:
        return "cannot open path";
    }
}

void load_directory(const char *path) noexcept
{
    g_row_count = 0;
    g_truncated = 0;
    fs::Entry entries[max_entries];
    int n = 0;
    int err = 0;
    const auto prefs = settings::browser_prefs(path);
    const bool media_only=g_stack[g_depth].media_only;
    const int opened=media_only?fs::list_media_directory(path,entries,max_entries,&n,&err,
        prefs.sort,prefs.folders_first,settings::get().ignore_leading_the):
        fs::list_directory(path,entries,max_entries,&n,&err,!prefs.supported_only,
        prefs.sort,prefs.folders_first,nullptr,settings::get().ignore_leading_the);
    if(opened!=0)
    {
        if(media_only) {
            char detail[96];snprintf(detail,sizeof detail,"%s (errno %d)",errno_hint(err),err);
            add_message_row("Media folder unavailable",detail);
            add_message_row("Only title-accessible media can be browsed","Choose another media folder or refresh Triangle.");
            diagnostics::record("local-media","folder listing unavailable errno=%d",err);
            return;
        }
        if(network::is_path(path) && err==EAGAIN) {
            add_message_row("Loading network folder", "Circle returns while the connection is in progress.");
            return;
        }
        if(network::is_path(path) && err==EACCES && g_overlay==Overlay::none) open_network_login(path);
        char title[96];
        snprintf(title, sizeof title, "Cannot open %s", path);
        char detail[96];
        snprintf(detail, sizeof detail, "%s (errno %d)", errno_hint(err), err);
        add_message_row(title, detail);
        fprintf(stderr, "[movian] opendir %s failed errno=%d\n", path, err);
        return;
    }
    g_truncated = err;
    int folders = 0, files = 0;
    for (int i = 0; i < n; ++i)
    {
        if (entries[i].kind == fs::Kind::directory)
        {
            add_folder_row(entries[i].name, "folder", entries[i].path, true);
            ++folders;
        }
        else
        {
            add_file_row(entries[i]);
            ++files;
        }
    }
    if (g_row_count == 0)
        add_message_row(media_only?(g_truncated?"Folder opened — scan limited":"Folder opened — no visible media"):"No video or audio files here",
                        media_only?"No readable audio/video, torrent descriptors or subfolders were listed.":"Copy a clip into this folder over FTP while Movian is closed.");
    if (g_truncated > 0)
    {
        char extra[96];
        snprintf(extra,sizeof extra,media_only?"+%d or more not shown (cap %d)":"+%d more not shown (cap %d)",g_truncated,max_entries);
        add_message_row(extra, "Listing truncated");
    }
    if(media_only) {
        snprintf(g_status,sizeof g_status,"Local media  %d folders, %d files",folders,files);
        diagnostics::record("local-media","opened folders=%d media=%d truncated=%d",folders,files,g_truncated);
    } else snprintf(g_status, sizeof g_status, "%s  %d folders, %d files", path, folders, files);
}

void load_videos_root() noexcept
{
    g_row_count = 0;
    g_truncated = 0;

    const struct Source
    {
        const char *title;
        const char *path;
        const char *hint;
        bool hide_if_closed;
    } sources[] = {
        {"Title data", MOVIAN_DOWNLOAD0, "settings, log, test clips", false},
        {"Movian library", MOVIAN_DATA_DIR, "FTP extra media if the sandbox can see /data", false},
#ifndef MOVIAN_HOST_PREVIEW
        {"USB 0", kUsb0, "first USB device", false},
        {"USB 1", "/mnt/usb1", "second stick", true},
        {"USB 2", "/mnt/usb2", "third stick", true},
        {"USB 3", "/mnt/usb3", "fourth stick", true},
        {"External 0", "/mnt/ext0", "external HDD if mounted", true},
        {"External 1", "/mnt/ext1", "second external volume", true},
#else
        {"USB", kUsb0, "host preview folder", false},
#endif
    };

    int usb_open = 0;
    for (const Source &s : sources)
    {
        fs::Entry entries[4];
        int n = 0;
        int err = 0;
        const int opened = fs::list_dir(s.path, entries, 4, &n, &err, settings::get().show_all,
                                        settings::get().newest_first, settings::get().ignore_leading_the);
        if (opened != 0 && s.hide_if_closed)
            continue;
        char detail[96];
        if (opened != 0)
            snprintf(detail, sizeof detail, "%s — %s (errno %d)", s.hint, errno_hint(err), err);
        else if (err > 0)
            snprintf(detail, sizeof detail, "%s — opened, %d+ entries", s.hint, n + err);
        else
            snprintf(detail, sizeof detail, "%s — %d listed", s.hint, n);
        add_folder_row(s.title, detail, s.path, true);
        if (opened == 0 && std::strncmp(s.path, "/mnt/usb", 8) == 0)
            ++usb_open;
    }

    char resume_detail[96];
    format_resume_detail(resume_detail, sizeof resume_detail, settings::last_resume());
    if (settings::last_resume().valid)
        add_folder_row("Continue watching", resume_detail, settings::last_resume().path, false);
    else
        add_message_row("Continue watching", resume_detail);

    char bm_detail[96];
    snprintf(bm_detail, sizeof bm_detail, "%d saved  ·  Square on a file to bookmark",
             settings::bookmark_count());
    add_folder_row("Bookmarks", bm_detail, kBookmarksUri, true);

    add_folder_row("Media folders","Local media roots and saved folder",kMediaFoldersUri,true);
    add_message_row("MPEG-1, H.264, HEVC (chip) in this build",
                    "Cross a file. HEVC needs Videodec2; software HEVC is refused.");
    snprintf(g_status, sizeof g_status, "Videos  %s  USB open %d  %s", "sandboxed", usb_open,
             hwdec_status());
}

void load_media_folders() noexcept
{
    g_row_count=0;g_truncated=0;
    add_folder_row(settings::get().media_folder[0]?"Change saved media folder":"Add a media folder",
        "Cross locally to enter a folder path",kMediaAddUri,true);
    auto source=[&](const char *label,const char *path) {
        fs::Entry entries[4];int count=0,error=0;
        const int opened=fs::list_media_directory(path,entries,4,&count,&error);
        char detail[96];
        if(opened)snprintf(detail,sizeof detail,"Unavailable: %s (%d)",errno_hint(error),error);
        else if(!count)copy_text(detail,sizeof detail,error?"Opened: scan limited":"Opened: no visible media or folders");
        else snprintf(detail,sizeof detail,"Opened: %d%s media/folders",count+error,error?"+":"");
        add_folder_row(label,detail,path,true);
    };
    if(settings::get().media_folder[0]) {
        source("Saved media folder",settings::get().media_folder);
        add_folder_row("Forget saved folder","Does not delete media",kMediaClearUri,true);
    }
    source("Internal user media",media_paths::library_media);
    for(const auto &root:media_paths::roots)source(root.label,root.path);
    add_message_row("Other PS5 storage is not exposed","Use a title-accessible media folder or a network share.");
    copy_text(g_status,sizeof g_status,"Local media: current title access only");
}

void load_bookmarks() noexcept
{
    g_row_count = 0;
    g_truncated = 0;
    const int n = settings::bookmark_count();
    if (n == 0)
    {
        add_message_row("No bookmarks yet", "Square on a file or folder, or use item options.");
        snprintf(g_status, sizeof g_status, "Bookmarks empty");
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        const char *path = settings::bookmark_path(i);
        const char *title = settings::bookmark_title(i);
        if (path_is_dir(path))
            add_folder_row(title, path, path, true);
        else
        {
            fs::Entry e{};
            copy_text(e.name, sizeof e.name, title);
            copy_text(e.path, sizeof e.path, path);
            e.kind = fs::classify_name(title, false);
            struct stat st{};
            if (stat(path, &st) == 0)
            {
                e.size = static_cast<long long>(st.st_size);
                e.mtime = static_cast<long long>(st.st_mtime);
            }
            add_file_row(e);
        }
    }
    snprintf(g_status, sizeof g_status, "Bookmarks  %d", n);
}

bool matches_search(const char *name, const char *query) noexcept
{
    const auto *end = name + std::strlen(name);
    auto lower_ascii = [](unsigned char ch) {
        return ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch;
    };
    return std::search(name, end, query, query + std::strlen(query),
                       [&](char a, char b) { return lower_ascii(a) == lower_ascii(b); }) != end;
}

void load_search_results() noexcept
{
    g_row_count = 0;
    g_truncated = 0;
    constexpr const char *roots[] = {MOVIAN_DATA_DIR, MOVIAN_DOWNLOAD0, kUsb0
#ifndef MOVIAN_HOST_PREVIEW
        , "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/ext0", "/mnt/ext1"
#endif
    };
    fs::Entry entries[max_entries];
    for (const char *root : roots)
    {
        int count = 0;
        int err = 0;
        if (fs::list_dir(root, entries, max_entries, &count, &err, settings::get().show_all,
                         settings::get().newest_first, settings::get().ignore_leading_the) != 0)
            continue;
        g_truncated += std::max(0, err);
        for (int i = 0; i < count; ++i)
        {
            const auto &entry = entries[i];
            if (!matches_search(entry.name, g_home_query))
                continue;
            if (g_row_count == max_entries)
            {
                ++g_truncated;
                continue;
            }
            if (entry.kind == fs::Kind::directory)
                add_folder_row(entry.name, root, entry.path, true);
            else
                add_file_row(entry);
        }
    }
    if (!g_row_count)
        add_message_row("No local matches", "Search checks the top level of available local sources.");
    if (g_truncated)
        snprintf(g_status, sizeof g_status, "Search limited by folder or result size");
    else
        snprintf(g_status, sizeof g_status, "Search results for %.70s", g_home_query);
}

void reload_videos() noexcept
{
    BrowseLevel &lv = g_stack[g_depth];
    if (lv.path[0] == 0)
        load_videos_root();
    else if (std::strcmp(lv.path, kBookmarksUri) == 0)
        load_bookmarks();
    else if (std::strcmp(lv.path, kSearchUri) == 0)
        load_search_results();
    else if(!std::strcmp(lv.path,kMediaFoldersUri))
        load_media_folders();
    else
        load_directory(lv.path);
    if (lv.focused_path[0])
        for (int i = 0; i < g_row_count; ++i)
            if (std::strcmp(g_rows[i].path, lv.focused_path) == 0)
            {
                lv.selected = i;
                break;
            }
    keep_in_view();
    g_scroll = static_cast<float>(lv.first * row_h);
    g_videos_dirty = false;
}

void enter_videos() noexcept
{
    g_depth = 0;
    g_stack[0].path[0] = 0;
    copy_text(g_stack[0].title, sizeof g_stack[0].title, "Videos");
    g_stack[0].selected = 0;
    g_stack[0].first = 0;
    g_stack[0].focused_path[0] = 0;
    g_stack[0].media_only=false;
    g_selected_note[0] = 0;
    g_videos_dirty = true;
}

void open_home_folder(const char *path, const char *title) noexcept
{
    enter_videos();
    copy_text(g_stack[0].path, sizeof g_stack[0].path, path);
    copy_text(g_stack[0].title, sizeof g_stack[0].title, title);
    g_place = Place::videos;
}

void push_folder(const char *path, const char *title) noexcept
{
    if (g_depth + 1 >= max_depth)
        return;
    const bool media_only=g_stack[g_depth].media_only||!std::strcmp(g_stack[g_depth].path,kMediaFoldersUri);
    ++g_depth;
    g_stack[g_depth].media_only=media_only&&media_paths::allowed(path);
    copy_text(g_stack[g_depth].path, sizeof g_stack[g_depth].path, path);
    copy_text(g_stack[g_depth].title, sizeof g_stack[g_depth].title, title);
    g_stack[g_depth].selected = 0;
    g_stack[g_depth].first = 0;
    g_stack[g_depth].focused_path[0] = 0;
    g_selected_note[0] = 0;
    g_videos_dirty = true;
}

bool pop_folder() noexcept
{
    if (g_depth > 0)
    {
        --g_depth;
        g_selected_note[0] = 0;
        g_videos_dirty = true;
        return true;
    }
    return false;
}

void open_item_menu(const Row &r) noexcept
{
    if(!std::strcmp(r.path,kMediaAddUri)||!std::strcmp(r.path,kMediaClearUri))return;
    if (r.path[0] == 0 && r.kind != RowKind::file && r.kind != RowKind::folder)
        return;
    copy_text(g_item_path, sizeof g_item_path, r.path);
    copy_text(g_item_title, sizeof g_item_title, r.title);
    g_item_folder = r.kind == RowKind::folder && r.openable;
    g_item_file = r.kind == RowKind::file;
    g_item_row = 0;
    g_overlay = Overlay::item;
}

void play_with_resume_prompt(const char *path, const char *title) noexcept
{
    if (settings::get().resume && settings::get().resume_ask && settings::resume_for(path, nullptr, nullptr))
    {
        copy_text(g_resume_path, sizeof g_resume_path, path);
        copy_text(g_resume_title, sizeof g_resume_title, title);
        g_resume_choice = 0;
        g_resume_parent = g_overlay;
        g_overlay = Overlay::resume_prompt;
    }
    else
        play_path(path, title, false);
}

void run_item_action(const MenuEntry &entry) noexcept
{
    switch (entry.id)
    {
    case MenuAction::start:
    case MenuAction::resume:
        play_path(g_item_path, g_item_title, entry.id == MenuAction::start);
        return;
    case MenuAction::open:
        if (g_item_folder)
        {
            push_folder(g_item_path, g_item_title);
            g_overlay = Overlay::none;
        }
        else if (g_item_file)
        {
            play_with_resume_prompt(g_item_path, g_item_title);
        }
        else
            menu_info(entry.label, "This source has no item to open.");
        return;
    case MenuAction::bookmark:
        if (g_item_path[0])
        {
            const bool removing = settings::is_bookmarked(g_item_path);
            settings::toggle_bookmark(g_item_path, g_item_title);
            screen::notify(removing ? "Bookmark removed" : "Bookmark updated");
            g_videos_dirty = true;
            g_overlay = Overlay::none;
        }
        return;
    case MenuAction::file_info:
    {
        struct stat st{};
        char bytes[24] = "Size unavailable";
        char when[16]{};
        if (stat(g_item_path, &st) == 0)
        {
            format_bytes(bytes, sizeof bytes, static_cast<long long>(st.st_size));
            format_mtime(when, sizeof when, static_cast<long long>(st.st_mtime));
        }
        menu_info(entry.label, g_item_title);
        snprintf(g_menu_lines[1], sizeof g_menu_lines[1], "%s  %s", bytes, when);
        copy_text(g_menu_lines[2], sizeof g_menu_lines[2], g_item_path);
        return;
    }
    case MenuAction::path:
        menu_info(entry.label, g_item_path);
        return;
    default:
        menu_info(entry.label, "This item action is planned for a later PS5 build.");
        return;
    }
}

void select_row(bool local_confirm=false) noexcept
{
    if (g_row_count <= 0)
        return;
    const Row &r = g_rows[g_stack[g_depth].selected];
    if(!std::strcmp(r.path,kMediaAddUri)) {
        if(!local_confirm){screen::notify("Use the local controller to choose a media folder");return;}
        const char *initial=settings::get().media_folder;
        if(!*initial||std::strlen(initial)>=static_cast<std::size_t>(keyboard::max_length))initial=media_paths::library_media;
        g_media_folder_keyboard=keyboard::open("Choose media folder","Movian library, title media, USB or external volume",initial,keyboard::max_length);
        if(!g_media_folder_keyboard)screen::notify("Folder keyboard unavailable");
        return;
    }
    if(!std::strcmp(r.path,kMediaClearUri)) {
        if(!local_confirm){screen::notify("Use the local controller to forget this folder");return;}
        const bool saved=settings::set_media_folder("");
        screen::notify(saved?"Saved folder forgotten; files untouched":"Could not save folder settings");
        g_videos_dirty=true;return;
    }
    if (r.kind == RowKind::folder && r.path[0] && std::strcmp(r.path, kBookmarksUri) != 0 &&
        !r.openable && (player::classify(r.path) == player::Kind::mpeg1 ||
                       player::classify(r.path) == player::Kind::ffmpeg))
    {
        play_with_resume_prompt(r.path, r.title);
        return;
    }
    if (r.kind == RowKind::folder && r.openable && r.path[0])
    {
        push_folder(r.path, r.title);
        char line[160];
        if(g_stack[g_depth].media_only)append_log("open local media folder");
        else {snprintf(line, sizeof line, "open %.154s", r.path);append_log(line);}
        return;
    }
    if (r.kind == RowKind::file)
    {
        const char *extension = std::strrchr(r.path, '.');
        if (extension && !strcasecmp(extension, ".zip"))
        {
            open_zip_details(r.path);
            return;
        }
        play_with_resume_prompt(r.path, r.title);
        snprintf(g_status, sizeof g_status, "selected %.86s", r.title);
        char line[160];
        if(g_stack[g_depth].media_only)append_log("select local media file");
        else {snprintf(line, sizeof line, "select %.152s", r.path);append_log(line);}
        return;
    }
    if (r.detail[0])
        screen::notify(r.detail);
}

void move_selection(int delta, bool list_step=false) noexcept
{
    if (g_row_count <= 0) return;
    BrowseLevel &lv = g_stack[g_depth];
    lv.selected=navigation::step_index(lv.selected,delta,g_row_count,list_step && settings::get().wrap_lists);
    keep_in_view();
}

const char *fit(const char *text, int room, char *buf, std::size_t buf_bytes, font::Face face,
                int px) noexcept
{
    constexpr const char *dots = "\xE2\x80\xA6";
    if (screen::Canvas::text_width(text, face, px) <= static_cast<float>(room))
        return text;
    const int len = static_cast<int>(strlen(text));
    int lo = 0, hi = len;
    while (hi - lo > 1)
    {
        int mid = (lo + hi) / 2;
        while (mid > lo && (static_cast<unsigned char>(text[mid]) & 0xc0) == 0x80)
            --mid;
        if (mid == lo)
            break;
        if (static_cast<std::size_t>(mid) + 4 >= buf_bytes)
        {
            hi = mid;
            continue;
        }
        memcpy(buf, text, static_cast<std::size_t>(mid));
        strcpy(buf + mid, dots);
        if (screen::Canvas::text_width(buf, face, px) <= static_cast<float>(room))
            lo = mid;
        else
            hi = mid;
    }
    if (static_cast<std::size_t>(lo) + 4 >= buf_bytes)
        lo = static_cast<int>(buf_bytes) - 5;
    if (lo < 0)
        lo = 0;
    memcpy(buf, text, static_cast<std::size_t>(lo));
    strcpy(buf + lo, dots);
    return buf;
}

void draw_tab_bar(screen::Canvas &c) noexcept
{
    c.rect(0, 0, screen::width, 88, Color::surface);
    c.rect(0, 88, screen::width, 2, Color::line);
    c.text(48.f, 58.f, "MOVIAN", font::semibold, 36, Color::accent);
    c.text(220.f, 54.f, "PS5", font::medium, 20, Color::muted);

    const float tab_x0 = 360.f;
    const float tab_w = 280.f;
    for (int i = 0; i < place_count; ++i)
    {
        const float x = tab_x0 + static_cast<float>(i) * tab_w;
        const bool on = static_cast<int>(g_place) == i;
        if (on)
            c.round_rect(static_cast<int>(x), 22, 250, 48, 10, Color::hover);
        c.text(x + 28.f, 54.f, place_name[i], on ? font::semibold : font::medium, 22,
               on ? Color::text : Color::muted);
    }
    char clock[24];
    format_clock(clock, sizeof clock);
    c.text(1760.f, 54.f, clock, font::mono_medium, 20, Color::muted);
}

void draw_footer(screen::Canvas &c) noexcept
{
    c.rect(0, 1008, screen::width, 72, Color::surface);
    c.rect(0, 1008, screen::width, 2, Color::line);
    const char *hint = g_overlay == Overlay::sidebar
                           ? "Cross select    Circle close    Left / Right adjust volume"
                           : g_overlay == Overlay::browser_choice
                                 ? "Cross select    Circle cancel"
                           : g_overlay == Overlay::menu_info
                                 ? "Cross / Circle back"
                           : g_overlay == Overlay::settings
                           ? (g_settings_in_category ? "Cross / Right open    Left / Circle back"
                                                     : "Cross open category    Circle back")
                           : g_overlay == Overlay::setting_detail
                                 ? "Cross choose    Circle back"
                           : g_overlay == Overlay::resume_prompt
                                 ? "Cross play    Circle cancel"
                           : g_overlay == Overlay::home_network
                                 ? "D-pad select / change server    Cross edit / open    Circle back"
                           : g_overlay == Overlay::network_login
                                 ? "D-pad select    Cross edit / confirm    Circle cancel"
                           : g_overlay == Overlay::cookie_bridge
                                 ? "Local controller only    Cross select    Circle cancel"
                           : g_overlay == Overlay::plugin_details
                                 ? (bridge_available() ? "Cross action    Square Cookie Bridge (local)    Circle close" :
                                        plugin_detail_actions().empty() ? "Circle close" : "Cross action    Circle close")
                           : g_overlay == Overlay::item
                                 ? "Cross action    Circle close"
                                 : g_place == Place::videos
                                       ? "Cross play    Square item    Options sidebar    Circle back"
                                       : g_place == Place::home
                                           ? "L1 / R1 places    Cross open    Triangle HEVC test    Options sidebar"
                                           : "L1 / R1 places    Cross open    Options sidebar    Circle back";
    c.text(48.f, 1052.f, hint, font::regular, 18, Color::muted);
    c.text(1440.f, 1052.f, kBuildId, font::mono_medium, 18, Color::muted);
}

void draw_card(screen::Canvas &c, int x, int y, int w, int h, const char *title, const char *body,
               bool selected) noexcept
{
    c.round_rect(x, y, w, h, 16, selected ? Color::hover : Color::surface2);
    if (selected)
        c.round_frame(x, y, w, h, 16, 3, Color::accent);
    c.text(static_cast<float>(x + 28), static_cast<float>(y + 48), title, font::semibold, 26,
           Color::text);
    char body_fit[160];
    c.text(static_cast<float>(x + 28), static_cast<float>(y + 92),
           fit(body, w - 56, body_fit, sizeof body_fit, font::regular, 18), font::regular, 18,
           Color::muted);
}

void draw_home(screen::Canvas &c) noexcept
{
    c.text(64.f, 168.f, "Home", font::semibold, 44, Color::text);

    c.round_rect(64, 209, 1792, 76, 12, g_home_search_focused ? Color::hover : Color::surface);
    if (g_home_search_focused)
        c.round_frame(64, 209, 1792, 76, 12, 3, Color::accent);
    c.ring(110.f, 245.f, 12.f, 3.f, Color::accent);
    const float handle[] = {119.f, 254.f, 129.f, 264.f};
    c.polyline(handle, 2, 3.f, Color::accent);
    char query[sizeof g_home_query];
    const char *prompt = g_home_query[0] ? g_home_query : "Search local media";
    c.text(155.f, 258.f, fit(prompt, 1560, query, sizeof query, font::medium, 27),
           font::medium, 27, g_home_query[0] ? Color::text : Color::muted);

    const auto resume = settings::last_resume();
    char resume_body[96];
    format_resume_detail(resume_body, sizeof resume_body, resume);
    for (int i = 0; i <= last_home_tile; ++i)
    {
        const auto &tile = home_tiles[i];
        const int col = i % home_columns;
        const int row = i / home_columns;
        draw_card(c, 64 + col * 363, 333 + row * 201, 340, 169, tile.title,
                  tile.action == HomeAction::resume ? (resume.valid ? resume_body : "No saved position") : tile.detail,
                  !g_home_search_focused && g_home_tile == i);
    }
}

stpp::Discovery g_scan;
network::ServiceDiscovery g_service_scan;
network::DiscoveredService g_service_choice{};
int g_service_row=0;
stpp::Peer g_peer, g_selected_peer;
const char *g_scan_status = "Triangle to find a Movian peer";

const char *network_rows[] = {"Address", "Username", "Password", "Domain", "Open", "Remove saved server"};
void draw_home_network(screen::Canvas &c) noexcept
{
    c.rect(0,90,screen::width,918,Color::bg,225);
    c.round_rect(360,210,1200,750,18,Color::surface2);
    c.text(410.f,270.f,"Local network",font::semibold,36,Color::text);
    char label[128];
    snprintf(label,sizeof label,"Server %d of %d   Left / Right changes server",g_network_slot+1,network::max_connections);
    c.text(410.f,315.f,label,font::regular,23,Color::muted);
    const auto &n=network::config().connections[g_network_slot];
    for(int i=0;i<6;++i) {
        const int y=350+i*62;
        if(i==g_network_row) c.round_rect(395,y,1130,56,8,Color::hover);
        c.text(420.f,float(y+37),network_rows[i],font::medium,25,Color::text);
        const char *value=i==0?n.url:i==1?n.user:i==2?(n.password[0]?"********":""):i==3?n.domain:"";
        char shown[150];
        c.text(770.f,float(y+37),fit(value,720,shown,sizeof shown,font::regular,23),font::regular,23,Color::accent);
    }
    if (g_network_row == 6) c.round_rect(395,722,1130,56,8,Color::hover);
    if (g_peer.port) {
        snprintf(label,sizeof label,"%s  %s  %s",g_selected_peer.port ? "Selected" : "Cross to select",
                 g_peer.name,g_peer.url);
    }
    c.text(420.f,759.f,g_peer.port ? label : g_scan_status,font::regular,23,Color::accent);
    if(g_network_row==7)c.round_rect(395,784,1130,56,8,Color::hover);
    c.text(420.f,821.f,"Discover advertised SMB / FTP servers",font::medium,25,Color::text);
    c.text(410.f,872.f,"smb2://server/share   or   ftp://server:port/folder",font::regular,22,Color::muted);
    c.text(410.f,907.f,"Cross edit / open    Circle back    Login details are saved on this title",font::regular,21,Color::muted);
}

void draw_service_discovery(screen::Canvas &c) noexcept
{
    c.rect(0,90,screen::width,918,Color::bg,225);
    c.round_rect(360,210,1200,720,18,Color::surface2);
    c.text(410.f,270.f,"SMB / FTP discovery",font::semibold,36,Color::text);
    c.text(410.f,320.f,g_service_scan.active()?"Seeking DNS-SD advertisements…":g_service_scan.failed()?"Discovery unavailable. Triangle retry":g_service_scan.count()?"Advertised, not yet authenticated or connected":"No advertisements found; manual address remains available",font::regular,24,Color::muted);
    const int first=std::max(0,g_service_row-6);
    for(int i=first;i<g_service_scan.count()&&i<first+7;++i){
        const auto &service=g_service_scan.result(i);const int y=355+(i-first)*62;
        if(i==g_service_row)c.round_rect(395,y,1130,56,8,Color::hover);
        char label[160],shown[160];std::snprintf(label,sizeof label,"%s  %s  %s:%u",service.protocol==network::ServiceProtocol::smb?"SMB":"FTP",service.name,service.host,service.port);
        c.text(420.f,float(y+37),fit(label,1060,shown,sizeof shown,font::regular,25),font::regular,25,Color::text);
    }
    c.text(410.f,825.f,"Cross select (SMB: enter share name)    Triangle retry    Circle back",font::regular,22,Color::muted);
    c.text(410.f,862.f,"Only IPv4 mDNS-advertised services. Other servers can be added manually.",font::regular,22,Color::muted);
}

void draw_network_login(screen::Canvas &c) noexcept {
    c.rect(0,0,screen::width,screen::height,Color::bg,190);
    c.round_rect(420,275,1080,510,8,Color::surface2);
    c.text(560.f,340.f,!strncmp(g_login_draft.url,"ftp:",4)?"FTP Client":"SMB Client",font::semibold,30,Color::text);
    c.text(560.f,380.f,"Login",font::regular,25,Color::text);
    const bool smb=!strncmp(g_login_draft.url,"smb2:",5);
    const int fields=smb?3:2;
    for(int row=0;row<fields;++row) {
        const int y=405+row*58;
        const char *label=row==0?"Username":row==1?"Password":"Domain";
        const char *value=row==0?g_login_draft.user:row==1?(g_login_draft.password[0]?"********":""):g_login_draft.domain;
        c.text(460.f,float(y+34),label,font::regular,24,Color::text);
        c.rect(660,y,770,46,row==g_login_row?Color::hover:Color::bg);
        c.text(680.f,float(y+33),value,font::regular,23,Color::text);
    }
    const int remember_y=405+fields*58;
    if(g_login_row==3) c.round_rect(450,remember_y,980,45,5,Color::hover);
    c.text(460.f,float(remember_y+32),g_login_draft.remember?"[x] Remember me":"[ ] Remember me",font::regular,24,Color::text);
    for(int i=0;i<2;++i) {
        c.round_rect(740+i*220,705,190,52,5,g_login_row==i+4?Color::hover:Color::surface);
        c.text(float(785+i*220),740.f,i==0?"Ok":"Cancel",font::medium,25,Color::text);
    }
}

void draw_placeholder(screen::Canvas &c, Place place) noexcept
{
    const int idx = static_cast<int>(place);
    c.text(48.f, 160.f, place_name[idx], font::semibold, 40, Color::text);
    c.text(48.f, 208.f, place_blurb[idx], font::regular, 20, Color::muted);

    c.round_rect(48, 260, 1824, 680, 20, Color::surface2);
    c.text(80.f, 340.f, "Not in this build", font::semibold, 28, Color::accent);
    c.text(80.f, 400.f, "The previous repository claimed this feature was done.", font::regular, 22,
           Color::text);
    c.text(80.f, 444.f, "Those sources were stubs or a Go overlay that cannot boot on PS5.",
           font::regular, 22, Color::muted);
    c.text(80.f, 520.f, "Porting follows VLC for PS5: a native ShadowMount title, then",
           font::regular, 22, Color::muted);
    c.text(80.f, 564.f, "real libraries (FFmpeg, hardware decode, plugin host) one phase at a time.",
           font::regular, 22, Color::muted);
    c.text(80.f, 640.f, g_status, font::mono_medium, 20, Color::green);
}

void *load_plugin_page(void *userdata) noexcept
{
    auto &job = *static_cast<PluginJob *>(userdata);
    switch (job.action)
    {
    case PluginJob::Action::torrent:
    {
        const auto *url = plugins::remote_torrent_url(job.url);
        const bool magnet = url && !std::strncmp(url, "magnet:", 7);
        job.success = url && plugins::fetch_torrent(job.plugin, url);
        if (!job.success) copy_text(job.error, sizeof job.error, magnet ?
            "Could not resolve magnet via tracker" : "Could not fetch torrent descriptor");
    }
        break;
    case PluginJob::Action::page:
        job.success = plugins::open(job.plugin, job.url, job.page, job.error, sizeof job.error);
        break;
    case PluginJob::Action::repository:
    case PluginJob::Action::repository_refresh:
        job.success = plugins::repository(job.url, job.offset, job.page, job.error, sizeof job.error,
                                           job.action == PluginJob::Action::repository_refresh, job.category);
        break;
    case PluginJob::Action::install:
        job.success = plugins::install_remote(job.url, job.error, sizeof job.error);
        break;
    case PluginJob::Action::install_local:
        job.success = plugins::install(job.url, job.error, sizeof job.error);
        break;
    case PluginJob::Action::remove:
        job.success = plugins::uninstall(job.plugin, job.error, sizeof job.error);
        break;
    case PluginJob::Action::catalog:
        job.installed_count = plugins::catalog(job.installed);
        if (!job.installed_count)
        {
            struct stat st{};
            const int app = stat(MOVIAN_APP0 "/assets/plugins/host.js", &st) ? errno : 0;
            const int data = stat(MOVIAN_DOWNLOAD0, &st) ? errno : 0;
            if (app || data)
                snprintf(job.error, sizeof job.error, "Plugin catalog stat errno: app=%d data=%d", app, data);
        }
        job.success = true;
        break;
    case PluginJob::Action::login:
        job.success = plugins::kinozal_login(job.url, job.username, job.password, job.error, sizeof job.error);
        clear_login(job);
        break;
    }
    if (job.success && (job.action == PluginJob::Action::install ||
                        job.action == PluginJob::Action::install_local || job.action == PluginJob::Action::remove))
        job.installed_count = plugins::catalog(job.installed);
    job.ready.store(true, std::memory_order_release);
    return nullptr;
}

void open_plugin_job(PluginJob::Action action, const char *url, bool replace = false,
                     unsigned offset = 0, const plugins::Plugin *source = nullptr) noexcept
{
    auto &job = g_plugin_job;
    if (action == PluginJob::Action::torrent && g_torrent_job.busy)
    {
        screen::notify("Wait for the current torrent to finish");
        return;
    }
    const int target = g_plugin_depth - (replace ? 1 : 0);
    if (job.busy || target < 0 || target >= plugin_page_limit)
    {
        char line[96];
        snprintf(line, sizeof line, "v73 plugin-job skipped busy=%d target=%d action=%d",
                 job.busy ? 1 : 0, target, static_cast<int>(action));
        append_log(line);
        return;
    }
    job.plugin = source ? *source : action == PluginJob::Action::remove ? g_detail_plugin : g_installed_plugins[g_active_plugin];
    job.action = action;
    job.dismissed = false;
    job.offset = offset;
    job.category = static_cast<plugins::Category>(g_repo_category);
    copy_text(job.url, sizeof job.url, url ? url : "");
    job.error[0] = 0;
    job.target = target;
    job.ready.store(false, std::memory_order_relaxed);
    pthread_attr_t attr;
    if (pthread_attr_init(&attr))
    {
        screen::notify("Could not start plugin");
        return;
    }
    pthread_attr_setstacksize(&attr, 512 * 1024);
    job.busy = pthread_create(&job.thread, &attr, load_plugin_page, &job) == 0;
    pthread_attr_destroy(&attr);
    if (!job.busy)
    {
        if (action == PluginJob::Action::catalog)
            g_plugin_catalog_loaded = true;
        screen::notify("Could not start plugin");
    }
    else if (action == PluginJob::Action::catalog)
        append_log("v59 plugin catalog started");
}

void open_plugin_page(const char *url, bool replace = false) noexcept
{
    open_plugin_job(PluginJob::Action::page, url, replace);
}

void apply_installed_catalog(const PluginJob &job) noexcept
{
    const bool zip_selected = g_plugin_catalog_selection == g_installed_count + 1;
    char selected[64]{}, active[64]{};
    if (g_plugin_catalog_selection > 0 && g_plugin_catalog_selection <= g_installed_count)
        copy_text(selected, sizeof selected, g_installed_plugins[g_plugin_catalog_selection - 1].id);
    if (g_active_plugin < g_installed_count)
        copy_text(active, sizeof active, g_installed_plugins[g_active_plugin].id);
    g_installed_count = job.installed_count;
    g_plugin_catalog_selection = zip_selected ? g_installed_count + 1 : 0;
    g_active_plugin = 0;
    for (int i = 0; i < g_installed_count; ++i)
    {
        g_installed_plugins[i] = job.installed[i];
        if (*selected && !std::strcmp(selected, job.installed[i].id)) g_plugin_catalog_selection = i + 1;
        if (*active && !std::strcmp(active, job.installed[i].id)) g_active_plugin = i;
    }
    g_plugin_catalog_loaded = true;
}

bool finish_plugin_page() noexcept
{
    auto &job = g_plugin_job;
    if (!job.busy || !job.ready.load(std::memory_order_acquire))
        return false;
    pthread_join(job.thread, nullptr);
    job.busy = false;
    if (job.action == PluginJob::Action::catalog)
    {
        apply_installed_catalog(job);
        if (*job.error) screen::notify(job.error);
        char event[64];
        snprintf(event, sizeof event, "v59 plugin catalog ready count=%d", g_installed_count);
        append_log(event);
    }
    else if (job.dismissed && job.action != PluginJob::Action::install &&
             job.action != PluginJob::Action::install_local && job.action != PluginJob::Action::remove)
    {
        append_log("v59 dismissed plugin page result");
    }
    else if (!job.success)
    {
        screen::notify(job.error);
        append_log(job.error);
    }
    else if (job.action == PluginJob::Action::install ||
             job.action == PluginJob::Action::install_local)
    {
        apply_installed_catalog(job);
        screen::notify("Plugin installed");
        append_log(job.action == PluginJob::Action::install ? "v59 installed repository plugin"
                                                           : "v59 installed local plugin ZIP");
    }
    else if (job.action == PluginJob::Action::remove)
    {
        // Keep bounded metadata/status for an already-open native remote popup.
        // Its reference must never be recycled to a different installed plugin.
        int retained=0;
        while(retained<g_removed_count && std::strcmp(g_removed_plugins[retained].id,job.plugin.id)) ++retained;
        if(retained==plugins::max_installed) retained=0;
        g_removed_plugins[retained]=job.plugin;
        g_removed_count=std::min(plugins::max_installed,std::max(g_removed_count,retained+1));
        apply_installed_catalog(job);
        g_plugin_depth = 0;
        for (auto &page : g_plugin_pages) page = {};
        for (auto &url : g_plugin_page_urls) url[0] = 0;
        std::memset(g_plugin_selection, 0, sizeof g_plugin_selection);
        image::unload(g_plugin_artwork);
        g_artwork_url[0] = g_artwork_plugin[0] = 0;
        g_detail_plugin = {};
        g_overlay = Overlay::none;
        screen::notify("Plugin uninstalled");
        append_log("Plugin package and private settings/stores removed");
    }
    else if (job.action == PluginJob::Action::torrent)
    {
        char path[384];
        if (!g_torrent_job.busy && plugins::torrent_path(job.plugin, path, sizeof path))
        {
            // The plugin reuses a descriptor path across different releases.
            if (!std::strcmp(g_torrent_job.descriptor, path)) g_torrent_job.descriptor[0] = 0;
            const bool video = !std::strncmp(job.url, "torrent:video:", 14);
            if (open_torrent_action(path, video) && video)
                append_log("Plugin remote torrent:video: started");
        }
    }
    else if (job.action == PluginJob::Action::login)
    {
        screen::notify("Signed in to KinoZal.TV for this session");
        append_log("v59 KinoZal.TV signed in");
    }
    else
    {
        if (job.target >= g_plugin_depth ||
            (job.action == PluginJob::Action::page &&
             std::strcmp(job.url, g_plugin_page_urls[job.target])))
            g_plugin_selection[job.target] = 0;
        g_plugin_pages[job.target] = job.page;
        g_plugin_page_repo[job.target] = job.action == PluginJob::Action::repository ||
                                         job.action == PluginJob::Action::repository_refresh;
        g_plugin_repo_offset[job.target] = job.offset;
        copy_text(g_plugin_page_urls[job.target], sizeof g_plugin_page_urls[job.target], job.url);
        g_plugin_depth = job.target + 1;
        if (g_plugin_selection[job.target] >= job.page.count)
            g_plugin_selection[job.target] = 0;
        int remote = 0;
        for (int i = 0; i < job.page.count; ++i)
            if (plugins::remote_torrent_url(job.page.items[i].url)) ++remote;
        char event[96];
        snprintf(event, sizeof event, "Plugin page depth=%d rows=%d selected=%d remote_torrents=%d",
                 g_plugin_depth, job.page.count, job.page.count ? g_plugin_selection[job.target] + 1 : 0, remote);
        append_log(event);
        if (job.action == PluginJob::Action::repository ||
            job.action == PluginJob::Action::repository_refresh)
            append_log("v59 repository page ready");
    }
    return true;
}

void *load_plugin_artwork(void *data) noexcept
{
    auto &job = *static_cast<ArtworkJob *>(data);
    plugins::artwork(job.plugin, job.url, job.result);
    job.ready.store(true, std::memory_order_release);
    return nullptr;
}

const plugins::Plugin *selected_installed() noexcept
{
    if (g_place != Place::plugins || g_plugin_import || g_repo_categories || g_plugin_depth != 0 ||
        g_plugin_catalog_selection < 1 || g_plugin_catalog_selection > g_installed_count)
        return nullptr;
    return &g_installed_plugins[g_plugin_catalog_selection - 1];
}

const plugins::Plugin &artwork_owner() noexcept
{
    static const plugins::Plugin empty{};
    if (g_overlay == Overlay::plugin_details)
        return g_plugin_detail == PluginDetail::repository ? empty : g_detail_plugin;
    if (const auto *plugin = selected_installed()) return *plugin;
    if (g_place == Place::plugins && g_plugin_depth > 0 && !g_plugin_page_repo[g_plugin_depth - 1])
        return g_installed_plugins[g_active_plugin];
    return empty;
}

const char *selected_plugin_icon() noexcept
{
    if (g_overlay == Overlay::plugin_details)
        return g_plugin_detail == PluginDetail::repository ? g_detail_item.icon : g_detail_plugin.icon;
    if (const auto *plugin = selected_installed()) return plugin->icon;
    if (g_place != Place::plugins || g_plugin_import || g_plugin_depth <= 0)
        return "";
    const auto &page = g_plugin_pages[g_plugin_depth - 1];
    return page.count ? page.items[g_plugin_selection[g_plugin_depth - 1]].icon : "";
}

bool update_plugin_artwork(unsigned pressed) noexcept
{
    auto &job = g_artwork_job;
    const char *wanted = selected_plugin_icon();
    const auto &plugin = artwork_owner();
    bool dirty = false;
    if (job.busy && job.ready.load(std::memory_order_acquire))
    {
        pthread_join(job.thread, nullptr);
        job.busy = false;
        image::unload(g_plugin_artwork);
        if (!std::strcmp(wanted, job.url) && !std::strcmp(plugin.id, job.plugin.id))
        {
            append_log(job.result.loaded() ? "v59 plugin artwork decoded" : "v59 plugin artwork unavailable");
            g_plugin_artwork = job.result;
            job.result = {};
            copy_text(g_artwork_url, sizeof g_artwork_url, wanted);
            copy_text(g_artwork_plugin, sizeof g_artwork_plugin, plugin.id);
        }
        image::unload(job.result);
        dirty = true;
    }
    if (pressed)
        g_artwork_idle = screen::now_ms();
    if (!job.busy && !g_plugin_job.busy && *wanted && screen::now_ms() - g_artwork_idle >= 250 &&
        (std::strcmp(wanted, g_artwork_url) || std::strcmp(plugin.id, g_artwork_plugin)))
    {
        job.plugin = plugin;
        copy_text(job.url, sizeof job.url, wanted);
        job.ready.store(false, std::memory_order_relaxed);
        pthread_attr_t attr;
        if (pthread_attr_init(&attr) == 0)
        {
            pthread_attr_setstacksize(&attr, 512 * 1024);
            job.busy = pthread_create(&job.thread, &attr, load_plugin_artwork, &job) == 0;
            pthread_attr_destroy(&attr);
        }
        if (!job.busy)
        {
            copy_text(g_artwork_url, sizeof g_artwork_url, wanted);
            copy_text(g_artwork_plugin, sizeof g_artwork_plugin, plugin.id);
        }
    }
    return dirty;
}

int scan_local_packages(const char *extension, fs::Entry *out, int capacity) noexcept
{
    constexpr const char *roots[] = {MOVIAN_DATA_DIR, MOVIAN_DOWNLOAD0};
    int total = 0;
    fs::Entry files[max_entries];
    for (const char *root : roots)
    {
        int count = 0;
        fs::list_dir(root, files, max_entries, &count, nullptr, true);
        for (int i = 0; i < count && total < capacity; ++i)
        {
            const char *ext = std::strrchr(files[i].name, '.');
            if (ext && !strcasecmp(ext, extension) && files[i].kind != fs::Kind::directory)
                out[total++] = files[i];
        }
    }
    return total;
}

void scan_plugin_zips() noexcept
{
    g_plugin_zip_count = 0;
    if (!g_zip_depth)
    {
        g_plugin_zips[0] = {"Movian library", MOVIAN_DATA_DIR, fs::Kind::directory};
        g_plugin_zips[1] = {"Title data", MOVIAN_DOWNLOAD0, fs::Kind::directory};
        g_plugin_zips[2] = {"USB", "", fs::Kind::directory};
        copy_text(g_plugin_zips[2].path, sizeof g_plugin_zips[2].path, kUsb0);
        g_plugin_zip_count = 3;
        for (int i = 0; i < network::max_connections; ++i) {
            if (!network::config().connections[i].url[0]) continue;
            auto &entry = g_plugin_zips[g_plugin_zip_count++];
            entry = {};
            snprintf(entry.name, sizeof entry.name, "Server %d", i + 1);
            network::root_path(i, entry.path, sizeof entry.path);
            entry.kind = fs::Kind::directory;
        }
    }
    else
    {
        fs::list_directory(g_zip_stack[g_zip_depth].path, g_plugin_zips, max_entries, &g_plugin_zip_count,
                           nullptr, true, fs::SortOrder::filename, true, ".zip");
    }
    g_plugin_zip_selection = std::clamp(g_zip_stack[g_zip_depth].selection, 0, std::max(0, g_plugin_zip_count - 1));
}

void begin_zip_picker() noexcept
{
    g_zip_depth = 0;
    g_zip_stack[0].selection = 0;
    g_plugin_import = true;
    scan_plugin_zips();
}

bool open_zip_details(const char *path) noexcept
{
    if (network::is_path(path)) return begin_file_inspection(path, true);
    if (!plugins::inspect_package(path, g_detail_plugin))
    {
        menu_info("Plugin package", "This ZIP has no supported Movian plugin manifest.");
        return false;
    }
    g_plugin_detail = PluginDetail::local;
    g_plugin_detail_row = 0;
    g_overlay = Overlay::plugin_details;
    return true;
}

void run_plugin_detail(const MenuEntry &entry) noexcept
{
    if (entry.id == MenuAction::plugin_remove)
    {
        if (g_plugin_job.busy) return;
        const auto *installed = detail_installed();
        if (!installed || !plugins::removable(*installed)) return;
        g_detail_plugin = *installed;
        g_overlay = Overlay::none;
        // Removal is not a navigation push, even from a full repository stack.
        open_plugin_job(PluginJob::Action::remove, nullptr, g_plugin_depth > 0);
    }
    else if (entry.id == MenuAction::plugin_open || entry.id == MenuAction::plugin_settings)
    {
        g_overlay = Overlay::none;
        open_plugin_page(entry.id == MenuAction::plugin_settings ? "#settings" : nullptr);
    }
    else if (entry.id == MenuAction::plugin_install)
    {
        if (g_plugin_job.busy) return;
        g_overlay = Overlay::none;
        if (g_plugin_detail == PluginDetail::local)
            open_plugin_job(PluginJob::Action::install_local, g_detail_plugin.archive);
        else
            open_plugin_job(PluginJob::Action::install, g_detail_item.url, true);
    }
    else
        menu_info(entry.label, "This plugin action is planned for a later PS5 build.");
}

void move_plugin_selection(unsigned pressed, int &selected, int count) noexcept
{
    if (count <= 0)
        return;
    if (pressed & pad::up)
        selected=navigation::step_index(selected,-1,count,settings::get().wrap_lists);
    if (pressed & pad::down)
        selected=navigation::step_index(selected,1,count,settings::get().wrap_lists);
}

void update_plugins(unsigned pressed) noexcept
{
    if (pressed & pad::cross)
    {
        char line[128];
        snprintf(line, sizeof line, "v73 cross enter depth=%d busy=%d import=%d categories=%d",
                 g_plugin_depth, g_plugin_job.busy ? 1 : 0, g_plugin_import ? 1 : 0,
                 g_repo_categories ? 1 : 0);
        append_log(line);
    }
    if (g_plugin_job.busy && (pressed & pad::circle) && !g_plugin_job.dismissed)
    {
        g_plugin_job.dismissed = true;
        if (g_plugin_job.action == PluginJob::Action::catalog)
            g_place = Place::home;
        return;
    }
    if (pressed & pad::circle)
    {
        if (g_plugin_import && g_zip_depth > 0)
        {
            --g_zip_depth;
            scan_plugin_zips();
        }
        else if (g_plugin_import)
            g_plugin_import = false;
        else if (g_plugin_depth > 0)
            --g_plugin_depth;
        else if (g_repo_categories)
            g_repo_categories = false;
        else
            g_place = Place::home;
        return;
    }
    if (g_plugin_job.busy)
        return;
    if (!g_plugin_catalog_loaded && g_plugin_depth == 0 && !g_plugin_import && !g_repo_categories)
    {
        open_plugin_job(PluginJob::Action::catalog, nullptr);
        return;
    }
    if (g_plugin_import)
    {
        if (pressed & pad::triangle) scan_plugin_zips();
        move_plugin_selection(pressed, g_plugin_zip_selection, g_plugin_zip_count);
        g_zip_stack[g_zip_depth].selection = g_plugin_zip_selection;
        if (g_plugin_zip_count && (pressed & pad::cross))
        {
            const auto &entry = g_plugin_zips[g_plugin_zip_selection];
            if (entry.kind == fs::Kind::directory)
            {
                if (g_zip_depth + 1 == max_depth) screen::notify("Folder nesting limit reached");
                else
                {
                    ++g_zip_depth;
                    copy_text(g_zip_stack[g_zip_depth].path, sizeof g_zip_stack[g_zip_depth].path, entry.path);
                    g_zip_stack[g_zip_depth].selection = 0;
                    scan_plugin_zips();
                }
            }
            else open_zip_details(entry.path);
        }
        return;
    }
    if (g_plugin_depth == 0)
    {
        if (g_repo_categories)
        {
            const int last = static_cast<int>(std::size(plugins::category_names)) - 1;
            if ((pressed & pad::left) && g_repo_category % repo_columns) --g_repo_category;
            if ((pressed & pad::right) && g_repo_category % repo_columns < repo_columns - 1)
                g_repo_category = std::min(last, g_repo_category + 1);
            if ((pressed & pad::up) && g_repo_category >= repo_columns) g_repo_category -= repo_columns;
            if ((pressed & pad::down) && g_repo_category < repo_columns)
                g_repo_category = std::min(last, g_repo_category + repo_columns);
            if (pressed & pad::cross)
            {
                if (settings::repo_url()[0])
                    open_plugin_job(PluginJob::Action::repository, settings::repo_url());
                else
                    menu_info("Plugin repository", "Choose a repository in Settings → General.");
            }
            return;
        }
        move_plugin_selection(pressed, g_plugin_catalog_selection, g_installed_count + 2);
        if (pressed & pad::triangle)
            begin_zip_picker();
        else if (pressed & (pad::cross | pad::square | pad::r3))
        {
            if (g_plugin_catalog_selection == 0 && (pressed & pad::cross))
                g_repo_categories = true;
            else if (g_plugin_catalog_selection == g_installed_count + 1 && (pressed & pad::cross))
                begin_zip_picker();
            else if (const auto *plugin = selected_installed())
            {
                g_active_plugin = g_plugin_catalog_selection - 1;
                if (pressed & pad::square) open_plugin_page("#settings");
                else if (pressed & pad::r3) open_plugin_page(nullptr);
                else
                {
                    g_detail_plugin = *plugin;
                    g_plugin_detail = PluginDetail::installed;
                    g_plugin_detail_row = 0;
                    g_overlay = Overlay::plugin_details;
                }
            }
        }
        return;
    }
    const auto &page = g_plugin_pages[g_plugin_depth - 1];
    if (page.count == 0)
        return;
    int &selected = g_plugin_selection[g_plugin_depth - 1];
    move_plugin_selection(pressed, selected, page.count);
    if ((pressed & pad::triangle) && !strcmp(page.items[selected].type, "video"))
    {
        char request[sizeof page.items[selected].url];
        snprintf(request, sizeof request, "#hooks:video:%s", page.items[selected].title);
        open_plugin_page(request);
        return;
    }
    const bool repository = g_plugin_page_repo[g_plugin_depth - 1];
    if ((pressed & pad::square) && !repository)
    {
        open_plugin_page("#settings");
        return;
    }
    if (pressed & (repository ? pad::cross | pad::square : pad::cross))
    {
        const auto &item = page.items[selected];
        char cross_line[160];
        snprintf(cross_line, sizeof cross_line,
                 "v73 cross type=%.24s class=%s depth=%d row=%d busy=%d",
                 item.type, plugins::torrent_item_class(item.url), g_plugin_depth, selected + 1,
                 g_plugin_job.busy ? 1 : 0);
        append_log(cross_line);
        const char *branch = "other";
        if (!std::strcmp(item.type, "package"))
        {
            g_detail_item = item;
            g_plugin_detail = PluginDetail::repository;
            g_plugin_detail_row = 0;
            g_overlay = Overlay::plugin_details;
        }
        else if (!std::strcmp(item.type, "repo"))
            open_plugin_job(PluginJob::Action::repository, settings::repo_url(),
                            g_plugin_depth >= plugin_page_limit,
                            static_cast<unsigned>(strtoul(item.url, nullptr, 10)));
        else if (!std::strcmp(item.type, "repo-refresh"))
            open_plugin_job(PluginJob::Action::repository_refresh, settings::repo_url(), true,
                            g_plugin_repo_offset[g_plugin_depth - 1]);
        else if (!std::strcmp(item.type, "next"))
            open_plugin_page(item.url, true);
        else if (!std::strcmp(item.type, "torrent-file"))
        {
            char path[384];
            if (plugins::torrent_path(g_installed_plugins[g_active_plugin], path, sizeof path))
                open_torrent_descriptor(path);
        }
        else if (const auto prefix = std::strlen(g_installed_plugins[g_active_plugin].id);
                 prefix && !std::strncmp(item.url, g_installed_plugins[g_active_plugin].id, prefix) &&
                 !std::strncmp(item.url + prefix, ":torrent:", 9))
            open_plugin_page(item.url);
        else if (plugins::remote_torrent_url(item.url))
        {
            branch = "remote";
            open_plugin_job(PluginJob::Action::torrent, item.url, true);
        }
        else if (!std::strncmp(item.url, "torrent:", 8))
        {
            char resolved[sizeof item.url];
            char origin[264];
            // KinoZal.TV 0.1.3.10 stores a root-relative href after torrent:browse:.
            if (!std::strcmp(g_installed_plugins[g_active_plugin].id, "KinoZal.TV") &&
                plugins::kinozal_login_origin(origin) &&
                plugins::absolute_torrent_item(item.url, origin, resolved, sizeof resolved) &&
                plugins::remote_torrent_url(resolved))
            {
                branch = "join-ok";
                open_plugin_job(PluginJob::Action::torrent, resolved, true);
            }
            else
            {
                branch = "local";
                open_local_torrent_uri(item.url);
            }
        }
        else if (!std::strcmp(item.type, "directory") || !std::strcmp(item.type, "movie") ||
                 !std::strcmp(item.type, "hook") ||
                 (!std::strcmp(item.type, "video") &&
                  !std::strncmp(item.url, g_installed_plugins[g_active_plugin].id,
                                std::strlen(g_installed_plugins[g_active_plugin].id))))
        {
            branch = "page";
            open_plugin_page(item.url);
        }
        else if (!std::strcmp(item.type, "option") || !std::strcmp(item.type, "consent") ||
                 !std::strcmp(item.type, "page-option"))
        {
            if (plugins::set_option(g_installed_plugins[g_active_plugin], item.url))
                open_plugin_page(!std::strcmp(item.type, "option") ? "#settings" :
                                 !std::strcmp(item.type, "page-option") ? g_plugin_page_urls[g_plugin_depth - 1] :
                                 nullptr, true);
            else
                screen::notify("Could not save plugin setting");
        }
        else if (!std::strcmp(item.type, "search") && item.url[0])
        {
            if (keyboard::open(item.title, "Search", "", keyboard::max_length))
                copy_text(g_plugin_search_route, sizeof g_plugin_search_route, item.url);
            else
                screen::notify("Keyboard unavailable");
        }
        else if (!std::strcmp(item.type, "text"))
        {
            snprintf(g_plugin_text_key, sizeof g_plugin_text_key, "%.62s", item.url);
            const bool iptv_url=!std::strcmp(g_installed_plugins[g_active_plugin].id,"movian-ps5-samples")&&
                                !std::strcmp(g_plugin_text_key,"iptv_url=");
            if (!keyboard::open(item.title, iptv_url?"Direct HTTP(S), no credentials/query":"Enter a value",
                                item.detail,iptv_url?keyboard::max_length:60))
            {
                g_plugin_text_key[0] = 0;
                screen::notify("Keyboard unavailable");
            }
        }
        else if (!std::strcmp(item.type, "account") &&
                 !std::strcmp(g_installed_plugins[g_active_plugin].id, "KinoZal.TV"))
        {
            clear_login(g_plugin_job);
            char title[288];
            if (!plugins::kinozal_login_origin(g_login_origin))
            {
                append_log("KinoZal.TV sign-in target rejected");
                screen::notify("Select the KinoZal.TV domain and HTTPS in plugin settings");
            }
            else
            {
                snprintf(title, sizeof title, "Username for %s", g_login_origin);
                if (keyboard::open(title, "Username", "", 60))
                    g_login_input = LoginInput::username;
                else
                {
                    append_log("KinoZal.TV username keyboard did not open");
                    screen::notify("Keyboard unavailable");
                }
            }
        }
        else if (!std::strcmp(item.type,"stream"))
        {
            branch="stream";
            char why[128]{};
            if (player::open_remote(item.url,item.title,why,sizeof why)) {
                g_queue_n=0; g_auto_advanced=false; g_overlay=Overlay::none;
                screen::notify("Plugin video"); append_log("Plugin stream opened");
            } else {
                screen::notify(why[0]?why:"Plugin video unavailable");
                append_log("Plugin stream open failed"); // no URL or credentials
            }
        }
        else if (std::strcmp(item.type, "video") == 0 &&
                 std::strcmp(item.url, "file:///app0/assets/hevc-test.mp4") == 0)
            play_path(MOVIAN_APP0 "/assets/hevc-test.mp4", item.title, true);
        else
        {
            branch = "planned";
            menu_info(item.title, "This plugin action is planned for a later PS5 build.");
        }
        char branch_line[48];
        snprintf(branch_line, sizeof branch_line, "v73 cross-branch %s", branch);
        append_log(branch_line);
        if (!std::strcmp(item.type, "video") ||
            !std::strncmp(item.url, "torrent:", 8) ||
            !std::strncmp(item.url, "magnet:", 7))
        {
            char shown[64];
            snprintf(shown, sizeof shown, "v73 %s %s",
                     plugins::torrent_item_class(item.url), branch);
            screen::notify(shown);
            fprintf(stderr, "%s\n", shown);
            if (FILE *probe = fopen(MOVIAN_LOG_PATH, "a"))
                fclose(probe);
            else
            {
                char err_line[48];
                snprintf(err_line, sizeof err_line, "v73 log-open errno=%d", errno);
                append_log(err_line);
            }
        }
    }
}

constexpr auto shared_request = MOVIAN_APP0 "/movian-shared-test.request";

bool matches_shared_fixture(const char *path) noexcept
{
    auto *copy = std::fopen(path, "rb");
    if (!copy) return false;
    auto *source = std::fopen(MOVIAN_APP0 "/assets/hevc-test.mp4", "rb");
    unsigned char a[4096], b[4096];
    std::size_t matched = 0;
    while (source)
    {
        const auto n = std::fread(a, 1, sizeof a, source);
        if (std::fread(b, 1, sizeof b, copy) != n || !n || std::memcmp(a, b, n)) break;
        matched += n;
    }
    const bool ok = matched == 2640741 && source && std::feof(source) && std::feof(copy) &&
                    !std::ferror(source) && !std::ferror(copy);
    if (source) std::fclose(source);
    std::fclose(copy);
    return ok;
}

bool copy_shared_fixture(const torrent::VerifiedFile &stream) noexcept
{
    constexpr auto path = MOVIAN_DOWNLOAD0 "/movian-shared-copy.mp4";
    if (!stream.complete() || stream.size() != 2640741) return false;
    // Only retire a prior probe's exact fixture. Preserve any other existing file.
    if (matches_shared_fixture(path))
    {
        diagnostics::record("torrent", "prior shared copy matches packaged MP4");
        if (::unlink(path)) return false;
    }
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return false;
    unsigned char buffer[8192];
    std::uint64_t offset = 0;
    while (offset < stream.size())
    {
        std::size_t n = 0;
        if (stream.read(offset, buffer, sizeof buffer, n) != torrent::VerifiedFile::ReadResult::data ||
            !n || ::write(fd, buffer, n) != static_cast<ssize_t>(n)) break;
        offset += n;
    }
    const bool match = ::close(fd) == 0 && offset == stream.size() && matches_shared_fixture(path);
    return ::unlink(path) == 0 && match;
}

void *download_torrent(void *opaque) noexcept
{
    auto &job = *static_cast<TorrentJob *>(opaque);
    if (job.options.dht_test)
    {
        torrent::VerifiedFile control;
        const bool ok = torrent::download(MOVIAN_APP0 "/movian-dht-private.request", "", job.path,
            job.cancel, job.progress, job.error, sizeof job.error, control, job.storage, job.options);
        if (ok || std::strcmp(job.error, "No torrent peer supplied a verified piece"))
        {
            copy_text(job.error, sizeof job.error, "DHT private control failed");
            job.ok = false;
            job.ready.store(true, std::memory_order_release);
            return nullptr;
        }
        append_log("DHT private control finished without peers");
        job.error[0] = 0;
    }
    job.ok = torrent::download(job.descriptor, job.peer, job.path, job.cancel,
                               job.progress, job.error, sizeof job.error, job.stream, job.storage, job.options);
    if (job.options.dht_test && job.ok && !job.cancel)
        append_log("DHT trackerless RAM seek verified pieces 0 1 392 0");
    if (job.ok && !std::strcmp(job.descriptor, shared_request))
        diagnostics::record("torrent", "shared file index=%d copy_match=%d bytes=%llu",
                            job.options.file_index, copy_shared_fixture(job.stream),
                            static_cast<unsigned long long>(job.stream.size()));
    job.ready.store(true, std::memory_order_release);
    return nullptr;
}

void start_torrent_download(const char *peer, torrent::CacheProbe probe = torrent::CacheProbe::none,
                            torrent::TrackerProtocols protocols = static_cast<torrent::TrackerProtocols>(
                                settings::get().torrent_tracker_protocols),
                            torrent::RetrackersMode test_mode = torrent::RetrackersMode::original,
                            int storage_override = -1) noexcept
{
    auto &job = g_torrent_job;
    if (g_torrent_metadata.stream_only && !settings::get().torrent_progressive)
    {
        screen::notify("Enable playback during download for this torrent");
        return;
    }
    copy_text(job.descriptor, sizeof job.descriptor, g_torrent_descriptor);
    copy_text(job.peer, sizeof job.peer, peer);
    job.ready = false;
    job.cancel = false;
    job.progress = 0;
    const auto &d = settings::get();
    job.storage = static_cast<torrent::CacheStorage>(d.torrent_cache_path);
    job.options = {{d.torrent_cache_mib, d.torrent_read_ahead, d.torrent_preload},
                   d.torrent_connections, d.torrent_requests, d.torrent_block_timeout,
                   static_cast<torrent::RetrackersMode>(d.torrent_retrackers),
                   protocols, probe, test_mode != torrent::RetrackersMode::original};
    if (!std::strcmp(job.descriptor, MOVIAN_APP0 "/movian-dht-test.request"))
    {
        job.options = {};
        job.options.probe = torrent::CacheProbe::seek;
        job.options.dht_test = true;
        job.storage = torrent::CacheStorage::ram;
    }
    job.options.file_index = g_torrent_selected;
    if (job.options.retracker_test) job.options.retrackers = test_mode;
    // Job-only location probe. Do not write settings.txt.
    if (storage_override >= 0)
        job.storage = static_cast<torrent::CacheStorage>(storage_override);
    diagnostics::record("torrent", "start cache=%d source=%s protocols=%u connections=%u requests=%u",
                        static_cast<int>(job.storage), job.options.dht_test ? "DHT fixture" : peer[0] ? "direct peer" : "tracker",
                        static_cast<unsigned>(protocols), d.torrent_connections, d.torrent_requests);
    diagnostics::record("torrent", "cache budget_mib=%u ahead_percent=%u preload_percent=%d timeout_seconds=%u",
                        d.torrent_cache_mib, d.torrent_read_ahead, d.torrent_preload, d.torrent_block_timeout);
    job.playback_attempted = false;
    job.playback_started = false;
    job.stream.reset();
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) == 0)
    {
        pthread_attr_setstacksize(&attr, 512 * 1024);
        job.busy = pthread_create(&job.thread, &attr, download_torrent, &job) == 0;
        pthread_attr_destroy(&attr);
    }
    if (job.busy)
        append_log(job.options.dht_test ? "DHT fixture started without trackers" :
                   peer[0] ? "v59 direct peer transfer started" : "v59 tracker discovery started");
    else
        screen::notify("Could not start peer download");
}

bool play_selected_torrent() noexcept
{
    const auto &file = g_torrent_metadata.files[g_torrent_selected];
    char path[384];
    if (g_torrent_job.stream.complete() && g_torrent_job.options.file_index == g_torrent_selected &&
        !std::strcmp(g_torrent_job.descriptor, g_torrent_descriptor))
        return play_path(g_torrent_job.path, file.path, true, &g_torrent_job.stream);
    else if (!network::is_path(g_torrent_descriptor) &&
        (torrent::local_path(g_torrent_descriptor, file, path) ||
         (g_torrent_metadata.count == 1 && g_torrent_metadata.direct_peer && torrent::cached_path(g_torrent_descriptor, path))))
        return play_path(path, file.path, false);
    else if (g_torrent_metadata.direct_peer && settings::get().torrent_trackers)
    {
        start_torrent_download("");
        return g_torrent_job.busy;
    }
    else if (g_torrent_metadata.direct_peer)
        screen::notify("Local media unavailable. Press Square to enter a peer.");
    else
        screen::notify("Local media unavailable. This torrent needs swarm streaming.");
    return false;
}

// The optional loopback descriptor exercises the normal tracker worker and
// player. Never change the user's cache or tracker settings for this test.
std::uint64_t diagnostics_deadline = 0;
bool diagnostics_seek_sent = false;
bool magnet_probe_pending = false;
bool feature_return_sent = false;

// Require a separately staged copy of the exact LAN descriptor. A plugin
// alone must never be able to enable diagnostics or seek on the user's behalf.
bool plugin_picker_probe() noexcept
{
    if (g_torrent_selected != 1 || g_torrent_metadata.count != 3 ||
        std::strcmp(g_torrent_metadata.files[1].path, "shared/seeded.mp4") ||
        std::strcmp(g_torrent_descriptor, MOVIAN_DOWNLOAD0 "/plugins-v23/RuTor.org.torrent"))
        return false;
    std::size_t expected_size = 0, actual_size = 0;
    auto *expected = input::read_bounded(MOVIAN_APP0 "/movian-picker-test.request", 1024, expected_size);
    if (!expected) return false;
    auto *actual = input::read_bounded(g_torrent_descriptor, 1024, actual_size);
    const bool match = actual && expected_size && actual_size == expected_size &&
                       !std::memcmp(expected, actual, actual_size);
    std::free(expected);
    std::free(actual);
    return match;
}

void update_seeded_diagnostics() noexcept
{
    if (!diagnostics_deadline) return;
    if (settings::get().remote_diagnostics || screen::now_ms() >= diagnostics_deadline)
    {
        diagnostics_deadline = 0;
        diagnostics::set_torrent_categories(diagnostics::normal_categories);
        // A user enabling diagnostics during the test takes ownership.
        if (settings::get().remote_diagnostics) return;
        diagnostics::enable(false);
        append_log("Seeded diagnostics disabled");
        return;
    }
    if (!std::strcmp(g_torrent_job.descriptor, MOVIAN_FEATURE_REQUEST))
    {
        if (!g_torrent_job.playback_started || !avdec::progressive() || !avdec::seekable()) return;
        const double pts = player::time();
        if (!diagnostics_seek_sent && pts >= 3.0)
        {
            diagnostics_seek_sent = true;
            diagnostics::record("feature", "seek from=%d to=20", static_cast<int>(pts));
            avdec::seek(20.0);
        }
        else if (diagnostics_seek_sent && !feature_return_sent && pts >= 23.0)
        {
            feature_return_sent = true;
            diagnostics::record("feature", "seek from=%d to=1", static_cast<int>(pts));
            avdec::seek(1.0);
        }
        return;
    }
    // Only the diagnostics fixture requests a seek. Cache probes need sequential playback.
    if (g_torrent_job.options.probe == torrent::CacheProbe::none &&
        !diagnostics_seek_sent && g_torrent_job.playback_started &&
        avdec::progressive() && avdec::seekable() && player::time() >= 1.0)
    {
        diagnostics_seek_sent = true;
        avdec::seek(3.0);
    }
}

bool bridge_request(const char *, std::size_t, char *, std::uint16_t &) noexcept;

constexpr struct ListFixture {
    const char *path;
    const char *scheme;
} list_fixtures[] = {
    {MOVIAN_APP0 "/movian-browse-test.torrent", "torrent:browse:"},
    {MOVIAN_APP0 "/movian-uri-test.torrent", "torrent:"},
    {MOVIAN_APP0 "/movian-list-test.torrent", nullptr},
};

bool is_list_fixture(const char *path) noexcept
{
    for (const auto &fixture : list_fixtures)
        if (!std::strcmp(path, fixture.path))
            return true;
    return false;
}

bool probe_metainfo_plugin(const char *archive, const char *id) noexcept
{
    plugins::Plugin plugin{};
    plugins::Page page{};
    char error[160]{}, path[384];
    char route[64];
    std::snprintf(route, sizeof route, "%s:open", id);
    if (!plugins::inspect_package(archive, plugin) || std::strcmp(plugin.id, id) ||
        !plugins::open(plugin, route, page, error, sizeof error))
        return false;
    const bool paged = !std::strcmp(id, "movian-paged-test");
    if (paged)
    {
        for (int window = 0; window < 2; ++window)
        {
            if (page.count != 16 || std::strcmp(page.items[15].type, "next")) return false;
            for (int row = 0; row < 15; ++row)
            {
                char expected[32];
                std::snprintf(expected, sizeof expected, "folder:%d", window * 15 + row);
                if (std::strcmp(page.items[row].url, expected)) return false;
            }
            copy_text(route, sizeof route, page.items[15].url);
            if (!plugins::open(plugin, route, page, error, sizeof error)) return false;
        }
    }
    if (page.count != (paged ? 2 : 1) || (paged && std::strcmp(page.items[0].url, "folder:30")))
        return false;
    const auto &item = page.items[page.count - 1];
    if (!std::strcmp(id, "movian-magnet-test"))
    {
        if (std::strcmp(item.url, "magnet:?xt=urn:btih:a5563dc336978e0e2195a4ee313a7e6259b4df75"
                                  "&tr=http%3A%2F%2F192.0.2.115%3A48646%2Fannounce"))
            return false;
        open_plugin_job(PluginJob::Action::torrent, item.url, false, 0, &plugin);
        magnet_probe_pending = g_plugin_job.busy;
        return g_plugin_job.busy;
    }
    if (!std::strcmp(id, "movian-remote-video-test"))
    {
        if (std::strcmp(item.url, "torrent:video:http://192.0.2.115:48645/shared.torrent"))
            return false;
        if (!settings::get().remote_diagnostics && diagnostics::enable(true))
            diagnostics_deadline = screen::now_ms() + 12000;
        open_plugin_job(PluginJob::Action::torrent, item.url, false, 0, &plugin);
        return g_plugin_job.busy;
    }
    if (!std::strcmp(id, "movian-remote-test"))
    {
        const auto *url = plugins::remote_torrent_url(item.url);
        if (!url || std::strcmp(url, "http://192.0.2.115:48645/shared.torrent") ||
            !plugins::fetch_torrent(plugin, url)) return false;
    }
    else if (std::strcmp(item.type, "torrent-file") || std::strcmp(item.url, "#torrent-file"))
        return false;
    return plugins::torrent_path(plugin, path, sizeof path) &&
           open_torrent_descriptor(path) && g_torrent_metadata.count == 3 &&
           !std::strcmp(g_torrent_metadata.files[1].path, "shared/seeded.mp4");
}

void start_seeded_playback_test() noexcept
{
    constexpr auto dht = MOVIAN_APP0 "/movian-dht-test.request";
    if (auto *file = std::fopen(dht, "rb"))
    {
        std::fclose(file);
        copy_text(g_torrent_descriptor, sizeof g_torrent_descriptor, dht);
        start_torrent_download("");
        g_torrent_descriptor[0] = 0;
        return;
    }
    if (auto *file = std::fopen(MOVIAN_APP0 "/movian-magnet-test.request", "rb"))
    {
        std::fclose(file);
        constexpr auto uri = "magnet:?xt=urn:btih:2c78cbda5d3ed7020a73de701b549d792a45db6a";
        constexpr auto peer = "192.0.2.115:48645";
        torrent::Metadata files{};
        // The controlled peer sends a modified name first, then the original info.
        const bool rejected = !torrent::resolve_magnet(uri, peer, files);
        const bool match = torrent::resolve_magnet(uri, peer, files) && files.count == 3 &&
            !std::strcmp(files.files[0].path, "shared/a.txt") && files.files[0].size == 37 &&
            !std::strcmp(files.files[1].path, "shared/seeded.mp4") && files.files[1].size == 2640741 &&
            !std::strcmp(files.files[2].path, "shared/z.txt") && files.files[2].size == 19;
        append_log(rejected && match ? "magnet single-piece rejection and file list passed" :
                                       "magnet single-piece mismatch");
        constexpr auto multi = "magnet:?xt=urn:btih:a5563dc336978e0e2195a4ee313a7e6259b4df75";
        const bool corrupt = !torrent::resolve_magnet(multi, peer, files);
        const bool valid = torrent::resolve_magnet(multi, peer, files) && files.count == 3 &&
            !std::strcmp(files.files[1].path, "shared/seeded.mp4") && files.files[1].size == 2640741;
        append_log(corrupt && valid ? "magnet three-piece rejection and file list passed" :
                                      "magnet three-piece mismatch");
        constexpr auto tracked = "magnet:?xt=urn:btih:a5563dc336978e0e2195a4ee313a7e6259b4df75"
                                 "&tr=http%3A%2F%2F192.0.2.115%3A48646%2Fannounce";
        const bool discovered = torrent::resolve_magnet(tracked, "", files) && files.count == 3 &&
            !std::strcmp(files.files[1].path, "shared/seeded.mp4") && files.files[1].size == 2640741;
        append_log(discovered ? "magnet tracker discovery and verified file list passed" :
                                "magnet tracker discovery mismatch");
        return;
    }
    for (const char *id : {"movian-magnet-test", "movian-remote-video-test", "movian-paged-test", "movian-remote-test", "movian-inline-test", "movian-fetch-test"})
    {
        char archive[128];
        std::snprintf(archive, sizeof archive, MOVIAN_APP0 "/%s.zip", id);
        if (auto *file = std::fopen(archive, "rb"))
        {
            std::fclose(file);
            char message[128];
            std::snprintf(message, sizeof message, "%s plugin %s", id,
                          probe_metainfo_plugin(archive, id) ?
                          (!std::strcmp(id, "movian-magnet-test") ? "queued magnet" :
                           !std::strcmp(id, "movian-remote-video-test") ? "queued video fetch" :
                           "route imported 3 rows, shared/seeded.mp4") : "fixture mismatch");
            append_log(message);
            return;
        }
    }
    if (auto *file = std::fopen(MOVIAN_APP0 "/movian-video-test.torrent", "rb"))
    {
        std::fclose(file);
        if (!settings::get().remote_diagnostics && diagnostics::enable(true))
            diagnostics_deadline = screen::now_ms() + 12000;
        const bool opened = open_local_torrent_uri("torrent:video:" MOVIAN_APP0 "/movian-video-test.torrent");
        const auto &m = g_torrent_metadata;
        const bool match = opened && m.count == 3 && g_torrent_selected == 1 &&
            !std::strcmp(m.files[1].path, "shared/seeded.mp4") && m.files[1].size == 2640741 &&
            g_torrent_job.busy && g_torrent_job.options.file_index == 1;
        append_log(match ? "torrent:video: started shared/seeded.mp4 row 2 of 3" :
                           "torrent:video: fixture mismatch");
        return;
    }
    for (const auto &fixture : list_fixtures)
    {
        auto *file = std::fopen(fixture.path, "rb");
        if (!file)
            continue;
        std::fclose(file);
        char uri[256];
        snprintf(uri, sizeof uri, "%s%s", fixture.scheme ? fixture.scheme : "", fixture.path);
        const bool opened = fixture.scheme ? open_local_torrent_uri(uri)
                                           : play_path(uri, "Local torrent", false);
        const auto &m = g_torrent_metadata;
        const bool match = opened && !std::strcmp(g_torrent_descriptor, fixture.path) &&
            g_place == Place::bittorrent && g_torrent_selected == 0 && m.count == 3 &&
            !std::strcmp(m.title, "shared") &&
            !std::strcmp(m.files[0].path, "shared/a.txt") && m.files[0].size == 37 &&
            !std::strcmp(m.files[1].path, "shared/seeded.mp4") && m.files[1].size == 2640741 &&
            !std::strcmp(m.files[2].path, "shared/z.txt") && m.files[2].size == 19;
        char line[96];
        snprintf(line, sizeof line, "%s list %s", fixture.scheme ? fixture.scheme : "local torrent",
                 match ? "matched 3 rows, selected=1" : "mismatch");
        append_log(line);
        return;
    }
    if (auto *feature = std::fopen(MOVIAN_FEATURE_REQUEST, "rb"))
    {
        std::fclose(feature);
        if (settings::get().remote_diagnostics || !settings::get().torrent_progressive ||
            !open_torrent_descriptor(MOVIAN_FEATURE_REQUEST) || g_torrent_metadata.count != 1 ||
            g_torrent_metadata.files[0].size != 19100857385ULL || !diagnostics::capture_file())
            return;
        diagnostics_deadline = screen::now_ms() + 180000;
        start_torrent_download("", torrent::CacheProbe::none, torrent::TrackerProtocols::tcp_udp,
                               torrent::RetrackersMode::original, static_cast<int>(torrent::CacheStorage::ram));
        return;
    }
    const char *request = MOVIAN_APP0 "/movian-upload-test.request";
    std::size_t length = 0;
    auto *data = input::read_bounded(request, 1024, length);
    auto probe = data ? torrent::CacheProbe::upload : torrent::CacheProbe::none;
    int storage_override = -1;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-torrent-diagnostics.request";
        data = input::read_bounded(request, 1024, length);
        if (data)
        {
            probe = torrent::CacheProbe::upload;
            storage_override = 1;
        }
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-ram-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data)
        {
            probe = torrent::CacheProbe::piece;
            storage_override = 0;
        }
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-internal-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data)
        {
            probe = torrent::CacheProbe::piece;
            storage_override = 1;
        }
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-usb-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data)
        {
            probe = torrent::CacheProbe::piece;
            storage_override = 2;
        }
    }
    bool budget_probe = false;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-budget-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) budget_probe = true;
    }
    bool tracker_list_probe = false;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-tracker-list-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) tracker_list_probe = true;
    }
    bool priority_probe = false;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-seek-priority-test.request";
        data = input::read_bounded(request, 1024, length);
        priority_probe = data != nullptr;
    }
    bool clear_probe = false;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-clear-cache-test.request";
        data = input::read_bounded(request, 1024, length);
        clear_probe = data != nullptr;
    }
    bool budgets_probe = false;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-budgets-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) budgets_probe = true;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-piece-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) probe = torrent::CacheProbe::piece;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-seek-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) probe = torrent::CacheProbe::seek;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-peers-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) probe = torrent::CacheProbe::peers;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-cache-stall-test.request";
        data = input::read_bounded(request, 1024, length);
        if (data) probe = torrent::CacheProbe::stall;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-diagnostics-test.request";
        data = input::read_bounded(request, 1024, length);
    }
    // Apply the protocol test to this job only, never to the saved profile.
    auto protocols = static_cast<torrent::TrackerProtocols>(settings::get().torrent_tracker_protocols);
    bool dual = false;
    if (!data)
    {
        for (auto mode : {torrent::TrackerProtocols::tcp, torrent::TrackerProtocols::udp,
                          torrent::TrackerProtocols::tcp_udp})
        {
            request = mode == torrent::TrackerProtocols::tcp ? MOVIAN_APP0 "/movian-tracker-tcp.request" :
                      mode == torrent::TrackerProtocols::udp ? MOVIAN_APP0 "/movian-tracker-udp.request" :
                                                              MOVIAN_APP0 "/movian-tracker-both.request";
            data = input::read_bounded(request, 1024, length);
            if (!data) continue;
            dual = true;
            protocols = mode;
            break;
        }
    }
    auto test_mode = torrent::RetrackersMode::original;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-retracker-add.request";
        data = input::read_bounded(request, 1024, length);
        if (data) test_mode = torrent::RetrackersMode::add;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-retracker-replace.request";
        data = input::read_bounded(request, 1024, length);
        if (data) test_mode = torrent::RetrackersMode::replace;
    }
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-retracker-remove.request";
        data = input::read_bounded(request, 1024, length);
        if (data) test_mode = torrent::RetrackersMode::remove;
    }
    const bool retracker_test = test_mode != torrent::RetrackersMode::original;
    if (retracker_test)
    {
        protocols = torrent::TrackerProtocols::tcp;
    }
    bool shared = false;
    if (!data)
    {
        request = shared_request;
        data = input::read_bounded(request, 1024, length);
        shared = data != nullptr;
    }
    const bool diagnostic_test = data != nullptr;
    if (!data)
    {
        request = MOVIAN_APP0 "/movian-playback-test.request";
        data = input::read_bounded(request, 1024, length);
    }
    if (!data) return;
    torrent::PeerInfo info;
    constexpr auto udp_url = "udp://127.0.0.1:48641/announce";
    const bool valid = torrent::peer_info(data, length, info, shared ? 1 : 0) && (info.private_torrent || retracker_test) &&
        info.tracker_count == (dual ? 2 : 1);
    const bool udp = valid && !std::strcmp(info.trackers[0], udp_url);
    const bool http = valid && !std::strcmp(info.trackers[0], "http://127.0.0.1:48641/announce");
    const bool fixture = (dual ? http && !std::strcmp(info.trackers[1], udp_url) : http || udp) &&
        (shared ? (http && !std::strcmp(info.file.path, "shared/seeded.mp4") &&
                   info.file_offset == 37 && info.file.size == 2640741 && info.total_size == 2640797) :
         (!std::strcmp(info.file.path, "seeded.mp4") && info.file.size == 2640741) ||
         (probe == torrent::CacheProbe::stall && !std::strcmp(info.file.path, "seeded.mkv") &&
          info.file.size > 10 * 262144 && info.file.size <= 11 * 262144)) &&
        info.piece_length == 262144;
    std::free(data);
    if (!fixture ||
        (storage_override < 0 &&
         settings::get().torrent_cache_path != static_cast<int>(torrent::CacheStorage::ram)) ||
        (!dual && protocols == (udp ? torrent::TrackerProtocols::tcp : torrent::TrackerProtocols::udp)))
    {
        append_log("Seeded playback skipped: requires loopback test descriptor, RAM and matching tracker protocol");
        return;
    }
    if (!open_torrent_descriptor(request)) return;
    if (shared)
    {
        if (g_torrent_metadata.count != 3) return;
        g_torrent_selected = 1;
        append_log("shared torrent selected seeded.mp4 row 2 of 3");
    }
    if (diagnostic_test)
    {
        if (settings::get().remote_diagnostics) return;
        auto *pair = input::read_bounded(MOVIAN_APP0 "/movian-diagnostics-peer.request", 64, length);
        char ip[16]{};
        std::uint16_t port = 0;
        const bool paired = pair && bridge_request(reinterpret_cast<const char *>(pair), length, ip, port) &&
            port == diagnostics::port && diagnostics::connect_test_client(ip);
        std::free(pair);
        if (!paired && !diagnostics::enable(true))
        {
            append_log("Seeded diagnostics skipped: requires diagnostics off and available");
            return;
        }
        if (probe == torrent::CacheProbe::upload && storage_override == 1)
            diagnostics::set_torrent_categories(diagnostics::all_categories);
        diagnostics_deadline = screen::now_ms() + 12000;
        append_log(paired ? "Seeded diagnostics pairing requested" :
                   diagnostics::lan_enabled() ? "Seeded diagnostics LAN 12020" :
                                               "Seeded diagnostics file fallback");
    }
    if (budget_probe)
    {
        append_log(torrent::probe_cache_budget() ? "cache budget probe passed" :
                                                    "cache budget probe failed");
        diagnostics_deadline = 0;
        diagnostics::enable(false);
        return;
    }
    if (tracker_list_probe)
    {
        append_log(torrent::probe_default_trackers() ? "default tracker probe passed" :
                                                        "default tracker probe failed");
        diagnostics_deadline = 0;
        diagnostics::enable(false);
        return;
    }
    if (priority_probe)
    {
        append_log(torrent::probe_seek_priority() ? "seek priority probe passed" : "seek priority probe failed");
        diagnostics_deadline = 0;
        diagnostics::enable(false);
        return;
    }
    if (clear_probe)
    {
        append_log(torrent::probe_clear_cache() ? "clear cache probe passed" : "clear cache probe failed");
        diagnostics_deadline = 0;
        diagnostics::enable(false);
        return;
    }
    if (budgets_probe)
    {
        append_log(torrent::probe_budgets() ? "budgets probe passed" : "budgets probe failed");
        diagnostics_deadline = 0;
        diagnostics::enable(false);
        return;
    }
    start_torrent_download("", probe, protocols, test_mode, storage_override);
}

bool finish_torrent_download() noexcept
{
    auto &job = g_torrent_job;
    if (!job.busy)
        return false;
    const bool in_torrent = g_place == Place::bittorrent && !player::active() &&
                            !std::strcmp(job.descriptor, g_torrent_descriptor);
    if (job.playback_started && job.stream.uses_cache() && !player::active())
        job.cancel = true;
    if (!job.ready.load(std::memory_order_acquire))
    {
        if (!in_torrent || job.playback_attempted || job.cancel || !settings::get().torrent_progressive ||
            !(job.stream.uses_cache() ? job.stream.can_start_mkv() : job.stream.can_start_mp4()))
            return false;
        job.playback_attempted = true;
        job.playback_started = play_path(job.path, g_torrent_metadata.count > 1 ? job.path : g_torrent_metadata.title, true, &job.stream);
        if (job.playback_started)
            append_log("v59 peer playback started before download completed");
        else if (job.stream.uses_cache())
            job.cancel = true;
        return true;
    }
    pthread_join(job.thread, nullptr);
    job.busy = false;
    const bool used_cache = job.stream.uses_cache();
    if ((!job.ok || used_cache) && !avdec::progressive())
        job.stream.reset();
    if (job.options.probe == torrent::CacheProbe::stall || (job.cancel && job.playback_started))
        diagnostics::record("torrent", "joined cancelled=%d cache=%d decoder=%d progressive=%d attempted=%d",
                            job.cancel.load(), job.stream.uses_cache(), avdec::active(),
                            avdec::progressive(), job.playback_attempted);
    if (!job.ok)
    {
        append_log(job.error);
        screen::notify(job.error);
        return true;
    }
    if (used_cache)
        return true;
    append_log("v59 direct peer verified download");
    if (in_torrent && !job.playback_started)
        play_path(job.path, g_torrent_metadata.count > 1 ? job.path : g_torrent_metadata.title, true, &job.stream);
    else
        screen::notify("Verified torrent ready");
    return true;
}

void update_torrents(unsigned pressed) noexcept
{
    if (g_torrent_job.busy && (pressed & pad::circle))
    {
        if (g_torrent_job.options.probe == torrent::CacheProbe::stall)
            diagnostics::record("torrent", "Circle cancel cache=%d decoder=%d",
                                g_torrent_job.stream.uses_cache(), avdec::active());
        g_torrent_job.cancel = true;
        return;
    }
    if (pressed & pad::circle)
    {
        if (g_torrent_descriptor[0])
        {
            g_torrent_descriptor[0] = 0;
            g_torrent_selected = 0;
        }
        else
            g_place = Place::home;
        return;
    }
    if (g_torrent_descriptor[0])
    {
        move_plugin_selection(pressed, g_torrent_selected, g_torrent_metadata.count);
        if ((pressed & (pad::up | pad::down)) && is_list_fixture(g_torrent_descriptor))
        {
            char line[96];
            snprintf(line, sizeof line, "local torrent selected=%d bytes=%llu", g_torrent_selected + 1,
                     static_cast<unsigned long long>(g_torrent_metadata.files[g_torrent_selected].size));
            append_log(line);
        }
        if (!g_torrent_job.busy && (pressed & (pad::square | pad::triangle)))
        {
            if (!g_torrent_metadata.direct_peer)
            {
                screen::notify("Torrent container, size or piece layout is unsupported");
                return;
            }
            char peer[sizeof g_torrent_job.peer]{};
            char sidecar[sizeof g_torrent_descriptor + 6];
            snprintf(sidecar, sizeof sidecar, "%s.peer", g_torrent_descriptor);
            if (auto *file = std::fopen(sidecar, "r"))
            {
                if (std::fgets(peer, sizeof peer, file))
                    peer[std::strcspn(peer, "\r\n")] = 0;
                std::fclose(file);
            }
            if (pressed & pad::triangle)
            {
                if (peer[0])
                    start_torrent_download(peer);
                else
                    screen::notify("No saved peer for this torrent. Press Cross to use its trackers.");
            }
            else
            {
                g_torrent_peer_input = keyboard::open("Direct BitTorrent peer", "IPv4:port", peer, 24);
                if (!g_torrent_peer_input)
                    screen::notify("Could not open the peer address keyboard");
            }
            return;
        }
        if (!g_torrent_job.busy && (pressed & pad::cross))
        {
            // Start the timed seek probe on Cross so picker dwell time is excluded.
            if ((magnet_probe_pending && !std::strcmp(g_torrent_descriptor,
                    MOVIAN_DOWNLOAD0 "/plugins-v23/movian-magnet-test.torrent")) || plugin_picker_probe())
            {
                magnet_probe_pending = false;
                if (!settings::get().remote_diagnostics && diagnostics::capture_file())
                {
                    diagnostics_seek_sent = false;
                    diagnostics_deadline = screen::now_ms() + 12000;
                }
            }
            play_selected_torrent();
        }
        return;
    }
    if (!g_torrent_scanned || (pressed & pad::triangle))
    {
        g_torrent_source_count = scan_local_packages(".torrent", g_torrent_sources, 24);
        g_torrent_scanned = true;
        g_torrent_selected = 0;
    }
    move_plugin_selection(pressed, g_torrent_selected, g_torrent_source_count);
    if (g_torrent_source_count && (pressed & pad::cross))
    {
        const auto &entry = g_torrent_sources[g_torrent_selected];
        open_torrent_descriptor(entry.path);
    }
}

void draw_plugin_row(screen::Canvas &c, int row, bool selected, const char *title,
                     const char *detail, const char *tag, int start = 245,
                     int width = 1820) noexcept;

void draw_torrents(screen::Canvas &c) noexcept
{
    c.text(48.f, 160.f, "BitTorrent", font::semibold, 40, Color::text);
    const bool viewing = g_torrent_descriptor[0];
    c.text(48.f, 214.f, viewing ? g_torrent_metadata.title : "Local torrent files",
           font::regular, 21, Color::muted);
    const int count = viewing ? g_torrent_metadata.count : g_torrent_source_count;
    const int first = g_torrent_selected < 7 ? 0 : g_torrent_selected - 6;
    for (int i = first; i < count && i < first + 7; ++i)
    {
        if (viewing)
        {
            const auto &file = g_torrent_metadata.files[i];
            char size[48];
            snprintf(size, sizeof size, "%llu bytes", static_cast<unsigned long long>(file.size));
            draw_plugin_row(c, i - first, i == g_torrent_selected, file.path, size, "Local");
        }
        else
            draw_plugin_row(c, i - first, i == g_torrent_selected, g_torrent_sources[i].name,
                            g_torrent_sources[i].path, "Torrent");
    }
    if (!count)
        c.text(76.f, 302.f, "No .torrent files in /data/movian or /download0",
               font::regular, 22, Color::muted);
    if (g_torrent_job.busy)
    {
        char progress[100];
        if (g_torrent_metadata.stream_only)
            copy_text(progress, sizeof progress, "Waiting for verified pieces     Circle  Cancel");
        else
            snprintf(progress, sizeof progress, "Download %u%% verified     Circle  Cancel",
                     g_torrent_job.progress.load(std::memory_order_relaxed));
        c.text(48.f, 930.f, progress, font::regular, 20, Color::muted);
        return;
    }
    c.text(48.f, 930.f, viewing ? "Cross  Play     Square  Enter peer     Triangle  Use saved peer     Circle  Back"
                               : "Cross  View files     Triangle  Refresh     Circle  Back",
           font::regular, 20, Color::muted);
}

bool reference_browser() noexcept
{
    return settings::get().reference_home && (g_place==Place::plugins || g_place==Place::videos);
}
void reference_browser_header(screen::Canvas &c,const char *title,const char *subtitle) noexcept
{
    char clock[24], shown[168];
    format_clock(clock,sizeof clock);
    settings_style::header(c,fit(title,1440,shown,sizeof shown,font::medium,40),clock);
    if(*subtitle)
        c.text(96.f,174.f,fit(subtitle,1720,shown,sizeof shown,font::regular,25),
               font::regular,25,Color::muted);
}

void draw_plugin_row(screen::Canvas &c, int row, bool selected,
                     const char *title, const char *detail, const char *tag,
                     int start, int width) noexcept
{
    const int y = start + 88 * row;
    if(reference_browser() && g_place==Place::plugins)
    {
        constexpr int left=96;
        const int right=std::min(1824,50+width);
        browser_style::row(c,left,y,right-left,80,selected);
        using Icon=browser_style::Icon;
        auto icon=Icon::plugin;
        if(!strcmp(tag,"Browse")) icon=Icon::search;
        else if(!strcmp(tag,"Folder") || !strcmp(tag,"directory")) icon=Icon::folder;
        else if(!strcmp(tag,"ZIP") || !strcmp(tag,"Local")) icon=Icon::package;
        else if(!strcmp(tag,"video")) icon=Icon::video;
        else if(!strcmp(tag,"audio")) icon=Icon::audio;
        browser_style::glyph(c,icon,145,y+40,selected?home_style::focus:home_style::backdrop,36);
        char shown[192];
        const int room=right-195-280;
        c.text(195.f,y+(*detail?33.f:50.f),fit(title,room,shown,sizeof shown,font::medium,30),
               font::medium,30,home_style::ink);
        if(*detail) c.text(195.f,y+63.f,fit(detail,room,shown,sizeof shown,font::regular,22),
                           font::regular,22,selected?home_style::ink:Color::muted);
        const auto *v=fit(tag,245,shown,sizeof shown,font::regular,25);
        c.text(right-22-screen::Canvas::text_width(v,font::regular,25),y+50.f,v,font::regular,25,home_style::ink);
        return;
    }
    c.rect(50, y, width, 80, selected ? Color::hover : Color::surface2);
    if (selected)
        c.rect(50, y, 5, 80, Color::accent);
    char title_fit[112];
    c.text(76.f, y + 32.f, fit(title, width - 275, title_fit, sizeof title_fit, font::semibold, 26),
           font::semibold, 26, Color::text);
    char detail_fit[168];
    c.text(76.f, y + 60.f, fit(detail, width - 275, detail_fit, sizeof detail_fit, font::regular, 18),
           font::regular, 18, Color::muted);
    c.text(50.f + width - 230, y + 43.f, tag, font::regular, 20, Color::muted);
}

const plugins::Plugin *installed_by_id(const char *id) noexcept
{
    if (!*id) return nullptr;
    for (int i = 0; i < g_installed_count; ++i)
        if (!std::strcmp(g_installed_plugins[i].id, id)) return &g_installed_plugins[i];
    return nullptr;
}

bool draw_selected_artwork(screen::Canvas &c, int x, int y, int w, int h) noexcept
{
    const char *wanted = selected_plugin_icon();
    if (!*wanted || std::strcmp(wanted, g_artwork_url) || !g_plugin_artwork.loaded() ||
        std::strcmp(g_artwork_plugin, artwork_owner().id))
        return false;
    const auto &art = g_plugin_artwork;
    const float scale = std::min(static_cast<float>(w) / art.w, static_cast<float>(h) / art.h);
    const int width = std::max(1, static_cast<int>(art.w * scale));
    const int height = std::max(1, static_cast<int>(art.h * scale));
    c.image(x + (w - width) / 2, y + (h - height) / 2, width, height, art);
    return true;
}

void draw_repository_categories(screen::Canvas &c) noexcept
{
    if(reference_browser()) reference_browser_header(c,"Plugin categories",settings::repo_label());
    else {
        c.text(50.f, 160.f, "Plugin categories", font::semibold, 40, Color::text);
        c.text(50.f, 214.f, settings::repo_label(), font::regular, 22, Color::muted);
    }
    for (int i = 0; i < static_cast<int>(std::size(plugins::category_names)); ++i)
    {
        const int x = 50 + i % repo_columns * 366;
        const int y = 266 + i / repo_columns * 164;
        if(reference_browser()) {
            const bool focus=i==g_repo_category;
            browser_style::grid(c,x,y,344,124,focus);
            browser_style::glyph(c,browser_style::Icon::plugin,x+172,y+39,focus?home_style::focus:home_style::backdrop,36);
            home_style::centered(c,x+172,y+100,plugins::category_names[i],24);
        } else draw_card(c, x, y, 344, 124, plugins::category_names[i], "", i == g_repo_category);
    }
    c.text(50.f, 930.f, "Cross  Browse     Circle  Back", font::regular, 20, Color::muted);
}

void draw_plugins(screen::Canvas &c) noexcept
{
    const auto *page = g_plugin_depth > 0 ? &g_plugin_pages[g_plugin_depth - 1] : nullptr;
    const bool repository = page && g_plugin_page_repo[g_plugin_depth - 1];
    if (g_repo_categories && !page && !g_plugin_job.busy)
    {
        draw_repository_categories(c);
        return;
    }
    const char *heading = g_plugin_import ? "Install from ZIP" : page ? page->title :
                          g_repo_categories ? "Plugin categories" : "Plugins";
    const char *sub = g_plugin_import ? (g_zip_depth ? g_zip_stack[g_zip_depth].path : "Choose a source")
                      : repository || g_repo_categories ? settings::repo_label()
                      : page ? g_installed_plugins[g_active_plugin].title : "";
    if(reference_browser()) reference_browser_header(c,heading,sub);
    else {
        c.text(48.f, 160.f, heading, font::semibold, 40, Color::text);
        if (*sub)
        {
            char shown[168];
            c.text(48.f, 214.f, fit(sub, 1650, shown, sizeof shown, font::regular, 21),
                   font::regular, 21, Color::muted);
        }
    }
    if (g_plugin_job.busy && !g_plugin_job.dismissed)
    {
        const auto action = g_plugin_job.action;
        const char *status = action == PluginJob::Action::torrent ? "Loading torrent…" :
            action == PluginJob::Action::repository || action == PluginJob::Action::repository_refresh
            ? "Loading repository…" : action == PluginJob::Action::install || action == PluginJob::Action::install_local
            ? "Installing plugin…" : action == PluginJob::Action::remove ? "Uninstalling plugin…" : "Loading plugin…";
        c.text(76.f, 300.f, status, font::regular, 24, Color::muted);
        c.text(48.f, 930.f, "Circle  Back", font::regular, 20, Color::muted);
        return;
    }
    if (g_plugin_import)
    {
        const int first = std::max(0, g_plugin_zip_selection - 6);
        for (int i = first; i < g_plugin_zip_count && i < first + 7; ++i)
        {
            const auto &entry = g_plugin_zips[i];
            draw_plugin_row(c, i - first, i == g_plugin_zip_selection, entry.name, "",
                            entry.kind == fs::Kind::directory ? "Folder" : "ZIP");
        }
        if(reference_browser()) browser_style::scroll(c,1830,245,7*88-8,g_plugin_zip_count,7,first);
        if (!g_plugin_zip_count)
            c.text(76.f, 304.f, "No folders or plugin ZIPs found", font::regular, 22, Color::muted);
        c.text(48.f, 930.f, "Cross  Open     Triangle  Refresh     Circle  Back",
               font::regular, 20, Color::muted);
        return;
    }
    if (!page)
    {
        draw_plugin_row(c, 0, g_plugin_catalog_selection == 0, "Browse available plugins",
                        settings::repo_label(), "Browse", 204);
        if(reference_browser()) home_style::centered(c,960,338,"Installed plugins",32);
        else c.text(72.f, 338.f, "Installed plugins", font::semibold, 29, Color::text);
        if (!g_installed_count)
            c.text(73.f, 384.f, "No plugins installed", font::regular, 21, Color::muted);
        const int list_start = g_installed_count ? 356 : 432;
        const int first = std::max(1, g_plugin_catalog_selection - 5);
        const auto *plugin = selected_installed();
        const bool show_art = plugin && plugin->icon[0];
        if (show_art) draw_selected_artwork(c, 1330, 362, 495, 445);
        for (int i = first; i <= g_installed_count + 1 && i < first + 6; ++i)
            if (i == g_installed_count + 1)
                draw_plugin_row(c, i - first, i == g_plugin_catalog_selection, "Install from ZIP",
                                "Browse local files", "Local", list_start, show_art ? 1230 : 1820);
            else
            {
                const auto &entry = g_installed_plugins[i - 1];
                draw_plugin_row(c, i - first, i == g_plugin_catalog_selection, entry.title,
                                entry.synopsis, entry.version, list_start, show_art ? 1230 : 1820);
            }
        if(reference_browser()) browser_style::scroll(c,show_art?1286:1830,list_start,6*88-8,
                                                       g_installed_count+1,6,first-1);
        c.text(48.f, 930.f, "Cross  Details     R3  Open     Square  Plugin settings     Triangle  ZIP picker     Circle  Back",
               font::regular, 20, Color::muted);
        return;
    }
    int start = 245;
    int visible = 7;
    if (repository && page->notice[0])
    {
        c.text(76.f, 249.f, page->notice, font::regular, 20, Color::muted);
        start = 274;
    }
    else if (page->notice[0])
    {
        int position = 0;
        const int length = static_cast<int>(std::strlen(page->notice));
        for (int line = 0; position < length && line < 13; ++line)
        {
            const int begin = position;
            int last_space = -1;
            while (position < length && position - begin < 184 && page->notice[position] != '\n')
            {
                if (page->notice[position] == ' ')
                    last_space = position;
                (void)font::next(page->notice, length, position);
            }
            if (position < length && page->notice[position] != '\n' && last_space > begin)
                position = last_space;
            char text[192];
            snprintf(text, sizeof text, "%.*s", position - begin, page->notice + begin);
            c.text(76.f, 276.f + 31 * line, text, font::regular, 20, Color::text);
            while (page->notice[position] == ' ' || page->notice[position] == '\n')
                ++position;
        }
        start = 690;
        visible = 2;
    }
    const int selected = g_plugin_selection[g_plugin_depth - 1];
    const int first = selected < visible ? 0 : selected - visible + 1;
    const char *wanted = selected_plugin_icon();

    const bool show_art = *wanted && (repository || !page->notice[0]);
    if (show_art) draw_selected_artwork(c, 1310, start, 530, 590);
    if (repository && !page->count)
        c.text(76.f, start + 40.f, "No packages in this category", font::regular, 22, Color::muted);
    for (int index = first; index < page->count && index < first + visible; ++index)
    {
        const auto &item = page->items[index];
        const bool package = repository && !std::strcmp(item.type, "package");
        const auto *installed = package ? installed_by_id(item.id) : nullptr;
        const char *tag = package ? (installed ? "Installed" : item.version) :
                           repository || !std::strcmp(item.type, "option") ? "" : item.type;
        draw_plugin_row(c, index - first, index == selected, item.title, item.detail, tag,
                        start, show_art ? 1220 : 1820);
    }
    if(reference_browser()) browser_style::scroll(c,show_art?1276:1830,start,visible*88-8,page->count,visible,first);
    c.text(48.f, 930.f, repository ? "Cross  Details or open     Circle  Back"
                                   : "Cross  Select     Square  Plugin settings     Triangle  Video actions     Circle  Back",
           font::regular, 20, Color::muted);
}

browser_style::Icon reference_file_icon(const Row &r) noexcept
{
    using Icon=browser_style::Icon;
    if(r.kind==RowKind::folder) return Icon::folder;
    if(r.kind==RowKind::message) return Icon::message;
    switch(fs::classify_name(r.path,false)) {
    case fs::Kind::video: return Icon::video;
    case fs::Kind::audio: return Icon::audio;
    case fs::Kind::package: return Icon::package;
    default: return Icon::file;
    }
}

void draw_library_grid(screen::Canvas &c, const BrowseLevel &level) noexcept
{
    constexpr int tile_width = 338, tile_height = 153;
    constexpr int x_step = 356, y_step = 168;
    for (int i = level.first; i < std::min(g_row_count, level.first + library_grid_page); ++i)
    {
        const int relative = i - level.first;
        const int x = 76 + (relative % library_columns) * x_step;
        const int y = 265 + (relative / library_columns) * y_step;
        const auto &item = g_rows[i];
        const bool focused = i == level.selected;
        if(reference_browser())
        {
            browser_style::grid(c,x,y,tile_width,tile_height,focused);
            browser_style::glyph(c,reference_file_icon(item),x+tile_width/2,y+42,focused?home_style::focus:home_style::backdrop,52);
            char shown[160];
            home_style::centered(c,x+tile_width/2,y+106,fit(item.title,tile_width-24,shown,sizeof shown,font::medium,26),26);
            home_style::centered(c,x+tile_width/2,y+137,fit(item.detail,tile_width-24,shown,sizeof shown,font::medium,18),18,focused?home_style::ink:Color::muted);
            continue;
        }
        c.round_rect(x, y, tile_width, tile_height, 12, focused ? Color::hover : Color::surface);
        if (focused) c.round_frame(x, y, tile_width, tile_height, 12, 3, Color::accent);
        if (item.kind == RowKind::folder)
        {
            c.round_rect(x + 23, y + 30, 35, 28, 4, Color::accent);
            c.rect(x + 26, y + 25, 14, 7, Color::accent);
        }
        else if (item.kind == RowKind::file)
        {
            c.round_frame(x + 23, y + 25, 31, 34, 4, 2, Color::muted);
            c.rect(x + 30, y + 36, 16, 2, Color::muted);
            c.rect(x + 30, y + 44, 16, 2, Color::muted);
        }
        else
            c.text(x + 24.f, y + 52.f, "!", font::semibold, 28, Color::orange);
        char shown[160];
        c.text(x + 23.f, y + 98.f, fit(item.title, tile_width - 46, shown, sizeof shown, font::medium, 23),
               font::medium, 23, focused ? Color::text : Color::muted);
        c.text(x + 23.f, y + 125.f, fit(item.detail, tile_width - 46, shown, sizeof shown, font::regular, 16),
               font::regular, 16, Color::muted);
    }
    const int total_rows = (g_row_count + library_columns - 1) / library_columns;
    if (total_rows > library_grid_rows)
    {
        constexpr int height = library_grid_rows * y_step - (y_step - tile_height);
        const int thumb = height * library_grid_rows / total_rows;
        const int offset = (height - thumb) * (level.first / library_columns) / (total_rows - library_grid_rows);
        c.rect(1847, 265, 3, height, Color::line);
        c.rect(1847, 265 + offset, 3, thumb, Color::accent);
    }
}

void draw_videos(screen::Canvas &c) noexcept
{
    if (g_videos_dirty)
        reload_videos();

    const BrowseLevel &lv = g_stack[g_depth];
    if(!reference_browser()) c.text(48.f, 160.f, lv.title, font::semibold, 40, Color::text);
    const bool search = !std::strcmp(lv.path, kSearchUri);
    const char *crumb = !std::strcmp(lv.path,kMediaFoldersUri)?"Media roots visible to this title only":
        search ? g_home_query : lv.path[0] ? lv.path : "Local sources";
    char crumb_buf[160];
    if(reference_browser()) reference_browser_header(c,lv.title,crumb);
    else c.text(48.f, 208.f, fit(crumb, 1440, crumb_buf, sizeof crumb_buf, font::regular, 20),
                font::regular, 20, Color::muted);
    if (search && g_truncated)
        c.text(1550.f, 208.f, "Some entries omitted", font::regular, 20, Color::muted);

    if(!reference_browser()) c.round_rect(48, 236, 1824, 748, 20, Color::surface2);
    if (browser_grid())
        draw_library_grid(c, lv);
    else
    {
        c.clip(list_x, list_y, list_w, list_h);
        const int first = static_cast<int>(g_scroll) / row_h;
        for (int i = first; i < g_row_count && i <= first + rows_in_view + 1; ++i)
        {
            const float y = static_cast<float>(list_y + i * row_h) - g_scroll;
            const int top = static_cast<int>(y);
            const bool chosen = i == lv.selected;
            const Row &r = g_rows[i];
            if(reference_browser()) {
                browser_style::row(c,list_x,top,list_w,row_h,chosen);
                browser_style::glyph(c,reference_file_icon(r),list_x+40,top+row_h/2,chosen?home_style::focus:home_style::backdrop,40);
                char shown[192];
                c.text(list_x+92.f,y+47,fit(r.title,1110,shown,sizeof shown,font::medium,30),font::medium,30,home_style::ink);
                const auto *detail=fit(r.detail,475,shown,sizeof shown,font::regular,22);
                c.text(list_x+list_w-30-screen::Canvas::text_width(detail,font::regular,22),y+47,detail,font::regular,22,chosen?home_style::ink:Color::muted);
                continue;
            }
            if (chosen)
                c.round_rect(list_x, top + 4, list_w, row_h - 8, 12, Color::hover);
            const char *mark = r.kind == RowKind::folder ? ">" : r.kind == RowKind::file ? "·" : "!";
            Color mark_c = r.kind == RowKind::message ? Color::orange : Color::accent;
            c.text(static_cast<float>(list_x + 16), y + 47, mark, font::semibold, 22, mark_c);

            char shown[128];
            c.text(static_cast<float>(list_x + 56), y + 36,
                   fit(r.title, list_w - 80, shown, sizeof shown, font::medium, 24), font::medium, 24,
                   chosen ? Color::text : Color::muted);
            if (r.detail[0])
                c.text(static_cast<float>(list_x + 56), y + 64,
                       fit(r.detail, list_w - 80, shown, sizeof shown, font::regular, 16),
                       font::regular, 16, Color::faint);
        }
        c.unclip();

        if (g_row_count > rows_in_view)
        {
            const int track_x = 48 + 1824 - 30;
            const int track_y = list_y;
            const int track_h = list_h;
            c.round_rect(track_x, track_y, 6, track_h, 3, Color::line);
            const float shown = static_cast<float>(rows_in_view) / static_cast<float>(g_row_count);
            const int thumb_h = static_cast<int>(static_cast<float>(track_h) * shown);
            const float most = static_cast<float>((g_row_count - rows_in_view) * row_h);
            float at = most > 0 ? g_scroll / most : 0;
            at = at < 0 ? 0 : at > 1 ? 1 : at;
            const int thumb_y = track_y + static_cast<int>((track_h - thumb_h) * at);
            c.round_rect(track_x, thumb_y, 6, thumb_h, 3, Color::muted);
        }

    }

    if (g_selected_note[0])
        c.text(72.f, 980.f, g_selected_note, font::regular, 18, Color::orange);
}

std::span<const settings_menu::Row> settings_rows() noexcept
{
    if (g_settings_subpage)
        return {g_settings_subpage->children, g_settings_subpage->child_count};
    return settings_menu::categories[g_settings_category].rows;
}

int move_setting_row(int row, int direction) noexcept
{
    return settings_menu::next_row(settings_rows(),row,direction,settings::get().wrap_lists);
}

const settings_menu::Row &selected_setting() noexcept
{
    return settings_rows()[g_settings_row];
}

int setting_choices(int action) noexcept
{
    using namespace settings_menu;
    switch (action)
    {
    case smb_large: case ftp_enabled: case remote_control:
    case auto_next: case shuffle: case debug: case hardware: case show_all: case newest:
    case trackers: case progressive: case diagnostics: case extensions: case playback_clock:
    case time_format: case up_down_control: case banner_title: case banner_tracks: case ignore_the: case wrap_lists: case reference_home:
        return 2;
    case video_zoom: case video_vscale: case video_vpan: case video_hscale: case video_hpan:
        return video::presets(static_cast<video::Adjustment>(action-video_zoom)).size();
    case banner_duration: return std::size(settings::banner_durations);
    case resume: case repeat: case cache: case tracker_protocols: return 3;
    case smb_attributes: return 4;
    case seek: return std::size(settings::seek_steps);
    case seek_backward: case seek_forward: return std::size(settings::directional_seek_steps);
    case cache_size: return settings::torrent_cache_choice_count(torrent::cache_limit_mib(
        static_cast<torrent::CacheStorage>(settings::get().torrent_cache_path)));
    case volume: return std::size(settings::volume_presets);
    case repository: return settings::repo_preset_count;
    case peer_connections: return 8;
    case peer_requests: return 29;
    case retrackers: return std::size(retracker_labels);
    default: return 0;
    }
}

int current_choice(int action) noexcept
{
    using namespace settings_menu;
    const auto &d = settings::get();
    switch (action)
    {
    case remote_control: return d.remote_control;
    case smb_large: return network::config().smb_large_buffer;
    case smb_attributes: return network::config().smb_xattr;
    case ftp_enabled: return network::server_running();
    case resume: return !d.resume ? 1 : d.resume_ask ? 2 : 0;
    case auto_next: return d.auto_next;
    case shuffle: return d.shuffle;
    case time_format: return !d.clock_24h;
    case up_down_control: return d.up_down_mode == 1;
    case video_zoom: case video_vscale: case video_vpan: case video_hscale: case video_hpan:
        return video::choice(d.video_transform,static_cast<video::Adjustment>(action-video_zoom));
    case banner_duration: return settings::banner_duration_choice();
    case wrap_lists: return d.wrap_lists;
    case reference_home: return d.reference_home;
    case ignore_the: return d.ignore_leading_the;
    case banner_title: return d.banner_title;
    case banner_tracks: return d.banner_audio_subtitles;
    case debug: return d.debug_log;
    case hardware: return d.hw_decode;
    case show_all: return d.show_all;
    case newest: return d.newest_first;
    case trackers: return d.torrent_trackers;
    case progressive: return d.torrent_progressive;
    case diagnostics: return d.remote_diagnostics;
    case extensions: return d.show_extensions;
    case playback_clock: return d.playback_clock;
    case repeat: return d.repeat;
    case seek: return std::find(std::begin(settings::seek_steps), std::end(settings::seek_steps),
                                d.seek_step) - std::begin(settings::seek_steps);
    case seek_backward: return settings::seek_override_choice(-1);
    case seek_forward: return settings::seek_override_choice(1);
    case volume: return std::lower_bound(std::begin(settings::volume_presets), std::end(settings::volume_presets),
                                         d.volume) - std::begin(settings::volume_presets);
    case repository: return d.custom_repo_url[0] ? -1 : d.repo_preset;
    case cache: return d.torrent_cache_path;
    case cache_size: return settings::torrent_cache_choice(torrent::cache_limit_mib(static_cast<torrent::CacheStorage>(d.torrent_cache_path)));
    case peer_connections: return static_cast<int>(d.torrent_connections) - 1;
    case peer_requests: return static_cast<int>(d.torrent_requests) - 4;
    case retrackers: return d.torrent_retrackers;
    case tracker_protocols: return d.torrent_tracker_protocols;
    default: return 0;
    }
}

void apply_setting_choice(int action, int choice) noexcept
{
    using namespace settings_menu;
    auto &d = settings::get();
    switch (action)
    {
    case remote_control: d.remote_control=choice; settings::save(); return;
    case smb_large: network::config().smb_large_buffer=choice; network::save(); return;
    case smb_attributes: network::config().smb_xattr=choice; network::save(); screen::notify("Attribute storage is pending on PS5"); return;
    case ftp_enabled:
        network::config().ftp_server=choice;
        if(!network::restart_server()) {
            network::config().ftp_server=false;
            screen::notify("FTP server unavailable. Set username and password and check the port.");
        }
        network::save(); return;
    case resume: d.resume = choice != 1; d.resume_ask = choice == 2; break;
    case repeat: d.repeat = choice; break;
    case seek: d.seek_step = settings::seek_steps[choice]; break;
    case seek_backward: settings::set_seek_override(-1, choice); return;
    case seek_forward: settings::set_seek_override(1, choice); return;
    case volume:
        d.volume = settings::volume_presets[choice];
        audio::set_volume(d.volume);
        break;
    case repository: d.repo_preset = choice; d.custom_repo_url[0] = 0; break;
    case cache: d.torrent_cache_path = choice; break;
    case up_down_control: d.up_down_mode = choice == 1; break;
    case video_zoom: case video_vscale: case video_vpan: case video_hscale: case video_hpan:
        settings::set_video_adjustment(static_cast<video::Adjustment>(action-video_zoom),choice); return;
    case banner_duration: settings::set_banner_duration_choice(choice); return;
    case wrap_lists: d.wrap_lists=choice==1; break;
    case reference_home: d.reference_home=choice==1; break;
    case ignore_the: d.ignore_leading_the = choice == 1; g_videos_dirty = true; break;
    case banner_title: d.banner_title = choice == 1; break;
    case banner_tracks: d.banner_audio_subtitles = choice == 1; break;
    case cache_size: settings::set_torrent_cache_choice(choice, torrent::cache_limit_mib(static_cast<torrent::CacheStorage>(d.torrent_cache_path))); return;
    case peer_connections: d.torrent_connections = choice + 1; break;
    case peer_requests: d.torrent_requests = choice + 4; break;
    case retrackers: d.torrent_retrackers = choice; break;
    case tracker_protocols: d.torrent_tracker_protocols = choice; break;
    default:
        if (current_choice(action) != choice) setting_nudge(action, 1);
        return;
    }
    settings::save();
}

bool valid_system_name(const std::string &text) noexcept
{
    if (text.size() >= sizeof network::config().system_name) return false;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char lead = text[i++];
        if (lead < 32 || lead == 127) return false;
        if (lead < 128) continue;
        if (lead < 0xc2 || lead > 0xf4) return false;
        const unsigned extra = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        if (text.size() - i < extra) return false;
        // Exclude overlong sequences, surrogates and values above U+10FFFF.
        const unsigned char second = text[i];
        if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0) ||
            (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90)) return false;
        for (unsigned j = 0; j < extra; ++j)
            if ((text[i++] & 0xc0) != 0x80) return false;
    }
    return true;
}

void apply_system_name(const std::string &text) noexcept
{
    if (!valid_system_name(text)) return;
    auto &n = network::config();
    char previous[sizeof n.system_name];
    std::memcpy(previous, n.system_name, sizeof previous);
    std::memset(n.system_name, 0, sizeof n.system_name);
    copy_text(n.system_name, sizeof n.system_name, text.c_str());
    if (!network::save()) {
        std::memcpy(n.system_name, previous, sizeof previous);
        screen::notify("Could not save network setting");
        return;
    }
    if (n.ftp_server && !network::restart_server()) {
        n.ftp_server = false;
        network::save();
        screen::notify("FTP server could not restart");
    }
}

void choice_label(int action, int choice, char *value, std::size_t cap) noexcept
{
    using namespace settings_menu;
    constexpr const char *repeat_labels[] = {"Off", "One video", "Folder"};
    constexpr const char *storage[] = {"RAM", "PS5 storage (HDD)", "USB"};
    constexpr const char *resume_labels[] = {"Always", "Never", "Ask"};
    constexpr const char *protocol_labels[] = {"TCP & UDP", "TCP", "UDP"};
    switch (action)
    {
    case smb_attributes: { constexpr const char *labels[]={"Off","SMBv1","SMBv2","On"};
        snprintf(value,cap,"%s (attribute storage pending)",labels[choice]); break; }
    case resume: copy_text(value, cap, resume_labels[choice]); break;
    case repeat: copy_text(value, cap, repeat_labels[choice]); break;
    case seek: snprintf(value, cap, "%d seconds", settings::seek_steps[choice]); break;
    case seek_backward: case seek_forward:
        if (!choice) copy_text(value, cap, "Use shared seek step");
        else snprintf(value, cap, "%d seconds", settings::directional_seek_steps[choice]);
        break;
    case volume: snprintf(value, cap, "%d%%", settings::volume_presets[choice]); break;
    case repository: copy_text(value, cap, settings::repo_label(choice)); break;
    case cache: copy_text(value, cap, storage[choice]); break;
    case cache_size: if (!choice) copy_text(value, cap, "Auto"); else snprintf(value, cap, "%u MiB", settings::torrent_cache_presets[choice]); break;
    case time_format: copy_text(value, cap, choice ? "12 Hour" : "24 Hour"); break;
    case up_down_control: copy_text(value, cap, choice ? "Master volume" : "Seek (PS5)"); break;
    case reference_home: copy_text(value, cap, choice ? "M7-inspired" : "Classic PS5"); break;
    case video_zoom: case video_vscale: case video_vpan: case video_hscale: case video_hpan:
        snprintf(value, cap, "%d%%", video::presets(static_cast<video::Adjustment>(action-video_zoom))[choice]); break;
    case banner_duration:
        if (!choice) copy_text(value, cap, "Off");
        else snprintf(value, cap, "%d seconds", settings::banner_durations[choice]);
        break;
    case peer_connections: snprintf(value, cap, "%d", choice + 1); break;
    case peer_requests: snprintf(value, cap, "%d", choice + 4); break;
    case retrackers: copy_text(value, cap, retracker_labels[choice]); break;
    case tracker_protocols: copy_text(value, cap, protocol_labels[choice]); break;
    default: copy_text(value, cap, choice ? "On" : "Off"); break;
    }
}

void open_settings(bool from_sidebar = false) noexcept
{
    g_settings_from_sidebar = from_sidebar;
    g_settings_in_category = false;
    g_settings_subpage = nullptr;
    g_settings_row = move_setting_row(-1, 1);
    g_overlay = Overlay::settings;
}

void update_home(unsigned pressed) noexcept
{
    if (g_home_search_focused)
    {
        if (pressed & pad::down)
            g_home_search_focused = false;
        else if (pressed & pad::cross)
        {
            g_home_keyboard = keyboard::open("Search local media", "File or folder name", g_home_query,
                                             keyboard::max_length);
            if (!g_home_keyboard) screen::notify("Could not open the search keyboard");
        }
        return;
    }

    if ((pressed & pad::left) && g_home_tile % home_columns > 0)
        --g_home_tile;
    else if ((pressed & pad::right) && g_home_tile % home_columns < home_columns - 1 &&
             g_home_tile < last_home_tile)
        ++g_home_tile;
    else if (pressed & pad::up)
    {
        if (g_home_tile < home_columns)
            g_home_search_focused = true;
        else
            g_home_tile -= home_columns;
    }
    else if ((pressed & pad::down) && g_home_tile < home_columns)
        g_home_tile = std::min(g_home_tile + home_columns, last_home_tile);
    else if (pressed & pad::cross)
    {
        switch (home_tiles[g_home_tile].action)
        {
        case HomeAction::plugins: g_place = Place::plugins; break;
        case HomeAction::network: g_overlay = Overlay::home_network; break;
        case HomeAction::settings: open_settings(); break;
        case HomeAction::library: open_home_folder(MOVIAN_DATA_DIR, "Movian library"); break;
        case HomeAction::title_data: open_home_folder(MOVIAN_DOWNLOAD0, "Title data"); break;
        case HomeAction::usb: open_home_folder(kUsb0, "USB"); break;
        case HomeAction::bookmarks: open_home_folder(kBookmarksUri, "Bookmarks"); break;
        case HomeAction::media_folders: open_home_folder(kMediaFoldersUri,"Media folders");break;
        case HomeAction::resume:
        {
            const auto resume = settings::last_resume();
            if (resume.valid) play_path(resume.path, resume.title, false);
            else screen::notify("Nothing to continue");
            break;
        }
        }
    }
}

bool local_folder_page() noexcept
{
    const char *path = g_stack[g_depth].path;
    return g_place == Place::videos && path[0] && std::strcmp(path, kBookmarksUri) &&
           std::strcmp(path, kSearchUri);
}

std::span<const char *const> browser_choices(MenuAction action) noexcept
{
    static constexpr const char *layouts[] = {"List", "Grid"};
    static constexpr const char *sorts[] = {"Filename", "Newest first", "Oldest first"};
    return action == MenuAction::page_layout ? std::span<const char *const>(layouts) :
                                              std::span<const char *const>(sorts);
}

int current_browser_choice(MenuAction action) noexcept
{
    const auto prefs = settings::browser_prefs(g_stack[g_depth].path);
    return action == MenuAction::page_layout ? prefs.grid : static_cast<int>(prefs.sort);
}

void apply_browser_choice(MenuAction action, int value) noexcept
{
    const char *path = g_stack[g_depth].path;
    auto prefs = settings::browser_prefs(path);
    switch (action)
    {
    case MenuAction::page_layout: prefs.grid = value == 1; g_stack[g_depth].first = 0; break;
    case MenuAction::sort_on: prefs.sort = static_cast<fs::SortOrder>(value); break;
    case MenuAction::folders_first: prefs.folders_first = !prefs.folders_first; break;
    case MenuAction::supported_only: prefs.supported_only = !prefs.supported_only; break;
    default: return;
    }
    settings::save_browser_prefs(path, prefs);
    g_videos_dirty = true;
}

void open_sidebar() noexcept
{
    g_sidebar_row = 0;
    g_sidebar_count = 0;
    const bool active = player::active();
    for (const auto &entry : sidebar_entries)
    {
        if (!active && entry.id <= MenuAction::shuffle)
            continue;
        if (entry.id == MenuAction::page_layout && (active || g_place != Place::videos))
            continue;
        if (entry.id >= MenuAction::include_library && entry.id <= MenuAction::erase_playback &&
            (active || !local_folder_page()))
            continue;
        if (!active && g_place == Place::home &&
            (entry.id == MenuAction::bookmark || entry.id == MenuAction::paste || entry.id == MenuAction::home))
            continue;
        g_sidebar_visible[g_sidebar_count++] = entry;
    }
    g_overlay = Overlay::sidebar;
}

void show_log() noexcept
{
    menu_info("Movian log");
    auto *log = std::fopen(MOVIAN_LOG_PATH, "r");
    if (!log)
    {
        copy_text(g_menu_lines[0], sizeof g_menu_lines[0], "No Movian log is available.");
        return;
    }
    if (std::fseek(log, 0, SEEK_END) == 0 && std::ftell(log) > 8192)
    {
        std::fseek(log, -8192, SEEK_END);
        int ch;
        do { ch = std::fgetc(log); } while (ch != EOF && ch != '\n');
    }
    else
        std::rewind(log);
    char line[sizeof g_menu_lines[0]];
    while (std::fgets(line, sizeof line, log))
    {
        line[std::strcspn(line, "\r\n")] = 0;
        for (char *p = line; *p; ++p)
            if (static_cast<unsigned char>(*p) < 32) *p = ' ';
        std::memmove(g_menu_lines, g_menu_lines + 1, sizeof g_menu_lines - sizeof line);
        copy_text(g_menu_lines[menu_info_lines - 1], sizeof line, line);
    }
    std::fclose(log);
}

void reload_current_page() noexcept
{
    if (g_place == Place::videos) {
        network::invalidate();
        g_videos_dirty = true;
    }
    else if (g_place == Place::bittorrent && !g_torrent_job.busy && !g_torrent_descriptor[0])
        update_torrents(pad::triangle);
    else if (g_place == Place::plugins && !g_plugin_job.busy)
    {
        if (g_plugin_import) scan_plugin_zips();
        else if (g_plugin_depth > 0)
        {
            const int index = g_plugin_depth - 1;
            if (g_plugin_page_repo[index])
                open_plugin_job(PluginJob::Action::repository, g_plugin_page_urls[index], true,
                                g_plugin_repo_offset[index]);
            else open_plugin_page(g_plugin_page_urls[index], true);
        }
        else g_plugin_catalog_loaded = false;
    }
}

void request_quit() noexcept;
void run_sidebar_action(const MenuEntry &entry) noexcept
{
    switch (entry.id)
    {
    case MenuAction::stop:
    case MenuAction::previous:
    case MenuAction::rewind:
    case MenuAction::pause:
    case MenuAction::forward:
    case MenuAction::next:
        if (!player::active())
        {
            menu_info(entry.label, "Start a video to use playback controls.");
            return;
        }
        switch (entry.id)
        {
        case MenuAction::stop: player::close(); g_overlay = Overlay::none; break;
        case MenuAction::previous: (void)play_delta(-1, true); break;
        case MenuAction::rewind: player::seek_step_by(-1); break;
        case MenuAction::pause: player::toggle_pause(); break;
        case MenuAction::forward: player::seek_step_by(1); break;
        case MenuAction::next: (void)play_delta(1, true); break;
        default: break;
        }
        return;
    case MenuAction::queue:
    {
        menu_info(entry.label);
        if (g_queue_n == 0)
            copy_text(g_menu_lines[0], sizeof g_menu_lines[0], "The play queue is empty.");
        const int first = std::max(0, g_queue_i - 1);
        for (int i = first; i < std::min(g_queue_n, first + menu_info_lines); ++i)
            snprintf(g_menu_lines[i - first], sizeof g_menu_lines[0], "%s%s",
                     i == g_queue_i ? "Current: " : "", g_queue_title[i]);
        return;
    }
    case MenuAction::repeat: settings::cycle_repeat(1); return;
    case MenuAction::shuffle: setting_nudge(3, 1); return;
    case MenuAction::bookmark:
    {
        const char *path = player::active() ? player::path() :
            g_place == Place::videos ? g_stack[g_depth].path : "";
        if (!*path || !std::strcmp(path, kSearchUri) || !std::strcmp(path, kBookmarksUri))
            menu_info(entry.label, "Open a folder or video to bookmark it.");
        else
        {
            settings::toggle_bookmark(path, player::active() ? player::title() : g_stack[g_depth].title);
            g_videos_dirty = true;
        }
        return;
    }
    case MenuAction::page_layout:
    case MenuAction::sort_on:
        g_browser_choice = current_browser_choice(entry.id);
        g_overlay = Overlay::browser_choice;
        return;
    case MenuAction::folders_first:
    case MenuAction::supported_only:
        apply_browser_choice(entry.id, 0);
        return;
    case MenuAction::reload: reload_current_page(); g_overlay = Overlay::none; return;
    case MenuAction::volume: setting_nudge(5, 1); return;
    case MenuAction::media:
        menu_info(entry.label, player::active() ? player::title() : "No video is playing.");
        if (player::active())
            snprintf(g_menu_lines[1], sizeof g_menu_lines[1], "%d × %d   %.0f s / %.0f s",
                     player::width(), player::height(), player::time(), player::duration());
        return;
    case MenuAction::system:
        menu_info(entry.label, kTitleId);
        snprintf(g_menu_lines[1], sizeof g_menu_lines[1], "%s   %s", kVersion, hwdec_status());
        return;
    case MenuAction::log: show_log(); return;
    case MenuAction::home:
        if (player::active()) player::close();
        g_overlay = Overlay::none;
        g_place = Place::home;
        return;
    case MenuAction::settings: open_settings(true); return;
    case MenuAction::exit: request_quit(); return;
    default:
        menu_info(entry.label, "This action is planned for a later PS5 build.");
        return;
    }
}

void draw_reference_settings(screen::Canvas &c) noexcept
{
    using namespace settings_style;
    constexpr int line_height=settings_style::row_h;
    const auto &categories = settings_menu::categories;
    const auto &category = categories[g_settings_category];
    const char *heading = !g_settings_in_category ? "Global settings" :
                          g_settings_subpage ? g_settings_subpage->title : category.title;
    char clock[24], display_heading[128];
    format_clock(clock,sizeof clock);
    header(c,fit(heading,1440,display_heading,sizeof display_heading,font::medium,40),clock);
    if (!g_settings_in_category)
    {
        constexpr CategoryIcon icons[] = {
            CategoryIcon::general,CategoryIcon::video,CategoryIcon::audio,CategoryIcon::subtitles,
            CategoryIcon::languages,CategoryIcon::appearance,CategoryIcon::bookmarks,CategoryIcon::metadata,
            CategoryIcon::network,CategoryIcon::torrent,CategoryIcon::about,CategoryIcon::developer,
            CategoryIcon::search,CategoryIcon::upgrade,
        };
        static_assert(std::size(icons)==categories.size());
        const int count=static_cast<int>(categories.size()), first=first_visible(g_settings_category,count);
        for(int i=first;i<std::min(count,first+visible);++i)
        {
            const int y=top+(i-first)*line_height;
            const bool selected=i==g_settings_category;
            row(c,y,selected);
            icon(c,icons[i],155,y+line_height/2,selected?home_style::focus:home_style::backdrop);
            c.text(218.f,static_cast<float>(y+47),categories[i].title,font::medium,label_px,home_style::ink);
            arrow(c,right-44,y+line_height/2,false,home_style::ink);
        }
        scroll(c,count,first);
        return;
    }
    const auto rows=settings_rows();
    const int count=static_cast<int>(rows.size()), first=first_visible(g_settings_row,count);
    for(int i=first;i<std::min(count,first+visible);++i)
    {
        const int y=top+(i-first)*line_height;
        const auto &r=rows[i];
        if(r.kind==settings_menu::Kind::section)
        {
            char section[128];
            home_style::centered(c,960,y+46,fit(r.title,1570,section,sizeof section,font::medium,34),34);
            c.rect(x,y+line_height-1,right-x-16,1,divider);
            continue;
        }
        row(c,y,i==g_settings_row);
        const bool page=r.kind==settings_menu::Kind::page;
        const bool unavailable=!page && (r.action<0 || r.action==settings_menu::smb_attributes);
        char label[144], value[128], shown[128];
        c.text(128.f,static_cast<float>(y+47),
               fit(r.title,1060,label,sizeof label,font::medium,label_px),font::medium,label_px,home_style::ink);
        if(page) copy_text(value,sizeof value,"Open");
        else if(r.action<0) copy_text(value,sizeof value,"Pending");
        else setting_value(r.action,value,sizeof value);
        if(!strcmp(value,"on")) copy_text(value,sizeof value,"On");
        else if(!strcmp(value,"off")) copy_text(value,sizeof value,"Off");
        const auto *v=fit(value,540,shown,sizeof shown,font::regular,value_px);
        const float left=right-78-screen::Canvas::text_width(v,font::regular,value_px);
        c.text(left,static_cast<float>(y+47),v,font::regular,value_px,unavailable?pending:home_style::ink);
        if(!unavailable && (page || r.kind==settings_menu::Kind::select ||
                             r.kind==settings_menu::Kind::action || r.kind==settings_menu::Kind::text))
            arrow(c,right-44,y+line_height/2,r.kind==settings_menu::Kind::select,home_style::ink);
    }
    scroll(c,count,first);
}

void draw_settings_overlay(screen::Canvas &c) noexcept
{
    if(settings::get().reference_home)
    {
        draw_reference_settings(c);
        return;
    }
    const auto &categories = settings_menu::categories;
    const auto &category = categories[g_settings_category];
    c.rect(0, 90, screen::width, 918, Color::bg);
    c.text(76.f, 158.f, "Settings", font::semibold, 42, Color::text);
    c.round_rect(68, 191, 504, 788, 12, Color::surface);
    c.round_rect(602, 191, 1250, 788, 12, Color::surface);
    for (int i = 0; i < static_cast<int>(categories.size()); ++i)
    {
        const int y = 207 + i * 53;
        if (i == g_settings_category)
        {
            c.round_rect(84, y, 472, 47, 8, Color::hover);
            if (!g_settings_in_category) c.rect(84, y + 8, 4, 31, Color::accent);
        }
        c.text(114.f, static_cast<float>(y + 32), categories[i].title, font::medium, 25,
               i == g_settings_category ? Color::text : Color::muted);
    }
    const char *heading = g_settings_subpage ? g_settings_subpage->title : category.title;
    char display_heading[96];
    c.text(642.f, 253.f, fit(heading, 1140, display_heading, sizeof display_heading, font::semibold, 33),
           font::semibold, 33, Color::text);
    constexpr int visible = 10;
    const auto rows = settings_rows();
    const int size = static_cast<int>(rows.size());
    const int first = std::clamp(g_settings_row - visible + 1, 0, std::max(0, size - visible));
    for (int i = first; i < std::min(size, first + visible); ++i)
    {
        const auto &row = rows[i];
        const int y = 276 + (i - first) * 65;
        if (row.kind == settings_menu::Kind::section)
        {
            c.text(655.f, static_cast<float>(y + 39), row.title, font::semibold, 21, Color::accent);
            c.rect(655, y + 52, 1130, 1, Color::line2);
            continue;
        }
        bool selected = g_settings_in_category && i == g_settings_row;
        if (selected)
        {
            c.round_rect(628, y, 1198, 59, 10, Color::hover);
            c.rect(628, y + 10, 4, 39, Color::accent);
        }
        char label[100];
        c.text(655.f, static_cast<float>(y + 38), fit(row.title, 648, label, sizeof label, font::medium, 24),
               font::medium, 24, selected ? Color::text : Color::muted);
        char value[64]{};
        if (row.kind == settings_menu::Kind::page)
            copy_text(value, sizeof value, "Open");
        else if (row.action < 0)
            copy_text(value, sizeof value, "Pending");
        else
            setting_value(row.action, value, sizeof value);
        char shown[64];
        c.text(1330.f, static_cast<float>(y + 38),
               fit(value, 450, shown, sizeof shown, font::regular, 23), font::regular, 23,
               row.action < 0 && row.kind != settings_menu::Kind::page ? Color::muted : Color::accent);
    }
    if (size > visible)
    {
        const int track = 634;
        const int thumb = track * visible / size;
        c.rect(1827, 281, 3, track, Color::line);
        c.rect(1827, 281 + (track - thumb) * first / (size - visible), 3, thumb, Color::accent);
    }
}

const char *pending_setting_message(settings_menu::Kind kind) noexcept
{
    using settings_menu::Kind;
    switch (kind)
    {
    case Kind::toggle: return "This toggle is pending on PS5.";
    case Kind::number: return "This numeric control is pending on PS5.";
    case Kind::text: return "Text entry for this setting is pending on PS5.";
    case Kind::select: return "This selector is pending on PS5.";
    default: return "This action is pending on PS5.";
    }
}

// Shared reference choice renderer: view-only; input and commit/cancel stay
// in the existing settings/browser handlers. At most ten rows fit above footer.
template<class Label>
void draw_reference_choice(screen::Canvas &c,const char *title,int count,int preview,int committed,
                           bool numeric,const char *saved,const char *message,Label label) noexcept
{
    namespace d=dialog_style;
    const int height=!count?250:numeric?320:d::list_height(count);
    const int top=d::top(height);
    d::panel_frame(c,height);
    char shown[192];
    c.text(d::x+48.f,top+58.f,fit(title,980,shown,sizeof shown,font::medium,36),
           font::medium,36,home_style::ink);
    if(!count) {
        c.text(d::x+48.f,top+123.f,fit(message,980,shown,sizeof shown,font::regular,28),
               font::regular,28,Color::muted);
    } else {
        char current[192];snprintf(current,sizeof current,"Saved: %s",saved);
        c.text(d::x+48.f,top+104.f,fit(current,850,shown,sizeof shown,font::regular,24),
               font::regular,24,home_style::ink);
        if(numeric) {
            char v[128];label(preview,v,sizeof v);
            home_style::centered(c,960,top+184,v,40);
            constexpr int start=d::x+80, span=d::width-160;
            const int pos=d::slider_offset(preview,count,span);
            c.round_rect(start,top+222,span,6,3,d::edge);
            if(pos>0) c.round_rect(start,top+222,pos,6,3,home_style::ink);
            c.circle(start+pos,top+225,11,home_style::ink);
            char bound[128];label(0,bound,sizeof bound);
            c.text(start,top+264.f,bound,font::regular,22,Color::muted);
            label(count-1,bound,sizeof bound);
            c.text(start+span-screen::Canvas::text_width(bound,font::regular,22),top+264.f,bound,font::regular,22,Color::muted);
        } else {
            const int first=d::first_visible(preview,count);
            if(count>d::max_rows) {
                char position[32];snprintf(position,sizeof position,"%d / %d",preview+1,count);
                c.text(d::x+d::width-48-screen::Canvas::text_width(position,font::medium,24),top+104.f,
                       position,font::medium,24,home_style::ink);
            }
            const int row_top=top+126;
            for(int i=first;i<std::min(count,first+d::max_rows);++i) {
                const int y=row_top+(i-first)*d::row_h;
                d::choice_row(c,y,i==preview);
                char value[192];label(i,value,sizeof value);
                c.text(d::x+54.f,y+41.f,fit(value,800,shown,sizeof shown,font::medium,30),
                       font::medium,30,home_style::ink);
                if(i==committed) c.text(d::x+d::width-158.f,y+41.f,"Current",font::regular,23,home_style::ink);
            }
            d::scroll(c,row_top,count,first);
        }
    }
    home_style::centered(c,960,top+height-21,
        !count?"Cross or Circle back":numeric?"Left / Right adjust    Cross save    Circle cancel":
        "Up / Down select    Cross save    Circle cancel",22);
}

void draw_setting_detail(screen::Canvas &c) noexcept
{
    draw_settings_overlay(c);
    if(settings::get().reference_home)
    {
        const auto &r=selected_setting();
        const int count=setting_choices(r.action), current=current_choice(r.action);
        char saved[128]{};
        if(count && current>=0 && current<count) choice_label(r.action,current,saved,sizeof saved);
        else if(count) setting_value(r.action,saved,sizeof saved);
        draw_reference_choice(c,r.title,count,g_setting_choice,current,r.kind==settings_menu::Kind::number,
                              saved,pending_setting_message(r.kind),
                              [&](int i,char *v,std::size_t n){choice_label(r.action,i,v,n);});
        return;
    }
    const auto &row = selected_setting();
    const int count = setting_choices(row.action);
    const bool numeric = row.kind == settings_menu::Kind::number && count;
    const int height = numeric ? 260 : count ? 181 + count * 66 : 240;
    const int top = (screen::height - height) / 2;
    c.rect(0, 90, screen::width, 918, Color::bg, 183);
    c.round_rect(524, top, 872, height, 20, Color::surface2);
    c.round_frame(524, top, 872, height, 20, 2, Color::line);
    char title[128];
    c.text(576.f, static_cast<float>(top + 64), fit(row.title, 776, title, sizeof title, font::semibold, 31),
           font::semibold, 31, Color::text);
    if (!count)
    {
        c.text(576.f, static_cast<float>(top + 130), pending_setting_message(row.kind),
               font::regular, 25, Color::muted);
    }
    else if (numeric)
    {
        char value[40], saved[40], current[80];
        choice_label(row.action, g_setting_choice, value, sizeof value);
        choice_label(row.action, current_choice(row.action), saved, sizeof saved);
        snprintf(current, sizeof current, "Current: %s", saved);
        constexpr int x = 576, width = 758;
        c.text(x, static_cast<float>(top + 125), value, font::semibold, 30, Color::text);
        c.text(1150.f, static_cast<float>(top + 125), current, font::regular, 22, Color::muted);
        c.round_rect(x, top + 159, width, 8, 4, Color::line2);
        c.circle(x + static_cast<float>(width * g_setting_choice) / (count - 1), top + 163.f, 9.f, Color::accent);
    }
    else
    {
        const int current = current_choice(row.action);
        for (int i = 0; i < count; ++i)
        {
            const int y = top + 94 + i * 66;
            if (i == g_setting_choice)
                c.round_rect(561, y, 798, 59, 10, Color::hover);
            char value[64]{};
            choice_label(row.action, i, value, sizeof value);
            c.text(585.f, static_cast<float>(y + 40), value, font::medium, 26, Color::text);
            if (i == current)
                c.text(1195.f, static_cast<float>(y + 39), "Current", font::regular, 20, Color::accent);
        }
    }
    c.text(576.f, static_cast<float>(top + height - 24),
           numeric ? "Left / Right adjust    Cross save    Circle cancel" :
           count ? "Cross save    Circle cancel" : "Cross or Circle back",
           font::regular, 20, Color::muted);
}

void draw_resume_prompt(screen::Canvas &c) noexcept
{
    c.rect(0, 0, screen::width, screen::height, Color::bg, 140);
    c.round_rect(540, 300, 840, 396, 18, Color::surface2);
    c.round_frame(540, 300, 840, 396, 18, 2, Color::line);
    c.text(590.f, 363.f, "Resume video playback?", font::semibold, 32, Color::text);
    char title[112];
    c.text(590.f, 410.f, fit(g_resume_title, 750, title, sizeof title, font::regular, 22),
           font::regular, 22, Color::muted);
    double offset = 0;
    (void)settings::resume_for(g_resume_path, &offset, nullptr);
    const auto seconds = static_cast<unsigned>(std::clamp(offset, 0.0, 35999999.0));
    char label[48];
    snprintf(label, sizeof label, "Continue from %u:%02u", seconds / 60, seconds % 60);
    for (int i = 0; i < 2; ++i)
    {
        const int y = 438 + 72 * i;
        if (i == g_resume_choice)
            c.round_rect(572, y, 776, 60, 10, Color::hover);
        c.text(598.f, static_cast<float>(y + 39), i == 0 ? label : "Play from beginning",
               font::medium, 24, Color::text);
    }
    c.text(590.f, 659.f, "Cross play    Circle cancel", font::regular, 20, Color::muted);
}

void draw_torrent_settings_overlay(screen::Canvas &c) noexcept
{
    constexpr const char *labels[torrent_setting_count] = {
        "Cache storage location", "Cache size", "Read-ahead cache", "Preload cache before play",
        "Connections limit", "Concurrent requests per peer", "Peer block timeout", "Retrackers mode"
    };
    const auto &d = settings::get();
    char values[torrent_setting_count][64]{};
    setting_value(15, values[0], sizeof values[0]);
    const auto limit = torrent::cache_limit_mib(static_cast<torrent::CacheStorage>(d.torrent_cache_path));
    if (d.torrent_cache_mib)
        snprintf(values[1], sizeof values[1], "%u MiB", std::min(d.torrent_cache_mib, limit));
    else
        copy_text(values[1], sizeof values[1], "Auto");
    snprintf(values[2], sizeof values[2], "%u%% ahead / %u%% behind", d.torrent_read_ahead,
             100 - d.torrent_read_ahead);
    if (d.torrent_preload < 0)
        copy_text(values[3], sizeof values[3], "Auto (2 pieces)");
    else if (d.torrent_preload == 0)
        copy_text(values[3], sizeof values[3], "Off (first piece only)");
    else
        snprintf(values[3], sizeof values[3], "%d%%", d.torrent_preload);
    snprintf(values[4], sizeof values[4], "%u", d.torrent_connections);
    snprintf(values[5], sizeof values[5], "%u", d.torrent_requests);
    snprintf(values[6], sizeof values[6], "%u seconds", d.torrent_block_timeout);
    copy_text(values[7], sizeof values[7], settings_menu::retracker_labels[d.torrent_retrackers]);

    c.rect(0, 0, screen::width, screen::height, Color::bg, 140);
    c.round_rect(300, 95, 1320, 890, 20, Color::surface);
    c.round_frame(300, 95, 1320, 890, 20, 2, Color::accent, 180);
    c.text(355.f, 164.f, "Torrent settings", font::semibold, 34, Color::text);
    c.text(355.f, 207.f, "Cache and peer limits apply to the next large Matroska transfer.",
           font::regular, 20, Color::muted);
    for (int i = 0; i < torrent_setting_count; ++i)
    {
        const int y = 254 + i * 75;
        const bool selected = i == g_torrent_settings_row;
        if (selected) c.round_rect(350, y, 1220, 66, 11, Color::hover);
        c.text(382.f, static_cast<float>(y + 42), labels[i], font::medium, 24,
               selected ? Color::text : Color::muted);
        c.text(1060.f, static_cast<float>(y + 42), values[i], font::mono_medium, 23, Color::accent);
    }
    if (g_torrent_settings_row == 7)
        c.text(355.f, 891.f, "Retrackers use /data/movian/trackers.txt or the built-in defaults.",
               font::regular, 20, Color::muted);
    c.text(355.f, 932.f, "Up/Down select    Left/Right adjust    Triangle defaults    Circle back",
           font::regular, 20, Color::muted);
}

void draw_action_menu(screen::Canvas &c, const char *title, const char *subtitle,
                      std::span<const MenuEntry> entries, int selection) noexcept
{
    c.rect(0, 0, screen::width, screen::height, Color::bg, 145);
    c.round_rect(1008, 100, 852, 878, 16, Color::surface);
    c.text(1054.f, 169.f, title, font::semibold, 38, Color::text);
    char shown[192];
    c.text(1054.f, 213.f, fit(subtitle, 730, shown, sizeof shown, font::regular, 20),
           font::regular, 20, Color::muted);
    constexpr int visible = 11;
    const int size = static_cast<int>(entries.size());
    const int first = std::max(0, selection - visible + 1);
    for (int i = first; i < std::min(size, first + visible); ++i)
    {
        const auto &entry = entries[i];
        const int y = 244 + (i - first) * 62;
        if (i == selection)
        {
            c.round_rect(1034, y, 800, 57, 10, Color::hover);
            c.rect(1034, y + 8, 4, 41, Color::accent);
        }
        const char *label = entry.label;
        char dynamic_label[64];
        if (entry.id == MenuAction::resume)
        {
            double offset = 0;
            (void)settings::resume_for(g_item_path, &offset, nullptr);
            const auto seconds = static_cast<unsigned>(offset);
            snprintf(dynamic_label, sizeof dynamic_label, "Continue from %u:%02u", seconds / 60, seconds % 60);
            label = dynamic_label;
        }
        char value[64]{};
        if (entry.id == MenuAction::pause && player::active()) label = player::playing() ? "Pause" : "Play";
        if (entries.data() == g_sidebar_visible)
        {
            if (entry.id == MenuAction::repeat) copy_text(value, sizeof value, settings::repeat_label());
            if (entry.id == MenuAction::shuffle) copy_text(value, sizeof value, settings::get().shuffle ? "on" : "off");
            if (entry.id == MenuAction::volume) snprintf(value, sizeof value, "%d%%", settings::get().volume);
            if (entry.id == MenuAction::page_layout || entry.id == MenuAction::sort_on)
                copy_text(value, sizeof value, browser_choices(entry.id)[current_browser_choice(entry.id)]);
            if (entry.id == MenuAction::folders_first || entry.id == MenuAction::supported_only)
            {
                const auto prefs = settings::browser_prefs(g_stack[g_depth].path);
                const bool on = entry.id == MenuAction::folders_first ? prefs.folders_first : prefs.supported_only;
                copy_text(value, sizeof value, on ? "on" : "off");
            }
        }
        c.text(1071.f, static_cast<float>(y + 37), label, font::medium, 25,
               i == selection ? Color::text : Color::muted);
        if (value[0])
            c.text(1633.f, static_cast<float>(y + 36), value, font::medium, 22, Color::accent);
    }
    if (size > visible)
    {
        const int height = visible * 62;
        const int thumb = height * visible / size;
        c.rect(1836, 244, 3, height, Color::line);
        c.rect(1836, 244 + (height - thumb) * first / (size - visible), 3, thumb, Color::accent);
    }
}

void draw_plugin_details(screen::Canvas &c) noexcept
{
    const bool package = g_plugin_detail == PluginDetail::repository;
    const char *title = package ? g_detail_item.title : g_detail_plugin.title;
    const char *synopsis = package ? g_detail_item.detail : g_detail_plugin.synopsis;
    const char *version = package ? g_detail_item.version : g_detail_plugin.version;
    // Field order and single button from the installed flat plugin_details.view.
    // Controller shortcuts remain in the catalog, outside the native detail UI.
    const bool reference=reference_browser();
    if(reference) reference_browser_header(c,title,"");
    else c.rect(0, 0, screen::width, screen::height, Color::bg);
    char shown[176];
    const auto *installed = detail_installed();
    const char *author = package ? g_detail_item.author : g_detail_plugin.author;
    const auto fitted = fit(title, 1600, shown, sizeof shown, font::semibold, 38);
    if(!reference)
        c.text((screen::width-c.text_width(fitted,font::semibold,38))/2, 76.f, fitted,
               font::semibold, 38, Color::text);
    // Keep an explicit icon column; label/value columns may never cross it.
    if(reference) (void)draw_selected_artwork(c,96,182,240,240);
    else (void)draw_selected_artwork(c,58,190,240,190);
    const int synopsis_x=reference?390:342, value_x=reference?760:342;
    c.text(float(synopsis_x),244.f,fit(synopsis,1824-synopsis_x,shown,sizeof shown,font::regular,27),
           font::regular,27,Color::muted);
    int y=300;
    auto field=[&](const char *label,const char *value) {
        const float label_x=reference?390.f:306-c.text_width(label,font::regular,27);
        c.text(label_x,float(y),label,font::regular,27,Color::muted);
        c.text(float(value_x),float(y),fit(value,1824-value_x,shown,sizeof shown,font::regular,27),font::regular,27,Color::text);
        y+=52;
    };
    const bool included=installed && !plugins::removable(*installed);
    field("Status:",included ? "Included (read-only)" : installed ? "Installed" : "Not installed");
    field("Author:",author);
    if(installed && installed->version[0])
        field(included ? "Included version:" : "Installed version:",installed->version);
    char seed_version[24]{};
    const char *id=package ? g_detail_item.id : g_detail_plugin.id;
    if(installed && !included && plugins::included_version(id,seed_version,sizeof seed_version) &&
       std::strcmp(seed_version,installed->version))
        field("Included version:",seed_version);
    if(g_plugin_detail != PluginDetail::installed && *version) field("Available version:",version);
    const auto actions=plugin_detail_actions();
    if(!actions.empty()) {
        const int action_x=reference?390:324;
        c.rect(action_x,y-12,240,76,reference?home_style::focus:Color::hover);
        c.text(float(action_x+20),float(y+36),actions.front().label,font::semibold,28,Color::text);
    }
    c.text(58.f,1028.f,"Circle  Back",font::regular,22,Color::muted);
}

void draw_cookie_bridge(screen::Canvas &c) noexcept
{
    reference_browser_header(c,g_bridge.temporary?"Temporary Cookie Bridge":"Cookie Bridge",
        g_bridge.temporary?"Memory only · not remembered after restart · authorized session only":
                           "Local only · use your own authorized session");
    char shown[192];
    c.text(96.f,230.f,fit(g_bridge.plugin.title,1720,shown,sizeof shown,font::medium,32),
           font::medium,32,Color::text);
    if(g_bridge_job.busy) {
        c.text(96.f,340.f,g_bridge.temporary?"Working with temporary session…":"Working with private session storage…",font::medium,30,Color::text);
        c.text(96.f,400.f,"Wait for the confirmed operation to finish.",font::regular,25,Color::muted);
        return;
    }
    if(g_bridge.confirming) {
        const bool importing=g_bridge.action==cookie_bridge_ui::Action::import;
        const char *question=g_bridge.temporary?
            (importing?"Use this temporary session for this plugin and exact HTTPS origin?":
                       "Clear only the temporary session for this origin?"):
            (importing?"Replace all stored cookies for this exact HTTPS origin?":"Clear all stored cookies for this exact HTTPS origin?");
        c.text(96.f,340.f,question,font::medium,30,Color::text);
        // Confirm the entire exact origin; never ellipsize an authorization scope.
        const float origin_width=screen::Canvas::text_width(g_bridge.origin,font::regular,28);
        const int origin_px=origin_width>1720.f?std::max(16,static_cast<int>(28.f*1720.f/origin_width)):28;
        c.text(96.f,410.f,g_bridge.origin,font::regular,origin_px,Color::text);
        if(g_bridge.action==cookie_bridge_ui::Action::import) {
            char info[96];snprintf(info,sizeof info,"%zu staged bytes · lifetime %s · root path /",
                                    g_bridge.length,cookie_bridge_ui::lifetime_labels[g_bridge.lifetime]);
            c.text(96.f,475.f,info,font::regular,26,Color::muted);
        }
        if(g_bridge.temporary)c.text(96.f,530.f,"Memory only. Existing stored session is not changed by this action.",
                                     font::regular,25,Color::muted);
        c.text(96.f,600.f,"Cross confirm    Circle discard",font::medium,30,Color::text);
        return;
    }
    const char *labels[]{"Exact HTTPS origin","Lifetime","Add masked pair","Append masked chunk",
                         "Discard staged input",g_bridge.temporary?"Check temporary session":"Check stored session",
                         g_bridge.temporary?"Use temporary session":"Import / replace",
                         g_bridge.temporary?"Clear temporary only":"Clear selected origin"};
    char staged[64],status[128];
    snprintf(staged,sizeof staged,"%zu staged bytes",g_bridge.length);
    if(g_bridge.status_known) {
        const auto remaining=g_bridge.status.earliest_expiry-time(nullptr);
        if(g_bridge.temporary) {
            const auto left=g_bridge.status.temporary_expires-time(nullptr);
            if(g_bridge.status.temporary_active&&left>0)
                snprintf(status,sizeof status,"%u temporary · session ends in %lld min",g_bridge.status.count,
                         static_cast<long long>(left/60));
            else copy_text(status,sizeof status,"No active temporary session");
        } else if(g_bridge.status.count)
            snprintf(status,sizeof status,"%u stored · earliest expiry in %lld min",g_bridge.status.count,
                     static_cast<long long>(std::max<std::int64_t>(0,remaining)/60));
        else copy_text(status,sizeof status,"0 stored");
    } else copy_text(status,sizeof status,"Not checked");
    const char *values[]{g_bridge.origin[0]?g_bridge.origin:"Not set",cookie_bridge_ui::lifetime_labels[g_bridge.lifetime],
                        staged,staged,"",status,"",""};
    for(int i=0;i<8;++i) {
        const int y=265+i*76;
        browser_style::row(c,96,y,1728,74,g_bridge.selection==i);
        c.text(126.f,y+48.f,labels[i],font::medium,30,home_style::ink);
        const auto *v=fit(values[i],920,shown,sizeof shown,font::regular,25);
        c.text(1790-screen::Canvas::text_width(v,font::regular,25),y+48.f,v,font::regular,25,home_style::ink);
    }
    c.text(96.f,923.f,"For a long pair, append masked chunks of at most 119 characters. No value is shown.",
           font::regular,23,Color::muted);
    c.text(96.f,960.f,g_bridge.temporary?"Temporary count is not proof of login. Stored sessions are not changed.":
           "Stored count is not proof of login. Cookies use the selected origin and finite lifetime.",
           font::regular,23,Color::muted);
}

void draw_browser_choices(screen::Canvas &c) noexcept
{
    const auto &entry = g_sidebar_visible[g_sidebar_row];
    const auto choices = browser_choices(entry.id);
    if(settings::get().reference_home)
    {
        const int current=current_browser_choice(entry.id);
        draw_reference_choice(c,entry.label,static_cast<int>(choices.size()),g_browser_choice,current,false,
                              choices[current],"", [&](int i,char *v,std::size_t n){copy_text(v,n,choices[i]);});
        return;
    }
    c.rect(0, 0, screen::width, screen::height, Color::bg, 145);
    c.round_rect(1010, 124, 850, 160 + static_cast<int>(choices.size()) * 68, 18, Color::surface);
    c.text(1060.f, 192.f, entry.label, font::semibold, 36, Color::text);
    for (int i = 0; i < static_cast<int>(choices.size()); ++i)
    {
        const int y = 229 + i * 68;
        if (i == g_browser_choice)
            c.round_rect(1040, y, 790, 60, 9, Color::hover);
        c.text(1072.f, y + 39.f, choices[i], font::medium, 26, Color::text);
        if (i == current_browser_choice(entry.id))
            c.text(1700.f, y + 38.f, "Current", font::regular, 20, Color::accent);
    }
}

void draw_menu_info(screen::Canvas &c) noexcept
{
    c.rect(0, 0, screen::width, screen::height, Color::bg, 160);
    c.round_rect(370, 208, 1180, 672, 18, Color::surface);
    c.text(422.f, 286.f, g_menu_info_title, font::semibold, 38, Color::text);
    for (int i = 0; i < menu_info_lines; ++i)
    {
        char shown[192];
        c.text(422.f, 350.f + i * 55.f, fit(g_menu_lines[i], 1070, shown, sizeof shown, font::regular, 23),
               font::regular, 23, Color::muted);
    }
}

void draw_status_strip(screen::Canvas &c) noexcept
{
    const std::uint64_t ms = screen::now_ms() - g_started_ms;
    char line[160];
    snprintf(line, sizeof line, "title %s   uptime %llu s   %s   vdec %s", kTitleId,
             static_cast<unsigned long long>(ms / 1000), title_access::mode(), hwdec_status());
    c.text(48.f, 980.f, line, font::mono_medium, 16, Color::faint);
}
// All exit work runs on the UI thread. Workers keep their objects until their
// completion flag is acquired and their thread has joined; no pthread_cancel.
enum class QuitState { idle, draining, requested };
QuitState g_quit = QuitState::idle;
void request_quit() noexcept
{
    if (g_quit != QuitState::idle) return;
    g_quit = QuitState::draining;
    g_torrent_job.cancel.store(true, std::memory_order_release);
    g_plugin_job.dismissed = true;
    g_file_inspection.dismissed = true;
    g_bridge.erase();
    // close() persists playback resume and releases the decoder's cache reader.
    player::close();
    network::begin_shutdown();
    diagnostics::record("ui", "Quit requested; waiting for owned workers");
}
void advance_quit() noexcept
{
    if (g_quit != QuitState::draining) return;
    auto join_ready = [](auto &job) {
        if (job.busy && job.ready.load(std::memory_order_acquire)) {
            pthread_join(job.thread, nullptr);
            job.busy = false;
        }
        return !job.busy;
    };
    // Evaluate each independently so an unfinished plugin cannot delay joining
    // another completed worker. Do not apply results or start replacement jobs.
    const bool plugin_done = join_ready(g_plugin_job);
    const bool artwork_done = join_ready(g_artwork_job);
    const bool bridge_done = join_ready(g_bridge_job);
    const bool inspection_done = join_ready(g_file_inspection);
    const bool torrent_done = join_ready(g_torrent_job);
    const bool network_done = network::is_quiescent();
    // A native IME owns its buffer until it has finished closing. Discard its
    // result without launching a login, network request or plugin callback.
    const bool keyboard_done = keyboard::poll() != keyboard::State::open;
    if (!plugin_done || !artwork_done || !inspection_done || !torrent_done ||
        !network_done || !keyboard_done || !bridge_done) return;
    clear_login(g_plugin_job);
    plugins::temporary_cookie_bridge_clear_all();
    g_bridge.reset();plugins::cookie_bridge::wipe(g_bridge_job.header,sizeof g_bridge_job.header);g_bridge_job.length=0;
    if(g_overlay==Overlay::cookie_bridge)g_overlay=Overlay::plugin_details;
    image::unload(g_artwork_job.result);
    g_torrent_job.stream.reset();
    keyboard::clear();
    g_network_keyboard = -1;
    g_settings_keyboard = g_home_keyboard = g_torrent_peer_input = g_media_folder_keyboard = false;
    g_login_input = LoginInput::none;
    g_plugin_text_key[0] = 0;
    g_plugin_search_route[0] = 0;
    settings::save();
    const bool saved_network = network::save();
    diagnostics::record("ui", "Quit workers joined; network settings saved=%d", saved_network);
    // The successful request may return before the shell closes the title.
    // Remain in the main loop with live globals and never return from main.
    g_quit = QuitState::requested;
    const int result = title_access::request_exit();
    if (result < 0) {
        g_quit = QuitState::idle;
        const bool resumed = network::cancel_shutdown();
        diagnostics::record("ui", "Shell exit failed result=%d; network resumed=%d", result, resumed);
        screen::notify("Could not close Movian. Please try Quit again.");
    }
}
#include "ui_stpp.inc"

struct BridgeEndpoint {
    bool dual = false;
    bool set = false;
    char ip[16]{};
    std::uint16_t port = 0;
};

BridgeEndpoint &bridge_endpoint() noexcept
{
    static BridgeEndpoint endpoint;
    return endpoint;
}

bool bridge_ipv4(const char *begin, const char *end, char out[16]) noexcept
{
    const auto length = static_cast<std::size_t>(end - begin);
    if (length < 7 || length > 15) return false;
    unsigned octets[4]{};
    int index = 0;
    const char *cursor = begin;
    while (index < 4) {
        if (cursor >= end || *cursor < '0' || *cursor > '9') return false;
        const char *start = cursor;
        unsigned value = 0;
        while (cursor < end && *cursor >= '0' && *cursor <= '9') {
            value = value * 10u + static_cast<unsigned>(*cursor - '0');
            if (value > 255 || cursor - start > static_cast<std::ptrdiff_t>(2)) return false;
            ++cursor;
        }
        if (cursor - start > static_cast<std::ptrdiff_t>(1) && *start == '0') return false;
        octets[index++] = value;
        if (index < 4) {
            if (cursor >= end || *cursor != '.') return false;
            ++cursor;
        }
    }
    if (cursor != end) return false;
    std::snprintf(out, 16, "%u.%u.%u.%u", octets[0], octets[1], octets[2], octets[3]);
    return std::memcmp(out, begin, length) == 0 && out[length] == 0;
}

bool bridge_port(const char *begin, const char *end, std::uint16_t &port) noexcept
{
    if (begin == end || *begin == '0') return false;
    unsigned value = 0;
    for (const char *cursor = begin; cursor != end; ++cursor) {
        if (*cursor < '0' || *cursor > '9') return false;
        value = value * 10u + static_cast<unsigned>(*cursor - '0');
        if (value > 65535) return false;
    }
    if (!value) return false;
    port = static_cast<std::uint16_t>(value);
    return true;
}

// Exact bytes: PPSA99456\n<dotted IPv4>\n<port>\n
bool bridge_request(const char *data, std::size_t size, char ip[16], std::uint16_t &port) noexcept
{
    constexpr char title[] = "PPSA99456\n";
    constexpr std::size_t title_len = sizeof(title) - 1;
    if (size < title_len + 9 || size > 64 || std::memchr(data, '\0', size)) return false;
    if (std::memcmp(data, title, title_len) != 0) return false;
    const char *ip_begin = data + title_len;
    const char *ip_end = static_cast<const char *>(std::memchr(ip_begin, '\n', size - title_len));
    if (!ip_end || !bridge_ipv4(ip_begin, ip_end, ip)) return false;
    const char *port_begin = ip_end + 1;
    const char *limit = data + size;
    const char *port_end = static_cast<const char *>(
        std::memchr(port_begin, '\n', static_cast<std::size_t>(limit - port_begin)));
    if (!port_end || port_end + 1 != limit) return false;
    return bridge_port(port_begin, port_end, port);
}

void reject_bridge_request() noexcept
{
    static bool logged = false;
    if (logged) return;
    logged = true;
    if (FILE *file = std::fopen(MOVIAN_DOWNLOAD0 "/movian-dns.txt", "a")) {
        std::fputs("[movian-stpp] outbound rejected\n", file);
        std::fclose(file);
    }
}

void consider_bridge_request() noexcept
{
    auto &endpoint = bridge_endpoint();
    if (endpoint.set) return;
    constexpr const char *path = MOVIAN_DOWNLOAD0 "/movian-stpp-bridge.request";
    struct stat st{};
    if (stat(path, &st) != 0) return;
    std::size_t size = 0;
    char *data = nullptr;
    const bool sized = S_ISREG(st.st_mode) && st.st_size > 0 &&
                       static_cast<std::uint64_t>(st.st_size) <= 64;
    if (sized) data = input::read_bounded(path, 64, size);
    char ip[16]{};
    std::uint16_t port = 0;
    // Only the one-shot bridge file can request a second client.
    const bool dual = data && size >= 5 && std::memcmp(data + size - 5, "dual\n", 5) == 0;
    const bool match = data && size == static_cast<std::size_t>(st.st_size) &&
                       bridge_request(data, size - (dual ? 5 : 0), ip, port);
    std::free(data);
    if (!match) {
        reject_bridge_request();
        return;
    }
    if (unlink(path) != 0) return;
    std::snprintf(endpoint.ip, sizeof endpoint.ip, "%s", ip);
    endpoint.port = port;
    endpoint.dual = dual;
    endpoint.set = true;
}


// Development-mode port map (owner 2026-12-14): once at startup, bind() a small set of ports and record the
// result in /download0/movian-bindmap.txt. bind_errno 0 = free, 48 (EADDRINUSE) = allowed but taken,
// 13 (EACCES) = denied by the sandbox. Full map of the larger set tried earlier: docs/VISIBILITY.md.
void log_bind_matrix(const char *path) noexcept
{
    struct Probe { int type; unsigned port; };
    // The high-port cutoff is settled. Only sample permitted title ports.
    const Probe probes[] = {{SOCK_STREAM, 7777}, {SOCK_STREAM, 12000}, {SOCK_STREAM, 12001},
                            {SOCK_STREAM, 12010}, {SOCK_STREAM, diagnostics::port}, {SOCK_STREAM, 30000},
                            {SOCK_DGRAM, 1900}, {SOCK_DGRAM, 5353}, {SOCK_DGRAM, 6881},
                            {SOCK_DGRAM, 12000}, {SOCK_DGRAM, diagnostics::port}};
    FILE *map = fopen(path, "w");
    if (!map) {
        append_log("[movian-stpp] cannot create bind map");
        return;
    }
    for (const auto &probe : probes) {
        int fd = socket(AF_INET, probe.type, 0);
        int socket_errno = fd < 0 ? errno : 0, bind_errno = -1;
        if (fd >= 0) {
            sockaddr_in sa{};
            sa.sin_family = AF_INET;
            sa.sin_port = htons(static_cast<uint16_t>(probe.port));
#if defined(__PROSPERO__)
            sa.sin_len = sizeof(sa);
#endif
            sa.sin_addr.s_addr = htonl(INADDR_ANY);
            bind_errno = bind(fd, reinterpret_cast<sockaddr *>(&sa), sizeof(sa)) ? errno : 0;
            close(fd);
        }
        fprintf(map, "%s %u socket_errno=%d bind_errno=%d\n", probe.type == SOCK_STREAM ? "tcp" : "udp", probe.port, socket_errno, bind_errno);
    }
    if (fclose(map)) append_log("[movian-stpp] bind map write failed");
}

// Prefer the documented STPP ports, then a short-lived low port.
bool listen_on_allowed_port() noexcept
{
    for (std::uint16_t port = 12000; port <= 12010; ++port)
        if (g_property_server.start(port, "0.0.0.0")) return true;
    const unsigned seed = static_cast<unsigned>(screen::now_ms());
    for (unsigned i = 0; i < network::dynamic_attempts; ++i) {
        const auto port = network::dynamic_port(seed, i);
        if (network::config().ftp_port != port && g_property_server.start(port, "0.0.0.0")) return true;
    }
    return false;
}

void start_property_server() noexcept
{
    consider_bridge_request();
    const auto &bridge = bridge_endpoint();
    if (bridge.set) {
        (void)network::initialize_native();
        g_property_server.connect_peer(bridge.ip, bridge.port, bridge.dual);
        return;
    }
    const auto previous = g_property_server.error();
    static bool probed = false;
    if (!probed) {
        log_bind_matrix(MOVIAN_DOWNLOAD0 "/movian-bindmap.txt");
        probed = true;
    }
    const bool listening = listen_on_allowed_port();
    const auto error = g_property_server.error();
    // A denied bind retries every five seconds. Record only state changes.
    if (!listening && error == previous) return;
    char line[128];
    snprintf(line, sizeof line, "listen=%d port=%u error=%s", listening, unsigned(g_property_server.port()),
             listening ? "none" : error.c_str());
    if (listening) {
        if (FILE *port_file = fopen(MOVIAN_DOWNLOAD0 "/movian-stpp-port.txt", "w")) {
            fprintf(port_file, "%u\n", unsigned(g_property_server.port()));
            fclose(port_file);
        }
    }
    diagnostics::record("stpp", "%s", line);
    if (settings::get().debug_log) {
        char event[144];
        snprintf(event, sizeof event, "[movian-stpp] %s", line);
        append_log(event);
    }
}
} // namespace

void record_postlift_bind_map(bool acknowledged) noexcept
{
    constexpr auto path = MOVIAN_DOWNLOAD0 "/movian-bindmap-postlift.txt";
    if (acknowledged) log_bind_matrix(path);
    else unlink(path); // A previous launch's results do not describe this process.
}

void load() noexcept
{
    g_started_ms = screen::now_ms();
    mkdir(MOVIAN_DOWNLOAD0, 0777);
    plugins::prepare_file_access();
    // Scan while the startup mounts are readable, even if Plugins is opened later.
    open_plugin_job(PluginJob::Action::catalog, nullptr);
    settings::load();
    network::load();
    if(network::config().ftp_server && !network::restart_server()) screen::notify("FTP server could not start");
    if (settings::get().remote_diagnostics && !diagnostics::enable(true))
    {
        settings::get().remote_diagnostics = false;
        screen::notify("Could not start LAN or FTP diagnostics");
    }
    hwdec_force_software(settings::get().hw_decode ? 0 : 1);
    audio::set_volume(settings::get().volume);
    if (settings::get().debug_log)
        append_log("movian-ps5 playlist start");
    snprintf(g_status, sizeof g_status, "PPSA99456 %s  %s  %s", kVersion, title_access::mode(),
             hwdec_status());
    (void)audio::init();
    enter_videos();
    g_place = Place::home;
    if (settings::get().remote_control) {
        start_property_server();
        publish_properties();
    }
}

void start_seeded_fixture() noexcept
{
    start_seeded_playback_test();
}

bool handle_overlay(unsigned pressed) noexcept
{
    if (g_overlay == Overlay::none)
        return false;
    if (g_overlay == Overlay::menu_info)
    {
        if (pressed & pad::options) g_overlay = Overlay::none;
        else if (pressed & (pad::cross | pad::circle | pad::left)) g_overlay = g_menu_parent;
        return true;
    }
    if (g_overlay == Overlay::plugin_details)
    {
        const auto entries = plugin_detail_actions();
        if (pressed & (pad::circle | pad::left | pad::options))
            g_overlay = Overlay::none;
        else if (pressed & pad::up)
            g_plugin_detail_row = std::max(0, g_plugin_detail_row - 1);
        else if (pressed & pad::down)
            g_plugin_detail_row = std::min(static_cast<int>(entries.size()) - 1, g_plugin_detail_row + 1);
        else if ((pressed & pad::cross) && !entries.empty())
            run_plugin_detail(entries[g_plugin_detail_row]);
        return true;
    }
    if (g_overlay == Overlay::browser_choice)
    {
        const auto &entry = g_sidebar_visible[g_sidebar_row];
        const int last = static_cast<int>(browser_choices(entry.id).size()) - 1;
        if (pressed & (pad::circle | pad::left))
            g_overlay = Overlay::sidebar;
        else if (pressed & pad::options)
            g_overlay = Overlay::none;
        else if (pressed & pad::cross)
        {
            apply_browser_choice(entry.id, g_browser_choice);
            g_overlay = Overlay::sidebar;
        }
        else if (pressed & pad::up)
            g_browser_choice = std::max(0, g_browser_choice - 1);
        else if (pressed & pad::down)
            g_browser_choice = std::min(last, g_browser_choice + 1);
        return true;
    }
    if (g_overlay == Overlay::sidebar)
    {
        const auto &entry = g_sidebar_visible[g_sidebar_row];
        if (pressed & (pad::circle | pad::options) ||
            ((pressed & pad::left) && entry.id != MenuAction::volume))
            g_overlay = Overlay::none;
        else if (pressed & pad::up) g_sidebar_row = std::max(0, g_sidebar_row - 1);
        else if (pressed & pad::down)
            g_sidebar_row = std::min(g_sidebar_row + 1, g_sidebar_count - 1);
        else if (pressed & pad::cross)
            run_sidebar_action(entry);
        else if (entry.id == MenuAction::volume && (pressed & (pad::left | pad::right)))
        {
            auto &volume = settings::get().volume;
            volume = std::clamp(volume + (pressed & pad::left ? -5 : 5), 0, 100);
            audio::set_volume(volume);
            settings::save();
        }
        return true;
    }
    if(g_overlay==Overlay::network_login) {
        const bool smb=!strncmp(g_login_draft.url,"smb2:",5);
        if(pressed & (pad::circle|pad::options)) { g_overlay=Overlay::none; return true; }
        if(pressed & (pad::up|pad::down|pad::left|pad::right)) {
            const int direction=pressed&(pad::up|pad::left)?-1:1;
            g_login_row=std::clamp(g_login_row+direction,0,5);
            if(!smb && g_login_row==2) g_login_row+=direction;
        } else if(pressed & pad::cross) {
            if(g_login_row<3) {
                const char *value=g_login_row==0?g_login_draft.user:g_login_row==1?g_login_draft.password:g_login_draft.domain;
                if(keyboard::open(g_login_row==0?"Username":g_login_row==1?"Password":"Domain","",value,
                                  g_login_row==1?120:95,g_login_row==1))
                    g_network_keyboard=10+g_login_row;
            } else if(g_login_row==3) g_login_draft.remember=!g_login_draft.remember;
            else if(g_login_row==5) g_overlay=Overlay::none;
            else {
                network::config().connections[g_network_slot]=g_login_draft;
                if(!network::save()) screen::notify("Could not save login preferences");
                g_overlay=Overlay::none;
                if(g_place==Place::videos && !std::strcmp(g_stack[g_depth].path,g_login_path)) g_videos_dirty=true;
                else open_home_folder(g_login_path,g_login_draft.url);
            }
        }
        return true;
    }
    if(g_overlay==Overlay::service_discovery){
        if(pressed&(pad::circle|pad::options)){g_service_scan.cancel();g_overlay=Overlay::home_network;}
        else if(pressed&pad::triangle){g_service_row=0;(void)g_service_scan.start();}
        else if(pressed&pad::up)g_service_row=std::max(0,g_service_row-1);
        else if(pressed&pad::down)g_service_row=std::min(std::max(0,g_service_scan.count()-1),g_service_row+1);
        else if((pressed&pad::cross)&&g_service_scan.count()){
            g_service_choice=g_service_scan.result(std::clamp(g_service_row,0,g_service_scan.count()-1));
            g_service_scan.cancel();
            if(g_service_choice.protocol==network::ServiceProtocol::smb){
                if(keyboard::open("SMB share name","Enter a share advertised by your server","",120,false))g_network_keyboard=20;
            }else{
                const int slot=network::add_discovered(g_service_choice,nullptr);
                if(slot<0)screen::notify("Could not save server; check available slots");
                else {g_network_slot=slot;g_network_row=0;g_overlay=Overlay::home_network;}
            }
        }
        return true;
    }
    if (g_overlay == Overlay::home_network)
    {
        if(pressed & (pad::circle|pad::options)) {
            g_scan.cancel();
            g_peer = {};
            g_network_row = 0;
            g_scan_status = "Triangle to find a Movian peer";
            g_overlay=Overlay::none;
        } else if (pressed & pad::triangle) {
            g_network_row = 6;
            g_peer = g_selected_peer = {};
            const bool sent = g_scan.start();
            g_scan_status = sent ? "Searching for Movian..." : "Discovery failed. Triangle to retry";
            append_log(sent ? "STPP discovery sent" : "STPP discovery send failed");
        }
        else if(pressed & (pad::left|pad::right))
            g_network_slot=(g_network_slot+(pressed&pad::left?network::max_connections-1:1))%network::max_connections;
        else if(pressed & pad::up) g_network_row=std::max(0,g_network_row-1);
        else if(pressed & pad::down) g_network_row=std::min(7,g_network_row+1);
        else if((pressed&pad::cross)&&g_network_row==7){g_service_row=0;g_scan.cancel();g_overlay=Overlay::service_discovery;(void)g_service_scan.start();}
        else if ((pressed & pad::cross) && g_network_row == 6) {
            if (g_peer.port) {
                g_selected_peer = g_peer;
                char event[96];
                snprintf(event,sizeof event,"STPP Local network selected port=%u",unsigned(g_selected_peer.port));
                append_log(event);
                screen::notify(g_selected_peer.url);
            }
        }
        else if(pressed & pad::cross) {
            auto &c=network::config().connections[g_network_slot];
            if(g_network_row<4) {
                const char *value=g_network_row==0?c.url:g_network_row==1?c.user:g_network_row==2?c.password:c.domain;
                if(keyboard::open(network_rows[g_network_row],g_network_row==0?"smb2://server/share or ftp://server:port/":"",value,
                                  g_network_row==0?120:g_network_row==2?120:95,g_network_row==2))
                    g_network_keyboard=g_network_row;
            } else if(g_network_row==4) {
                if(!network::valid_url(c.url)) screen::notify("Enter an SMB2 share or FTP address first");
                else {
                    char path[32]; network::root_path(g_network_slot,path,sizeof path);
                    network::invalidate(); g_overlay=Overlay::none;
                    open_home_folder(path,c.url);
                }
            } else {
                c=network::Connection{};
                screen::notify(network::save()?"Saved server removed":"Could not save network settings");
            }
        }
        return true;
    }
    if (g_overlay == Overlay::torrent_settings)
    {
        if (pressed & pad::circle)
            g_overlay = Overlay::settings;
        else if (pressed & pad::options)
            g_overlay = Overlay::none;
        else if (pressed & pad::up)
            g_torrent_settings_row = (g_torrent_settings_row + torrent_setting_count - 1) % torrent_setting_count;
        else if (pressed & pad::down)
            g_torrent_settings_row = (g_torrent_settings_row + 1) % torrent_setting_count;
        else if (pressed & (pad::left | pad::right))
            nudge_torrent_setting(g_torrent_settings_row, pressed & pad::left ? -1 : 1);
        else if (pressed & pad::triangle)
        {
            auto &d = settings::get();
            const settings::Data defaults;
            d.torrent_cache_path = defaults.torrent_cache_path;
            d.torrent_cache_mib = defaults.torrent_cache_mib;
            d.torrent_read_ahead = defaults.torrent_read_ahead;
            d.torrent_preload = defaults.torrent_preload;
            d.torrent_connections = defaults.torrent_connections;
            d.torrent_requests = defaults.torrent_requests;
            d.torrent_block_timeout = defaults.torrent_block_timeout;
            d.torrent_retrackers = defaults.torrent_retrackers;
            settings::save();
        }
        return true;
    }
    if (g_overlay == Overlay::resume_prompt)
    {
        if (pressed & pad::circle)
            g_overlay = g_resume_parent;
        else if (pressed & pad::options)
            g_overlay = Overlay::none;
        else if (pressed & pad::cross)
        {
            g_overlay = Overlay::none;
            play_path(g_resume_path, g_resume_title, g_resume_choice == 1);
        }
        else if (pressed & (pad::up | pad::down))
            g_resume_choice = (pressed & pad::down) ? 1 : 0;
        return true;
    }
    if (g_overlay == Overlay::setting_detail)
    {
        const auto &row = selected_setting();
        const int count = setting_choices(row.action);
        if (pressed & pad::options)
            g_overlay = Overlay::none;
        else if (pressed & pad::circle)
            g_overlay = Overlay::settings;
        else if (pressed & pad::cross)
        {
            if (count) apply_setting_choice(row.action, g_setting_choice);
            g_overlay = Overlay::settings;
        }
        else if (count)
        {
            const unsigned prev = row.kind == settings_menu::Kind::number ? pad::left | pad::up : pad::up;
            const unsigned next = row.kind == settings_menu::Kind::number ? pad::right | pad::down : pad::down;
            const int delta = !!(pressed & next) - !!(pressed & prev);
            g_setting_choice = std::clamp(g_setting_choice + delta, 0, count - 1);
        }
        return true;
    }
    if (g_overlay == Overlay::settings)
    {
        if (pressed & pad::options)
            g_overlay = Overlay::none;
        else if (pressed & (pad::circle | pad::left))
        {
            if (g_settings_subpage)
            {
                g_settings_subpage = nullptr;
                g_settings_row = g_settings_parent_row;
            }
            else if (g_settings_in_category) g_settings_in_category = false;
            else g_overlay = g_settings_from_sidebar ? Overlay::sidebar : Overlay::none;
        }
        else if (!g_settings_in_category)
        {
            if (pressed & (pad::up | pad::down))
            {
                const int count = static_cast<int>(settings_menu::categories.size());
                g_settings_category=navigation::step_index(g_settings_category,pressed & pad::up ? -1 : 1,count,settings::get().wrap_lists);
                g_settings_row = move_setting_row(-1, 1);
            }
            else if (pressed & (pad::cross | pad::right))
                g_settings_in_category = true;
        }
        else if (pressed & (pad::up | pad::down))
            g_settings_row = move_setting_row(g_settings_row, pressed & pad::up ? -1 : 1);
        else if (pressed & (pad::cross | pad::right))
        {
            using namespace settings_menu;
            const auto &row = selected_setting();
            const int count = setting_choices(row.action);
            if (row.kind == Kind::page)
            {
                g_settings_subpage = &row;
                g_settings_parent_row = g_settings_row;
                g_settings_row = move_setting_row(-1, 1);
            }
            else if(row.action==quit) request_quit();
            else if(row.action==network_servers) { g_overlay=Overlay::home_network; }
            else if(row.action==system_name || row.action==ftp_port || row.action==ftp_user || row.action==ftp_password || row.action==custom_repository)
            {
                g_settings_text_action=row.action;
                char port_text[8]; snprintf(port_text,sizeof port_text,"%u",network::config().ftp_port);
                const char *value=row.action==system_name?network::config().system_name:row.action==ftp_port?port_text:
                    row.action==ftp_user?network::config().ftp_user:row.action==ftp_password?network::config().ftp_password:settings::get().custom_repo_url;
                const int limit=row.action==system_name || row.action==ftp_user?95:row.action==ftp_port?5:keyboard::max_length;
                g_settings_keyboard = keyboard::open(row.title, row.action==custom_repository?"https://":"",value,
                                                     limit,row.action==ftp_password);
                if (!g_settings_keyboard) screen::notify("Could not open the repository keyboard");
            }
            else if (row.action == about_info)
            {
                menu_info("Movian for PS5", "");
                snprintf(g_menu_lines[0], sizeof g_menu_lines[0], "Movian HEVC Test %s   PPSA99456", kBuildId);
                copy_text(g_menu_lines[1], sizeof g_menu_lines[1], "Movian media center");
            }
            else if (count || row.action < 0)
            {
                g_setting_choice = count ? std::clamp(current_choice(row.action), 0, count - 1) : 0;
                g_overlay = Overlay::setting_detail;
            }
            else
                setting_nudge(row.action, 1);
        }
        return true;
    }
    if (pressed & (pad::circle | pad::options | pad::left))
    {
        g_overlay = Overlay::none;
        return true;
    }
    const auto entries = context_entries();
    if (pressed & pad::up)
        g_item_row = std::max(0, g_item_row - 1);
    else if (pressed & pad::down)
        g_item_row = std::min(g_item_row + 1, static_cast<int>(entries.size()) - 1);
    else if (pressed & pad::cross)
        run_item_action(entries[g_item_row]);
    return true;
}

bool update_local() noexcept
{
    if(g_service_scan.active()&&g_overlay!=Overlay::service_discovery)g_service_scan.cancel();
    if(network::poll()) {
        g_videos_dirty=true;
        if (g_plugin_import && g_zip_depth && network::is_path(g_zip_stack[g_zip_depth].path))
            scan_plugin_zips();
    }
    const bool file_ready = finish_file_inspection();
    const bool page_ready = finish_plugin_page() || file_ready;
    const bool torrent_ready = finish_torrent_download();
    update_seeded_diagnostics();
    if(bridge_private()) {
        g_remote_pressed=0;
        if(finish_bridge_job()) {g_bridge_last_input=screen::now_ms();return true;}
        if(g_bridge.input!=cookie_bridge_ui::Input::none) {
            const auto state=keyboard::poll();
            if(state==keyboard::State::open) {
                // Never clear a system-owned IME buffer while the dialog is open.
                // Discard the draft immediately on timeout and reject the eventual result.
                if(screen::now_ms()-g_bridge_last_input>=bridge_idle_ms)g_bridge.erase();
                return true;
            }
            const auto field=g_bridge.input;g_bridge.input=cookie_bridge_ui::Input::none;
            bool accepted=false;
            if(state==keyboard::State::accepted && screen::now_ms()-g_bridge_last_input<bridge_idle_ms) {
                accepted=field==cookie_bridge_ui::Input::origin?g_bridge.set_origin(keyboard::text()):
                         g_bridge.stage(keyboard::text(),field==cookie_bridge_ui::Input::pair);
                if(!accepted&&field==cookie_bridge_ui::Input::origin) {
                    g_bridge.origin[0]=0;g_bridge.status_known=false;g_bridge.status={};
                }
            }
            keyboard::clear();g_bridge_last_input=screen::now_ms();
            if(!accepted) {
                g_bridge.erase();
                screen::notify("Entry cancelled, expired or invalid; staged cookies discarded");
            }
            return true;
        }
        if(g_overlay==Overlay::cookie_bridge) {
            bool redraw=false;
            if(!g_bridge_job.busy&&g_bridge.length&&screen::now_ms()-g_bridge_last_input>=bridge_idle_ms) {
                g_bridge.erase();g_bridge.confirming=false;redraw=true;
                screen::notify("Cookie Bridge timed out; staged cookies discarded");
            }
            const unsigned local=pad::poll();
            if(local) {
                g_bridge_last_input=screen::now_ms();
                handle_cookie_bridge(local);
                redraw=true;
            }
            return redraw;
        }
        return false;
    }
    if(g_network_keyboard>=0) {
        const auto state=keyboard::poll();
        if(state==keyboard::State::open) return (player::active() && player::tick()) || page_ready || torrent_ready;
        if(g_network_keyboard==20){
            if(state==keyboard::State::accepted){
                const int slot=network::add_discovered(g_service_choice,keyboard::text());
                if(slot<0)screen::notify("Invalid share or no free server slot");
                else {g_network_slot=slot;g_network_row=0;g_overlay=Overlay::home_network;}
            }
            keyboard::clear();g_network_keyboard=-1;return true;
        }
        if(state==keyboard::State::accepted) {
            const char *text=keyboard::text();
            auto &c=g_network_keyboard>=10?g_login_draft:network::config().connections[g_network_slot];
            const int field=g_network_keyboard>=10?(g_network_keyboard==10?1:g_network_keyboard==11?2:3):g_network_keyboard;
            bool valid=!std::strpbrk(text,"\r\n");
            if(field==0) valid=valid && (!text[0] || network::valid_url(text));
            if(valid) {
                char *dst=field==0?c.url:field==1?c.user:field==2?c.password:c.domain;
                const unsigned cap=field==0?sizeof c.url:field==1?sizeof c.user:field==2?sizeof c.password:sizeof c.domain;
                copy_text(dst,cap,text);
                if(g_network_keyboard<10)
                    screen::notify(network::save()?"Network login saved":"Could not save network login");
            } else screen::notify("Use smb2://server/share or ftp://server:port/folder, without login in the address");
        }
        keyboard::clear(); g_network_keyboard=-1; return true;
    }
    if (g_settings_keyboard)
    {
        const auto state = keyboard::poll();
        if (state == keyboard::State::open)
            return (player::active() && player::tick()) || page_ready || torrent_ready;
        if (state == keyboard::State::accepted) {
            using namespace settings_menu;
            const char *value=keyboard::text();
            if(g_settings_text_action==custom_repository)
                screen::notify(settings::set_custom_repo_url(value)?"Plugin repository saved":"Enter an HTTPS URL without credentials");
            else {
                bool valid=!std::strpbrk(value,"\r\n");
                auto &n=network::config();
                if(g_settings_text_action==ftp_port) {
                    char *end=nullptr; const long port=std::strtol(value,&end,10);
                    valid=valid && value[0] && !*end && network::valid_ftp_port(port);
                    if(valid) n.ftp_port=port;
                } else if(valid) {
                    char *dst=g_settings_text_action==system_name?n.system_name:g_settings_text_action==ftp_user?n.ftp_user:n.ftp_password;
                    copy_text(dst,g_settings_text_action==ftp_password?sizeof n.ftp_password:sizeof n.ftp_user,value);
                }
                if(!valid) screen::notify(g_settings_text_action==ftp_port ?
                    "Choose an unreserved TCP port from 1024 to 30000" : "Enter valid text");
                else {
                    if(n.ftp_server && !network::restart_server()) { n.ftp_server=false; screen::notify("FTP server could not restart"); }
                    screen::notify(network::save()?"Network setting saved":"Could not save network setting");
                }
            }
        }
        keyboard::clear();
        g_settings_keyboard = false;
        return true;
    }
    if(g_media_folder_keyboard) {
        g_remote_pressed=0;
        const auto state=keyboard::poll();
        if(state==keyboard::State::open)return true;
        g_media_folder_keyboard=false;
        if(state==keyboard::State::accepted) {
            char normalized[fs::max_path+1]{};
            const char *input=keyboard::text();
            if(!input||strnlen(input,keyboard::max_length+1)>=static_cast<std::size_t>(keyboard::max_length)||
               !media_paths::normalize(input,normalized))screen::notify("Choose a supported media root or folder (119 characters max)");
            else {
                fs::Entry entries[1];int count=0,error=0;
                if(fs::list_media_directory(normalized,entries,1,&count,&error)!=0) {
                    char notice[96];snprintf(notice,sizeof notice,"Media folder unavailable: %s (%d)",errno_hint(error),error);
                    screen::notify(notice);diagnostics::record("local-media","saved folder unavailable errno=%d",error);
                } else screen::notify(settings::set_media_folder(normalized)?"Media folder saved":"Could not save folder settings");
            }
        }
        keyboard::clear();g_videos_dirty=true;return true;
    }

    if (g_home_keyboard)
    {
        const auto state = keyboard::poll();
        if (state == keyboard::State::open)
            return false;
        g_home_keyboard = false;
        if (state == keyboard::State::accepted)
        {
            const char *query = keyboard::text();
            query += std::strspn(query, " \t\r\n");
            if (*query)
            {
                copy_text(g_home_query, sizeof g_home_query, query);
                std::size_t size = std::strlen(g_home_query);
                while (size && std::strchr(" \t\r\n", g_home_query[size - 1])) --size;
                g_home_query[size] = 0;
                open_home_folder(kSearchUri, "Search");
            }
        }
        keyboard::clear();
        return true;
    }

    if (g_torrent_peer_input)
    {
        const auto state = keyboard::poll();
        if (state == keyboard::State::open)
            return true;
        g_torrent_peer_input = false;
        if (state == keyboard::State::accepted && keyboard::text()[0])
            start_torrent_download(keyboard::text());
        keyboard::clear();
        return true;
    }
    if (g_login_input != LoginInput::none)
    {
        const auto state = keyboard::poll();
        if (state == keyboard::State::open)
            return true;
        const auto field = g_login_input;
        g_login_input = LoginInput::none;
        auto &job = g_plugin_job;
        if (state == keyboard::State::accepted && keyboard::text()[0])
        {
            if (field == LoginInput::username)
            {
                copy_text(job.username, sizeof job.username, keyboard::text());
                keyboard::clear();
                char title[288];
                snprintf(title, sizeof title, "Password for %s", g_login_origin);
                if (keyboard::open(title, "Password", "", 60, true))
                {
                    g_login_input = LoginInput::password;
                    return true;
                }
                append_log("KinoZal.TV password keyboard did not open");
                screen::notify("Password keyboard unavailable");
            }
            else
            {
                copy_text(job.password, sizeof job.password, keyboard::text());
                keyboard::clear();
                open_plugin_job(PluginJob::Action::login, g_login_origin, true);
                if (job.busy)
                {
                    append_log("KinoZal.TV sign-in request queued");
                    return true;
                }
                append_log("KinoZal.TV sign-in request could not start");
            }
        }
        else if (state == keyboard::State::failed)
            append_log("KinoZal.TV sign-in keyboard failed");
        keyboard::clear();
        clear_login(job);
        return true;
    }
    if (g_plugin_search_route[0])
    {
        const auto state = keyboard::poll();
        if (state == keyboard::State::open) return true;
        if (state == keyboard::State::accepted)
        {
            const char *query = keyboard::text();
            query += std::strspn(query, " \t\r\n");
            if (*query)
            {
                char route[sizeof g_plugin_job.url];
                // The plugin handles query encoding after matching its route.
                const int n = snprintf(route, sizeof route, "%s%s", g_plugin_search_route, query);
                if (n > 0 && static_cast<std::size_t>(n) < sizeof route)
                    open_plugin_page(route);
                else
                    screen::notify("Search is too long");
            }
        }
        keyboard::clear();
        g_plugin_search_route[0] = 0;
        return true;
    }
    if (g_plugin_text_key[0])
    {
        const bool iptv_url=!std::strcmp(g_plugin_text_key,"iptv_url=");
        const auto state = keyboard::poll();
        if (state == keyboard::State::accepted)
        {
            const char *text=keyboard::text();
            char assignment[320];
            snprintf(assignment,sizeof assignment,"%s%s",g_plugin_text_key,text?text:"");
            if(iptv_url&&(!text||strnlen(text,keyboard::max_length+1)>=static_cast<std::size_t>(keyboard::max_length)))
                screen::notify("Playlist URL must be shorter than 120 characters");
            else if (plugins::set_option(g_installed_plugins[g_active_plugin], assignment))
                open_plugin_page("#settings", true);
            else
                screen::notify(iptv_url?"Use a direct HTTP(S) playlist URL without credentials or query":"Could not save plugin setting");
            if(iptv_url)plugins::cookie_bridge::wipe(assignment,sizeof assignment);
        }
        if (state != keyboard::State::open) {
            if(iptv_url)keyboard::clear();
            g_plugin_text_key[0] = 0;
        }
        return true;
    }
    const unsigned local_pressed=pad::poll();
    if(g_overlay==Overlay::plugin_details&&(local_pressed&pad::square)) {
        g_remote_pressed=0;
        if(!open_cookie_bridge())screen::notify("Cookie Bridge unavailable for this plugin or while busy");
        return true;
    }
    const unsigned pressed = local_pressed | std::exchange(g_remote_pressed,0u);
    bool dirty = update_plugin_artwork(pressed) || page_ready || torrent_ready || pressed != 0;
    if (g_file_inspection.busy && !g_file_inspection.dismissed) {
        if (pressed & pad::circle) {
            g_file_inspection.dismissed = true;
            g_overlay = Overlay::none;
        }
        return (player::active() && player::tick()) || dirty;
    }
    if (g_place == Place::bittorrent && g_torrent_job.busy)
    {
        static unsigned shown_progress = 0;
        const unsigned progress = g_torrent_job.progress.load(std::memory_order_relaxed);
        dirty |= progress != shown_progress;
        shown_progress = progress;
    }

    if (g_overlay != Overlay::none)
    {
        if(g_overlay==Overlay::service_discovery)dirty=g_service_scan.poll()||dirty;
        if (g_overlay == Overlay::home_network) {
            const auto result = g_scan.poll(g_peer);
            if (result != stpp::Discovery::Result::pending) {
                dirty = true;
                if (result == stpp::Discovery::Result::found)
                    append_log("STPP discovery received 88 bytes v3");
                else {
                    g_scan_status = result == stpp::Discovery::Result::timeout ?
                        "No Movian peer found. Triangle to retry" : "Discovery failed. Triangle to retry";
                    append_log(g_scan_status);
                }
            }
        }
        if (pressed & pad::cross)
            append_log("v73 cross swallowed overlay");
        if (pressed) handle_overlay(pressed);
        return (player::active() && player::tick()) || dirty;
    }

    if (pressed & pad::options)
    {
        open_sidebar();
        return true;
    }

    if (player::active())
    {
        if (!g_auto_advanced && player::ended() &&
            (settings::get().auto_next || settings::get().repeat != 0))
        {
            g_auto_advanced = true;
            if (play_delta(1, settings::get().repeat == 2))
                return true;
            screen::notify("End of folder");
        }
        if ((pressed & pad::l1) && play_delta(-1, true))
            return true;
        if ((pressed & pad::r1) && play_delta(1, true))
            return true;
        const bool closing_torrent = (pressed & pad::circle) && g_torrent_job.busy &&
                                     g_torrent_job.playback_started && avdec::progressive();
        dirty = player::handle(pressed, play_delta) || dirty;
        // Circle can also dismiss a panel without stopping playback.
        if (closing_torrent && !player::active())
            g_torrent_job.cancel = true;
        dirty = player::tick() || dirty;
        return dirty;
    }

    if (g_place == Place::home && (pressed & pad::triangle))
    {
        append_log("HEVC test requested after startup");
        constexpr const char *fixture = MOVIAN_APP0 "/assets/hevc-test.mp4";
        if (!play_path(fixture, "1080p HEVC test", true))
            append_log(g_selected_note);
        return true;
    }

    if (g_place == Place::plugins && g_plugin_job.busy && (pressed & (pad::l1 | pad::r1)))
        g_plugin_job.dismissed = true;
    if (pressed & pad::l1)
        g_place = static_cast<Place>((static_cast<int>(g_place) + place_count - 1) % place_count);
    if (pressed & pad::r1)
        g_place = static_cast<Place>((static_cast<int>(g_place) + 1) % place_count);

    if (g_place == Place::home)
        update_home(pressed);
    else if (g_place == Place::videos)
    {
        if (g_videos_dirty)
            reload_videos();
        const bool grid = browser_grid();
        const int stride = grid ? library_columns : 1;
        const int page = grid ? library_grid_page : rows_in_view;
        const int selected = g_stack[g_depth].selected;
        if ((pressed & pad::up) && (!grid || selected >= library_columns))
            move_selection(-stride,!grid);
        if ((pressed & pad::down) && (!grid || selected / library_columns < (g_row_count - 1) / library_columns))
            move_selection(stride,!grid);
        if (grid && (pressed & pad::left) && selected % library_columns != 0)
            move_selection(-1);
        if (grid && (pressed & pad::right) && selected % library_columns != library_columns - 1)
            move_selection(1);
        if (pressed & pad::l2)
            move_selection(-page);
        if (pressed & pad::r2)
            move_selection(page);
        if (pressed & pad::cross)
            select_row((local_pressed&pad::cross)!=0);
        if ((pressed & pad::square) && g_row_count > 0)
            open_item_menu(g_rows[g_stack[g_depth].selected]);
        if (pressed & pad::circle)
        {
            if (!pop_folder())
                g_place = Place::home;
        }
        if (pressed & pad::triangle)
        {
            network::invalidate();
            g_videos_dirty = true;
            screen::notify("Reloaded folder");
        }
    }
    else if (g_place == Place::plugins)
    {
        update_plugins(pressed);
    }
    else if (g_place == Place::bittorrent)
        update_torrents(pressed);
    else if (pressed & pad::circle)
    {
        g_place = Place::home;
    }

    if (g_place == Place::videos)
    {
        const float target = static_cast<float>(g_stack[g_depth].first * row_h);
        const float gap = target - g_scroll;
        if (gap != 0)
        {
            g_scroll = (gap > -0.5f && gap < 0.5f) ? target : g_scroll + gap * 0.25f;
            dirty = true;
        }
    }

    static std::uint64_t last_tick = 0;
    const std::uint64_t now = screen::now_ms();
    if (now - last_tick > 500)
    {
        last_tick = now;
        dirty = true;
    }
    return dirty;
}

bool update() noexcept
{
    plugins::temporary_cookie_bridge_tick();
    if (g_quit != QuitState::idle) {
        advance_quit();
        if (g_quit == QuitState::requested && g_property_server.port()) g_property_server.stop();
        return true;
    }
    stpp::Command command;
    bool dirty=false;
    // Bound work per frame even when a controller floods valid commands.
    for(unsigned count=0;count<16 && g_property_server.poll(command);++count) {
        property_command(command); dirty=true;
        if (g_quit != QuitState::idle) break;
    }
    if (g_quit == QuitState::idle) dirty=update_local() || dirty;
    if (g_quit != QuitState::idle) {
        advance_quit();
        if (g_quit == QuitState::requested && g_property_server.port()) g_property_server.stop();
        return true;
    }
    if (!settings::get().remote_control && g_property_server.port()) g_property_server.stop();
    if (settings::get().remote_control && !g_property_server.port()) {
        static std::uint64_t retry=0;
        const auto &bridge = bridge_endpoint();
        if (bridge.set) {
            // port() stays 0 while the handshake is in progress. Arm once, then retry.
            if (!retry) retry = screen::now_ms();
            if (screen::now_ms() - retry > 5000 && !g_property_server.port()) {
                retry = screen::now_ms();
                (void)network::initialize_native();
                g_property_server.connect_peer(bridge.ip, bridge.port, bridge.dual);
            }
        } else if (screen::now_ms() - retry > 5000) {
            retry = screen::now_ms();
            start_property_server();
        }
    }
    const auto now=screen::now_ms();
    if(g_property_server.port() && (dirty || now-g_property_published>=200) && now-g_property_published>=100) {
        note_stpp_page();
        publish_properties(); g_property_published=now;
    }
    return dirty;
}

void draw(screen::Canvas &canvas) noexcept
{
    if (g_quit != QuitState::idle) {
        canvas.rect(0, 0, screen::width, screen::height, Color::bg);
        canvas.text(72.f, 170.f, "Closing Movian", font::semibold, 38, Color::text);
        canvas.text(72.f, 232.f, g_quit == QuitState::draining ?
                    "Stopping playback and waiting for background tasks..." :
                    "Waiting for the PS5 to close this title...", font::regular, 24, Color::muted);
        return;
    }
    const bool playing = player::active();
    const bool ref_settings=settings::get().reference_home &&
                            (g_overlay==Overlay::settings || g_overlay==Overlay::setting_detail);
    if (playing)
    {
        player::draw(canvas);
        if (g_overlay == Overlay::none) return;
    }
    else if (!ref_settings)
    {
        // Opaque reference settings do not need the obscured menu scene drawn first.
        const bool ref_home = settings::get().reference_home && g_place == Place::home &&
                              g_overlay == Overlay::none;
        if (ref_home)
        {
            char clock[24]; format_clock(clock, sizeof clock);
            home_style::header(canvas, clock, g_home_query, g_home_search_focused);
            for (int i = 0; i <= last_home_tile; ++i)
            {
                const auto &tile = home_tiles[i];
                const auto icon = [](HomeAction action) {
                    using Icon = home_style::Icon;
                    switch (action) {
                    case HomeAction::plugins: return Icon::plugins;
                    case HomeAction::network: return Icon::network;
                    case HomeAction::settings: return Icon::settings;
                    case HomeAction::library: return Icon::library;
                    case HomeAction::title_data: return Icon::title_data;
                    case HomeAction::usb: return Icon::usb;
                    case HomeAction::resume: return Icon::resume;
                    case HomeAction::bookmarks: return Icon::bookmarks;
                    case HomeAction::media_folders: return Icon::library;
                    }
                    return Icon::library;
                }(tile.action);
                home_style::tile(canvas, i, icon, tile.title,
                                     !g_home_search_focused && g_home_tile == i);
            }
            if (!g_home_search_focused)
            {
                const auto &selected = home_tiles[g_home_tile];
                char detail[96];
                if (selected.action == HomeAction::resume)
                {
                    const auto resume = settings::last_resume();
                    format_resume_detail(detail, sizeof detail, resume);
                    if (!resume.valid) copy_text(detail,sizeof detail,"No saved position");
                }
                else copy_text(detail,sizeof detail, selected.detail);
                home_style::centered(canvas,960,850,detail,26,Color::muted);
            }
        }
        else
        {
            canvas.clear(Color::bg);
            draw_tab_bar(canvas);
        }
        switch (g_place)
        {
        case Place::home:
            if (!ref_home) draw_home(canvas);
            break;
        case Place::videos:
            draw_videos(canvas);
            break;
        case Place::plugins:
            draw_plugins(canvas);
            break;
        case Place::bittorrent:
            draw_torrents(canvas);
            break;
        default:
            draw_placeholder(canvas, g_place);
            break;
        }
        if (g_place != Place::videos && !ref_home && !reference_browser())
            draw_status_strip(canvas);
    }
    if (g_overlay == Overlay::sidebar)
        draw_action_menu(canvas, "Page settings", playing ? player::title() : place_name[static_cast<int>(g_place)],
                         {g_sidebar_visible, static_cast<std::size_t>(g_sidebar_count)}, g_sidebar_row);
    else if (g_overlay == Overlay::plugin_details)
        draw_plugin_details(canvas);
    else if (g_overlay == Overlay::cookie_bridge)
        draw_cookie_bridge(canvas);
    else if (g_overlay == Overlay::browser_choice)
        draw_browser_choices(canvas);
    else if (g_overlay == Overlay::menu_info)
        draw_menu_info(canvas);
    else if (g_overlay == Overlay::settings)
        draw_settings_overlay(canvas);
    else if (g_overlay == Overlay::setting_detail)
        draw_setting_detail(canvas);
    else if (g_overlay == Overlay::resume_prompt)
        draw_resume_prompt(canvas);
    else if (g_overlay == Overlay::home_network)
        draw_home_network(canvas);
    else if(g_overlay==Overlay::service_discovery)
        draw_service_discovery(canvas);
    else if (g_overlay == Overlay::network_login)
        draw_network_login(canvas);
    else if (g_overlay == Overlay::torrent_settings)
        draw_torrent_settings_overlay(canvas);
    else if (g_overlay == Overlay::item)
        draw_action_menu(canvas, "Item actions", g_item_title, context_entries(), g_item_row);
    draw_footer(canvas);
}
} // namespace movian::ui
