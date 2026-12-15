// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

namespace movian::plugins
{
inline constexpr char kinozal_primary_host[] = "kinozal.cloudns.nz";
inline constexpr char test_range_https[] = "https://192.168.10.115:48645/hevc-test.mp4";
inline constexpr char test_retracker[] = "https://192.168.10.115:48644/announce";
inline constexpr char test_announce[] =
    "?info_hash=%E6%77%2F%51%CF%52%EC%7F%7F%B9%60%F6%EE%58%E6%A1%68%42%51%9A&peer_id=";
struct Header { const char *name; const char *value; };
struct HttpResponse
{
    int status = 0;
    std::size_t length = 0;
    char headers[8192]{};
    const char *failure_stage = nullptr;
};

// Borrow the underlying magnet or wrapped HTTP URL from a plugin item.
const char *remote_torrent_url(const char *uri) noexcept;

// Label a plugin item URL for logs. Returns a string literal, never the URL.
const char *torrent_item_class(const char *url) noexcept;

// Keep a torrent:browse: or torrent:video: prefix. A relative remainder is joined to an https origin.
bool absolute_torrent_item(const char *item_url, const char *origin, char *out, std::size_t cap) noexcept;

// Follow sibling filename, query-only, root-relative and same-origin absolute torrent redirects, preserving the original authority.
bool torrent_redirect(char *url, std::size_t capacity, const HttpResponse &response) noexcept;

// Returns zero unless a single Content-Range confirms the requested slice.
std::int64_t range_total(const char *headers, std::int64_t start, std::int64_t end) noexcept;

int http_request(const char *url, bool post, const Header *headers, int count,
                 const char *payload, std::size_t length, char *body,
                 std::size_t capacity, HttpResponse &response) noexcept;
}
