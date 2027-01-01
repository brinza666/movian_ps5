/*
 * Movian for PS5 — one-level directory listing.
 *
 * Title libc opendir() uses a buffer smaller than a directory block, so
 * getdents returns EINVAL and the folder looks empty. Same fix as the
 * archived splicer / PS5MC: open the directory and read with a 64 KiB
 * (or larger) buffer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

namespace movian::fs
{
constexpr int max_name = 95;
constexpr int max_path = 383;

enum class Kind : unsigned char
{
    directory,
    video,
    audio,
    package,
    other,
    torrent,
};

struct Entry
{
    char name[max_name + 1];
    char path[max_path + 1];
    Kind kind;
    long long size = 0;
    long long mtime = 0;
};

enum class SortOrder { filename, newest, oldest };

int list_directory(const char *path, Entry *out, int cap, int *count, int *err,
                   bool include_other, SortOrder order, bool folders_first,
                   const char *file_extension = nullptr, bool ignore_leading_the = false) noexcept;

// Walks one directory. Hidden names (leading '.') are skipped. Returns 0 when
// the directory opened, -1 when it did not. *err is 0 on success, else errno
// (or a positive leftover count when the listing was truncated).
// include_other lists non-media files too (settings "Show all files").
// newest_first keeps folders first, then files by mtime descending.
int list_dir(const char *path, Entry *out, int cap, int *count, int *err,
             bool include_other = false, bool newest_first = false, bool ignore_leading_the = false) noexcept;

// New local-media browser: only allowlisted media roots; refuses links and
// special files, lists directories and audio/video only. errno on failure.
int list_media_directory(const char *path,Entry *out,int cap,int *count,int *err,
                         SortOrder order=SortOrder::filename,bool folders_first=true,
                         bool ignore_leading_the=false) noexcept;
bool media_directory_accessible(const char *path,int *err=nullptr) noexcept;
bool media_file_accessible(const char *path,int *err=nullptr) noexcept;

// Case-insensitive ASCII filename order, deterministic full-name tie break.
[[nodiscard]] int compare_filename(const char *a, const char *b, bool ignore_leading_the) noexcept;

[[nodiscard]] Kind classify_name(const char *name, bool is_dir) noexcept;
} // namespace movian::fs
