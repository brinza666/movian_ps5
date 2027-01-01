// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "fs.hpp"
#include <cstdint>

namespace movian::network {
constexpr int max_connections = 8;
// Allocate short-lived ports inside the sandbox range. A bind to port 0
// can otherwise yield a high port. Try only a bounded set on contention.
constexpr unsigned dynamic_port(unsigned seed, unsigned attempt) noexcept {
    return 20000 + (seed % 10000 + attempt) % 10000;
}
constexpr unsigned dynamic_attempts = 32;
// Keep the control listener clear of PS5 tools, STPP and diagnostics.
constexpr bool valid_ftp_port(long port) noexcept {
    if (port < 1024 || port > 30000 || (port >= 12000 && port <= 12010)) return false;
    switch (port) {
    case 1337: case 2121: case 2159: case 2323: case 3232: case 8080: case 8081:
    case 9020: case 9021: case 9028: case 9081: case 9090: case 9120:
    case 10101: case 12020: case 12800:
        return false;
    default:
        return true;
    }
}
struct Connection {
    char url[256]{}; // smb2://host/share or ftp://host:port/folder, never credentials
    char user[96]{};
    char password[121]{};
    char domain[96]{};
    bool remember = true;
};
struct Config {
    char system_name[96] = "movian";
    bool smb_large_buffer = true;
    int smb_xattr = 2; // desktop order Off, SMBv1, SMBv2, On (attribute writes pending)
    bool ftp_server = false;
    unsigned ftp_port = 7777;
    char ftp_user[96]{};
    char ftp_password[121]{};
    Connection connections[max_connections];
};
Config &config() noexcept;
void load() noexcept;
bool save() noexcept;
bool restart_server() noexcept;
bool server_running() noexcept;
// UI-thread shutdown: stop accepting work, then poll completion without blocking.
// Saved server preferences and worker-owned memory remain intact.
void begin_shutdown() noexcept;
bool is_quiescent() noexcept;
bool cancel_shutdown() noexcept; // only after quiescence, if shell exit failed
void server_begin_shutdown() noexcept;
bool server_is_quiescent() noexcept;
bool valid_url(const char *url) noexcept;
bool is_path(const char *path) noexcept;
void root_path(int index, char *out, unsigned cap) noexcept;
// Bounded asynchronous listing, EAGAIN while the worker runs. No UI thread I/O.
int list(const char *path, fs::Entry *out, int cap, int *count, int *error,
         bool other, fs::SortOrder sort, bool folders_first, bool ignore_leading_the = false) noexcept;
bool poll() noexcept;
void invalidate() noexcept;
struct File;
File *open(const char *path) noexcept;
struct RangeSource {
    std::int64_t size;
    int (*read_at)(std::int64_t total, std::int64_t offset, unsigned char *out, int size);
};
File *open_range(RangeSource source) noexcept;
int read(File *file, unsigned char *out, int size) noexcept;
std::int64_t seek(File *file, std::int64_t offset, int whence) noexcept;
void close(File *file) noexcept;
} // namespace movian::network
