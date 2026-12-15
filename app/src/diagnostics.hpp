// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

namespace movian::diagnostics
{
inline constexpr unsigned port = 12020; // TCP; 40000+ is EACCES in the title sandbox (docs/PS5-PORT-BINDING.md)
// Per-piece and disk tracing are opt-in.
enum TorrentCategory : unsigned
{
    tracker = 1, connection = 2, download = 4, upload = 8, disk = 16,
    normal_categories = tracker | connection | upload,
    all_categories = normal_categories | download | disk
};
void set_torrent_categories(unsigned mask) noexcept;
struct Entry
{
    uint64_t sequence;
    char text[200];
};
// Copies the newest records into caller storage in ascending sequence order.
// Sequences remain stable for the session, including across ring wraparound.
std::size_t copy_entries(Entry *entries, std::size_t capacity) noexcept;
// Pass structured diagnostics only. Media paths, URLs and credentials stay local.
void record(const char *area, const char *format, ...) noexcept
    __attribute__((format(printf, 2, 3)));
bool enable(bool enabled) noexcept;
// Seeded diagnostic test only. The paired LAN client accepts one HTTP session.
bool connect_test_client(const char *ipv4) noexcept;
// File-only startup capture: no socket or worker before the owned-helper test.
bool capture_file() noexcept;
bool lan_enabled() noexcept;
}
