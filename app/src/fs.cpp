/*
 * Movian for PS5 — one-level directory listing.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "fs.hpp"
#include "network.hpp"
#include "media_paths.hpp"

#include <algorithm>
#include <cstddef>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef DT_UNKNOWN
#define DT_UNKNOWN 0
#endif
#ifndef DT_DIR
#define DT_DIR 4
#endif
#ifndef DT_REG
#define DT_REG 8
#endif
#ifndef DT_LNK
#define DT_LNK 10
#endif

namespace movian::fs
{
namespace
{
char lower_ascii(char c) noexcept
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool ends_with_ci(const char *name, const char *ext) noexcept
{
    const std::size_t n = strlen(name);
    const std::size_t e = strlen(ext);
    if (n < e)
        return false;
    for (std::size_t i = 0; i < e; ++i)
    {
        if (lower_ascii(name[n - e + i]) != ext[i])
            return false;
    }
    return true;
}

bool copy_bounded(char *dst, std::size_t cap, const char *src) noexcept
{
    if (!src || cap == 0)
        return false;
    const std::size_t n = strlen(src);
    if (n >= cap)
        return false;
    memcpy(dst, src, n + 1);
    return true;
}

bool join_path(char *dst, std::size_t cap, const char *dir, const char *name) noexcept
{
    const std::size_t d = strlen(dir);
    const std::size_t n = strlen(name);
    if (d + 1 + n >= cap)
        return false;
    memcpy(dst, dir, d);
    dst[d] = '/';
    memcpy(dst + d + 1, name, n + 1);
    return true;
}

int entry_rank(Kind k) noexcept
{
    switch (k)
    {
    case Kind::directory:
        return 0;
    case Kind::video:
        return 1;
    case Kind::audio:
        return 2;
    default:
        return 3;
    }
}

int cmp_ci(const char *a, const char *b) noexcept
{
    for (;;)
    {
        const unsigned char ca = static_cast<unsigned char>(lower_ascii(*a));
        const unsigned char cb = static_cast<unsigned char>(lower_ascii(*b));
        if (ca != cb)
            return ca < cb ? -1 : 1;
        if (ca == 0)
            return 0;
        ++a;
        ++b;
    }
}

bool is_dot_or_dotdot(const char *name) noexcept
{
    return name[0] == '.' && (name[1] == 0 || (name[1] == '.' && name[2] == 0));
}
} // namespace

int compare_filename(const char *a, const char *b, bool ignore_leading_the) noexcept
{
    const auto sort_key = [ignore_leading_the](const char *name) {
        if (ignore_leading_the && lower_ascii(name[0]) == 't' &&
            lower_ascii(name[1]) == 'h' && lower_ascii(name[2]) == 'e' &&
            name[3] == ' ' && name[4] != 0 && name[4] != ' ')
            return name + 4;
        return name;
    };
    const int key_order = cmp_ci(sort_key(a), sort_key(b));
    if (key_order) return key_order;
    const int full_order = cmp_ci(a, b);
    return full_order ? full_order : strcmp(a, b);
}

Kind classify_name(const char *name, bool is_dir) noexcept
{
    if (is_dir)
        return Kind::directory;
    if (!name)
        return Kind::other;
    if (ends_with_ci(name, ".torrent"))
        return Kind::torrent;
    if (ends_with_ci(name, ".zip"))
        return Kind::package;

    static const char *const video[] = {
        ".mpg",  ".mpeg", ".mpv",  ".m1v",  ".m2v", ".mp4", ".m4v",  ".mov",
        ".mkv",  ".ts",   ".m2ts", ".mts",  ".avi", ".webm", ".wmv", ".asf",
        ".flv",  ".vob",  ".ogv",  ".3gp",  nullptr,
    };
    static const char *const audio[] = {
        ".mp3", ".m4a", ".aac", ".flac", ".ogg", ".oga", ".opus", ".wav",
        ".wma", ".ac3", ".eac3", ".dts", ".ape", ".wv",  nullptr,
    };
    for (int i = 0; video[i]; ++i)
        if (ends_with_ci(name, video[i]))
            return Kind::video;
    for (int i = 0; audio[i]; ++i)
        if (ends_with_ci(name, audio[i]))
            return Kind::audio;
    return Kind::other;
}

// Read-only path preflight using the title's ordinary open/fstat API.
// Reject final symlinks for each component under a fixed media root. This is
// not descriptor-relative race protection; the title sandbox remains the
// security boundary. No access changes or system partition scan.
static int media_open_checked(const char *path,bool directory) noexcept
{
    if(!media_paths::allowed(path)){errno=EACCES;return -1;}
    char prefix[max_path+1];std::strcpy(prefix,path);
    const auto *root=media_paths::root_for(path);
    const auto begin=std::strlen(root->path);
    constexpr int flags=O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK;
    for(std::size_t i=begin;;++i) if(!prefix[i]||prefix[i]=='/') {
        const char saved=prefix[i];prefix[i]=0;
        const bool need_dir=saved||directory;
        const int fd=::open(prefix,flags|(need_dir?O_DIRECTORY:0));
        prefix[i]=saved;
        if(fd<0)return -1;
        struct stat st{};
        const int checked=fstat(fd,&st);
        if(checked||(need_dir?!S_ISDIR(st.st_mode):!S_ISREG(st.st_mode))) {
            const int error=checked?errno:EINVAL;
            ::close(fd);errno=error;return -1;
        }
        if(!saved)return fd;
        ::close(fd);
    }
}
bool media_directory_accessible(const char *path,int *err) noexcept {
    const int fd=media_open_checked(path,true);
    if(err)*err=fd<0?errno:0;
    if(fd<0)return false;
    ::close(fd);return true;
}
bool media_file_accessible(const char *path,int *err) noexcept {
    if(!path){if(err)*err=EINVAL;return false;}
    const auto k=classify_name(path,false);
    if(k!=Kind::video&&k!=Kind::audio&&k!=Kind::torrent){if(err)*err=EINVAL;return false;}
    const int fd=media_open_checked(path,false);
    if(err)*err=fd<0?errno:0;
    if(fd<0)return false;
    ::close(fd);return true;
}

static int list_directory_impl(const char *path, Entry *out, int cap, int *count, int *err,
                               bool include_other, SortOrder order, bool folders_first,
                               bool legacy_groups, const char *file_extension, bool ignore_leading_the,
                               bool media_only=false) noexcept
{
    if (count)
        *count = 0;
    if (err)
        *err = 0;
    if (!path || !path[0] || !out || cap <= 0)
    {
        if (err)
            *err = EINVAL;
        return -1;
    }

    int n = 0;
    int leftover = 0;
    constexpr int media_scan_budget=2048;
    int scanned=0;
    bool scan_limited=false;
    auto before = [&](const Entry &a, const Entry &b) {
        const bool a_dir = a.kind == Kind::directory;
        const bool b_dir = b.kind == Kind::directory;
        if (legacy_groups)
        {
            const int group = entry_rank(a.kind) - entry_rank(b.kind);
            if (group) return group < 0;
        }
        if (folders_first && a_dir != b_dir)
            return a_dir;
        if (order != SortOrder::filename && !(legacy_groups && a_dir) && a.mtime != b.mtime)
            return order == SortOrder::newest ? a.mtime > b.mtime : a.mtime < b.mtime;
        return compare_filename(a.name, b.name, ignore_leading_the) < 0;
    };
    auto collect = [&](const char *name, unsigned type) {
        if (is_dot_or_dotdot(name)||(media_only&&(name[0]=='.'||type==DT_LNK))) return;
        Entry entry{};
        if (!copy_bounded(entry.name, sizeof entry.name, name) ||
            !join_path(entry.path, sizeof entry.path, path, name))
            return;

        struct stat st{};
        bool have_stat=false,is_dir=false;
        if(media_only) {
            if(!media_paths::allowed(entry.path))return;
            const auto file_kind=classify_name(name,false);
            // Fast reject known special/non-media file types. Unknown d_type
            // can still be a directory or a media file on a native mount.
            if(type!=DT_DIR&&type!=DT_REG&&type!=DT_UNKNOWN)return;
            int item=-1;
            if(type==DT_DIR||type==DT_UNKNOWN){item=media_open_checked(entry.path,true);is_dir=item>=0;}
            if(item<0&&type!=DT_DIR&&(file_kind==Kind::video||file_kind==Kind::audio||file_kind==Kind::torrent))
                item=media_open_checked(entry.path,false);
            if(item<0)return;
            have_stat=fstat(item,&st)==0;
            ::close(item);
            if(!have_stat)return;
        } else {
            have_stat=stat(entry.path,&st)==0;
            is_dir=have_stat?S_ISDIR(st.st_mode):type==DT_DIR;
        }
        entry.kind = classify_name(name, is_dir);
        if ((entry.kind == Kind::other && !include_other) ||
            (!is_dir && file_extension && !ends_with_ci(name, file_extension))) return;
        entry.size = have_stat ? static_cast<long long>(st.st_size) : 0;
        entry.mtime = have_stat ? static_cast<long long>(st.st_mtime) : 0;

        if (n == cap)
        {
            ++leftover;
            if (!before(entry, out[0])) return;
            std::pop_heap(out, out + n, before);
            --n;
        }
        out[n++] = entry;
        std::push_heap(out, out + n, before);
    };

#ifdef MOVIAN_HOST_PREVIEW
    DIR *directory=nullptr;
    if(media_only) {
        const int fd=media_open_checked(path,true);
        if(fd>=0){directory=fdopendir(fd);if(!directory){const int e=errno;::close(fd);errno=e;}}
    } else directory=opendir(path);
    if (!directory)
    {
        if (err) *err = errno;
        return -1;
    }
    int read_error = 0;
    for (;;)
    {
        errno = 0;
        const auto *entry = readdir(directory);
        if (!entry)
        {
            read_error = errno;
            break;
        }
        if(media_only&&++scanned>media_scan_budget){scan_limited=true;break;}
        collect(entry->d_name, entry->d_type);
    }
    closedir(directory);
    if (read_error)
    {
        if (err) *err = read_error;
        return -1;
    }
#else
    const int fd = media_only?media_open_checked(path,true):open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
    {
        if (err)
            *err = errno;
        return -1;
    }

    int buf_cap = 64 * 1024;
    struct stat st{};
    if (fstat(fd, &st) == 0 && st.st_blksize > buf_cap && st.st_blksize <= 1024 * 1024)
        buf_cap = static_cast<int>(st.st_blksize);

    char *buf = static_cast<char *>(malloc(static_cast<std::size_t>(buf_cap)));
    if (!buf)
    {
        if (err)
            *err = ENOMEM;
        close(fd);
        return -1;
    }

    for (;;)
    {
        int got = getdents(fd, buf, buf_cap);
        while (got < 0 && errno == EINVAL && buf_cap < 1024 * 1024)
        {
            const int ncap = buf_cap * 2;
            char *bigger = static_cast<char *>(realloc(buf, static_cast<std::size_t>(ncap)));
            if (!bigger)
                break;
            buf = bigger;
            buf_cap = ncap;
            got = getdents(fd, buf, buf_cap);
        }
        if (got < 0 && (errno == ENOSYS || errno == EPERM))
        {
            long base = 0;
            got = getdirentries(fd, buf, buf_cap, &base);
        }
        if (got < 0)
        {
            if (err)
                *err = errno;
            free(buf);
            close(fd);
            return -1;
        }
        if (got == 0)
            break;

        int off = 0;
        while (off + 8 <= got)
        {
            auto *e = reinterpret_cast<struct dirent *>(buf + off);
            const int rec = static_cast<int>(e->d_reclen);
            if (rec < 8 || off + rec > got) {
                if(media_only){if(err)*err=EIO;free(buf);close(fd);return -1;}
                break;
            }
            off += rec;
            if (e->d_fileno == 0)
                continue;

            int namelen = static_cast<int>(e->d_namlen);
            if (namelen <= 0 || namelen > 255 || 8 + namelen > rec)
                namelen = static_cast<int>(strnlen(e->d_name, static_cast<std::size_t>(rec - 8)));
            if (namelen <= 0 || namelen > 255)
                continue;

            if(media_only&&++scanned>media_scan_budget){scan_limited=true;break;}
            char name[256];
            memcpy(name, e->d_name, static_cast<std::size_t>(namelen));
            name[namelen] = 0;
            collect(name, e->d_type);
        }
        if(scan_limited)break;
    }

    free(buf);
    close(fd);
#endif
    std::sort_heap(out, out + n, before);
    if (count)
        *count = n;
    if (err)
        *err = leftover+(scan_limited?1:0);
    return 0;
}
int list_directory(const char *path, Entry *out, int cap, int *count, int *err,
                   bool include_other, SortOrder order, bool folders_first,
                   const char *file_extension, bool ignore_leading_the) noexcept
{
    if(network::is_path(path)) {
        int n=0, error=0;
        const int rc=network::list(path,out,cap,&n,&error,include_other,order,folders_first,ignore_leading_the);
        if (rc==0 && file_extension) {
            int kept=0;
            for (int i=0;i<n;++i)
                if (out[i].kind==Kind::directory || ends_with_ci(out[i].name,file_extension))
                    out[kept++]=out[i];
            n=kept;
        }
        if(count) *count=n;
        if(err) *err=error;
        return rc;
    }
    return list_directory_impl(path, out, cap, count, err, include_other, order, folders_first, false, file_extension, ignore_leading_the);
}

int list_media_directory(const char *path,Entry *out,int cap,int *count,int *err,
                         SortOrder order,bool folders_first,bool ignore_leading_the) noexcept
{
    return list_directory_impl(path,out,cap,count,err,false,order,folders_first,false,nullptr,ignore_leading_the,true);
}

int list_dir(const char *path, Entry *out, int cap, int *count, int *err,
             bool include_other, bool newest_first, bool ignore_leading_the) noexcept
{
    return list_directory_impl(path, out, cap, count, err, include_other,
                               newest_first ? SortOrder::newest : SortOrder::filename, true, true, nullptr, ignore_leading_the);
}
} // namespace movian::fs
