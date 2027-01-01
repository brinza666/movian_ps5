// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugins.hpp"
#include "diagnostics.hpp"
#include "paths.hpp"
#include "fs.hpp"
#include "plugin_http.hpp"
#include "plugin_http_trace.hpp"
#include "plugin_recent_year.hpp"
#include "plugin_iptv_url.hpp"
#include "plugin_cookies.hpp"
#include "plugin_cookie_bridge.hpp"
#include "plugin_temporary_session.hpp"
#include "plugin_keyring.hpp"
#include "torrent.hpp"
#include "input_file.hpp"
#include "settings.hpp"
#include "plugin_storage.hpp"
#include "stb_image.h"
#include <strings.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>

#ifdef MOVIAN_HAVE_DUKTAPE
#include "duktape.h"
#include "miniz.h"
#endif

static std::uint64_t monotonic_ms() noexcept
{
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<std::uint64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}

struct PluginBudget
{
    std::uint64_t deadline;
    std::size_t used = 0;
    unsigned requests = 0;
    bool trace_recent=false;
    char plugin_id[64]{};
    void *archive = nullptr;
};

extern "C" int movian_plugin_timed_out(void *data)
{
    return data && monotonic_ms() >= static_cast<PluginBudget *>(data)->deadline;
}

namespace movian::plugins
{
#ifdef MOVIAN_HAVE_GUMBO
void install_html(duk_context *ctx);
#endif
namespace
{
constexpr char kinozal_id[] = "KinoZal.TV";

void erase(char *data, std::size_t length)
{
    volatile char *out = data;
    while (length--) *out++ = 0;
}

bool find_cookie(const char *headers, const char *name, char *value, std::size_t capacity)
{
    const auto name_length = std::strlen(name);
    for (const char *line = headers; *line; )
    {
        const char *end = std::strchr(line, '\n');
        const auto size = end ? static_cast<std::size_t>(end - line) : std::strlen(line);
        if (size > 11 && !strncasecmp(line, "Set-Cookie:", 11))
        {
            const char *cookie = line + 11;
            while (*cookie == ' ' || *cookie == '\t') ++cookie;
            if (!std::strncmp(cookie, name, name_length) && cookie[name_length] == '=')
            {
                const auto length = std::strcspn(cookie, ";\r\n");
                if (length <= name_length + 1 || length >= capacity)
                    return false;
                std::memcpy(value, cookie, length);
                value[length] = '\0';
                return true;
            }
        }
        if (!end) break;
        line = end + 1;
    }
    return false;
}

bool form_value(char *&out, const char *end, const char *text)
{
    constexpr char hex[] = "0123456789ABCDEF";
    for (const unsigned char *ch = reinterpret_cast<const unsigned char *>(text); *ch; ++ch)
    {
        if ((*ch >= 'a' && *ch <= 'z') || (*ch >= 'A' && *ch <= 'Z') ||
            (*ch >= '0' && *ch <= '9') || std::strchr("-._~", *ch))
        {
            if (out == end) return false;
            *out++ = static_cast<char>(*ch);
        }
        else
        {
            if (end - out < 3) return false;
            *out++ = '%';
            *out++ = hex[*ch >> 4];
            *out++ = hex[*ch & 15];
        }
    }
    return true;
}

void copy_text(char *dest, int capacity, const char *value) noexcept
{
    if (dest && capacity > 0)
        std::snprintf(dest, static_cast<std::size_t>(capacity), "%s", value ? value : "");
}

#ifdef MOVIAN_HAVE_DUKTAPE
constexpr char root[] = MOVIAN_APP0 "/assets/plugins/local-samples/";
constexpr char bootstrap[] = MOVIAN_APP0 "/assets/plugins/host.js";
constexpr char manifest[] = MOVIAN_APP0 "/assets/plugins/local-samples/plugin.json";
#define MOVIAN_PLUGIN_DIR MOVIAN_DOWNLOAD0 "/plugins-v23"
constexpr char installed_dir[] = MOVIAN_PLUGIN_DIR;
constexpr char bundled_id[] = "movian-ps5-samples";
constexpr unsigned max_archive = 8 * 1024 * 1024;
constexpr unsigned max_script = 256 * 1024; // still bounded; larger API-v2 entry scripts
constexpr char private_seed_root[] = MOVIAN_APP0 "/assets/plugins/preinstalled/";
Plugin seeded[max_installed]{};
int seeded_count = 0;
constexpr std::size_t max_heap = 8 * 1024 * 1024;

struct alignas(std::max_align_t) Allocation
{
    std::size_t size;
};

void free_heap(void *data, void *pointer)
{
    if (!pointer)
        return;
    auto *allocation = static_cast<Allocation *>(pointer) - 1;
    static_cast<PluginBudget *>(data)->used -= allocation->size;
    std::free(allocation);
}

void *resize_heap(void *data, void *pointer, duk_size_t size)
{
    if (size == 0)
    {
        free_heap(data, pointer);
        return nullptr;
    }
    auto &budget = *static_cast<PluginBudget *>(data);
    auto *allocation = pointer ? static_cast<Allocation *>(pointer) - 1 : nullptr;
    const std::size_t previous = allocation ? allocation->size : 0;
    if (size > max_heap - (budget.used - previous))
        return nullptr;
    auto *result = static_cast<Allocation *>(std::realloc(allocation, sizeof(Allocation) + size));
    if (!result)
        return nullptr;
    budget.used = budget.used - previous + size;
    result->size = size;
    return result + 1;
}

void *allocate_heap(void *data, duk_size_t size)
{
    return resize_heap(data, nullptr, size);
}

struct Engine
{
    PluginBudget budget{monotonic_ms() + 300};
    duk_context *ctx = duk_create_heap(allocate_heap, resize_heap, free_heap, &budget, nullptr);
    ~Engine()
    {
        if (ctx)
            duk_destroy_heap(ctx);
    }
};

// Both title paths can start returning ENOENT after the first page.
// Retain directory handles only. Read fresh files on every plugin open.
struct PluginRoots
{
    static constexpr int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    storage::Fd assets{::open(MOVIAN_APP0 "/assets/plugins", flags)};
    storage::Fd profile{::open(MOVIAN_DOWNLOAD0, flags)};
};

const PluginRoots &plugin_roots()
{
    static const PluginRoots roots;
    return roots;
}

std::FILE *plugin_read(const char *path)
{
    auto *file = std::fopen(path, "rb");
    if (file)
        return file;
    const int open_error = errno;
    // Path lookup later returns ENOENT or ENOSYS (FreeBSD 78). The directory
    // fds from prepare_file_access were opened while lookup still worked.
    if (open_error != ENOENT && open_error != ENOSYS)
        return nullptr;

    constexpr char assets[] = MOVIAN_APP0 "/assets/plugins/";
    constexpr char packages[] = MOVIAN_PLUGIN_DIR "/";
    int base;
    const char *relative;
    if (!std::strncmp(path, assets, sizeof assets - 1)) {
        base = plugin_roots().assets.value;
        relative = path + sizeof assets - 1;
    } else if (!std::strncmp(path, packages, sizeof packages - 1)) {
        base = plugin_roots().profile.value;
        relative = path + sizeof(MOVIAN_DOWNLOAD0 "/") - 1;
    } else {
        errno = open_error;
        return nullptr;
    }
    if (base < 0 || !*relative || *relative == '/' || std::strstr(relative, "../")) {
        errno = open_error;
        return nullptr;
    }
    auto *volatile open_relative = &::openat;
    if (!open_relative) {
        errno = ENOSYS;
        return nullptr;
    }
    const int fd = open_relative(base, relative, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        errno = open_error;
        return nullptr;
    }
    file = fdopen(fd, "rb");
    if (!file) {
        ::close(fd);
        errno = open_error;
    }
    return file;
}

// Keep only the last successfully opened plugin package for routes that
// run after the title's mounts stop resolving in a worker.
struct ActivePackage
{
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

    void lock() noexcept { pthread_mutex_lock(&mutex); }
    void unlock() noexcept { pthread_mutex_unlock(&mutex); }
    char path[sizeof(Plugin::archive)]{};
    unsigned char *data = nullptr;
    std::size_t size = 0;

    void forget(const char *candidate)
    {
        if (std::strcmp(path, candidate)) return;
        std::free(data);
        data = nullptr;
        size = 0;
        path[0] = '\0';
    }
};

ActivePackage active_package;
char host_source[max_script + 1]{};
std::size_t host_source_size = 0;

struct Archive
{
    unsigned char *data = nullptr;
    std::size_t size = 0;
    mz_zip_archive zip{};
    bool ready = false;

    bool load(const char *path, bool runtime = false)
    {
        const bool installed = path && !std::strncmp(path, MOVIAN_PLUGIN_DIR "/", sizeof installed_dir);
        const bool seed = path && !std::strncmp(path, private_seed_root, sizeof private_seed_root - 1);
        errno = 0;
        data = reinterpret_cast<unsigned char *>(
            input::read_bounded(path, max_archive, size, installed || seed ? plugin_read : nullptr));
        if (!data && runtime && (installed || seed) && errno == ENOSYS)
        {
            const std::lock_guard<ActivePackage> lock(active_package);
            if (active_package.data && !std::strcmp(active_package.path, path))
            {
                data = static_cast<unsigned char *>(std::malloc(active_package.size));
                if (data)
                {
                    size = active_package.size;
                    std::memcpy(data, active_package.data, size);
                }
            }
        }
        if (!data)
            return false;
        ready = mz_zip_reader_init_mem(&zip, data, size, 0) != 0;
        return ready && mz_zip_reader_get_num_files(&zip) <= 1024;
    }

    void remember(const char *path, bool only_if_empty = false)
    {
        if (std::strlen(path) >= sizeof active_package.path) return;
        const std::lock_guard<ActivePackage> lock(active_package);
        if (only_if_empty && active_package.data) return;
        auto *copy = static_cast<unsigned char *>(std::realloc(active_package.data, size));
        if (!copy) return;
        std::memcpy(copy, data, size);
        active_package.data = copy;
        active_package.size = size;
        std::strcpy(active_package.path, path);
    }

    ~Archive()
    {
        if (ready)
            mz_zip_reader_end(&zip);
        std::free(data);
    }

    char *extract(const char *path, std::size_t limit, std::size_t &size)
    {
        const int index = mz_zip_reader_locate_file(&zip, path, nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE);
        mz_zip_archive_file_stat info{};
        if (index < 0 || !mz_zip_reader_file_stat(&zip, index, &info) ||
            info.m_uncomp_size == 0 || info.m_uncomp_size > limit)
            return nullptr;
        return static_cast<char *>(mz_zip_reader_extract_to_heap(&zip, index, &size, 0));
    }
};

bool valid_name(const char *value)
{
    if (!value || !*value || !std::strcmp(value, ".") || !std::strcmp(value, ".."))
        return false;
    for (; *value; ++value)
        if (!((*value >= 'a' && *value <= 'z') || (*value >= 'A' && *value <= 'Z') ||
              (*value >= '0' && *value <= '9') || *value == '_' || *value == '-' || *value == '.'))
            return false;
    return true;
}

bool public_get(const char *url, char *body, std::size_t capacity, HttpResponse &res,
                bool repo_feed = false)
{
    char current[1024];
    if (!url || std::strlen(url) >= sizeof current || std::strncmp(url, "https://", 8))
        return false;
    copy_text(current, sizeof current, url);
    bool retry_available = repo_feed;
    for (int hop = 0; hop < 4; ++hop)
    {
        int result;
        do
        {
            res = {};
            result = http_request(current, false, nullptr, 0, nullptr, 0, body, capacity, res);
            if (repo_feed)
                if (auto *log = std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log", "a"))
                {
                    const char *host = current + 8;
                    const int host_length = static_cast<int>(std::strcspn(host, "/?#"));
                    const bool log_host = !std::memchr(host, '@', host_length) &&
                                          !std::strpbrk(current, "\r\n");
                    std::fprintf(log, "v52 repository hop=%d host=%.*s status=%d rc=%#x bytes=%zu\n",
                                 hop + 1, log_host ? host_length : 0, host, res.status,
                                 static_cast<unsigned>(result), res.length);
                    std::fclose(log);
                }
            if (result >= 0 || res.status != 0 || !retry_available)
                break;
            retry_available = false;
        } while (true);
        if (result < 0)
            return false;
        if (res.status >= 200 && res.status < 300)
            return true;
        if (res.status < 300 || res.status >= 400)
            return false;
        char next[1024]{};
        for (const char *line = res.headers; *line; )
        {
            const char *end = std::strchr(line, '\n');
            const auto length = end ? static_cast<std::size_t>(end - line) : std::strlen(line);
            if (length > 9 && !strncasecmp(line, "Location:", 9))
            {
                const char *value = line + 9;
                while (*value == ' ' || *value == '\t') ++value;
                const char *last = line + length;
                while (last > value && (last[-1] == '\r' || last[-1] == ' ')) --last;
                if (last <= value || last - value >= static_cast<int>(sizeof next))
                    return false;
                if (*value == '/' && value[1] != '/')
                {
                    const auto host = std::strcspn(current + 8, "/?#") + 8;
                    if (host + static_cast<std::size_t>(last - value) >= sizeof next)
                        return false;
                    std::memcpy(next, current, host);
                    std::memcpy(next + host, value, static_cast<std::size_t>(last - value));
                }
                else
                    std::memcpy(next, value, static_cast<std::size_t>(last - value));
                break;
            }
            if (!end) break;
            line = end + 1;
        }
        if (std::strncmp(next, "https://", 8))
            return false;
        copy_text(current, sizeof current, next);
    }
    return false;
}

bool option_path(char *path, std::size_t capacity, const char *id, const char *key)
{
    if (!valid_name(id) || !valid_name(key) || std::strlen(id) > 63 || std::strlen(key) > 63)
        return false;
    const int written = std::snprintf(path, capacity, "%s/%s.settings/%s", installed_dir, id, key);
    return written > 0 && static_cast<std::size_t>(written) < capacity;
}

// KinoZal settings read while fopen still works. A later openat on the
// startup directory fd can miss these files; the cached bytes then answer.
struct KinozalStartupSlot
{
    const char *key;
    char value[256];
    bool present;
};

KinozalStartupSlot kinozal_startup_slots[] = {
    {"tosaccepted", {}, false},
    {"domain", {}, false},
    {"domain0", {}, false},
    {"domainx", {}, false},
    {"protocol", {}, false},
};

KinozalStartupSlot *kinozal_startup_slot(const char *key) noexcept
{
    if (!key) return nullptr;
    for (auto &slot : kinozal_startup_slots)
        if (!std::strcmp(slot.key, key))
            return &slot;
    return nullptr;
}

void kinozal_startup_clear() noexcept
{
    for (auto &slot : kinozal_startup_slots)
    {
        slot.present = false;
        std::memset(slot.value, 0, sizeof slot.value);
    }
}

void kinozal_startup_store(const char *key, const char *text) noexcept
{
    auto *slot = kinozal_startup_slot(key);
    if (!slot || !text) return;
    const auto length = std::strlen(text);
    if (length >= sizeof slot->value) return;
    std::memset(slot->value, 0, sizeof slot->value);
    if (length) std::memcpy(slot->value, text, length);
    slot->present = true;
}

bool read_option(const char *id, const char *key, char (&value)[256])
{
    char path[256];
    if (!option_path(path, sizeof path, id, key)) return false;
    auto *file = plugin_read(path);
    if (!file)
    {
        if (!id || std::strcmp(id, kinozal_id)) return false;
        const auto *slot = kinozal_startup_slot(key);
        if (!slot || !slot->present) return false;
        std::memcpy(value, slot->value, sizeof value);
        return true;
    }
    const auto length = std::fread(value, 1, sizeof value, file);
    const bool ok = length < sizeof value && !std::ferror(file) &&
                    !std::memchr(value, 0, length);
    std::fclose(file);
    value[ok ? length : 0] = 0;
    if(!std::strcmp(id,bundled_id)&&!std::strcmp(key,iptv_url::key)&&(!ok||(*value&&!iptv_url::allowed(value)))) {
        // Invalid manually edited setting must never be shown in plugin UI/STPP
        // or fetched; no plaintext credential URL exposed.
        erase(value,sizeof value);return false;
    }
    return ok;
}

void remember_kinozal_startup() noexcept
{
    kinozal_startup_clear();
    for (const auto &slot : kinozal_startup_slots)
    {
        char value[256];
        if (read_option(kinozal_id, slot.key, value))
            kinozal_startup_store(slot.key, value);
    }
}

bool store_path(char *path, std::size_t capacity, const char *id, const char *name)
{
    if (!valid_name(id) || !valid_name(name) || std::strlen(id) > 63 || std::strlen(name) > 63)
        return false;
    const int written = std::snprintf(path, capacity, "%s/%s.stores/%s.json", installed_dir, id, name);
    return written > 0 && static_cast<std::size_t>(written) < capacity;
}

bool write_plugin_file(const char *path, const char *data, std::size_t size, bool private_file)
{
    char folder[256];
    copy_text(folder, sizeof folder, path);
    auto *slash = std::strrchr(folder, '/');
    if (!slash)
        return false;
    *slash = '\0';
    mkdir(installed_dir, 0777);
    mkdir(folder, 0777);
    char tmp[264];
    std::snprintf(tmp, sizeof tmp, "%s.tmp", path);
    std::FILE *file;
    if (private_file) {
        const int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
        if (fd < 0) return false;
        file = fdopen(fd, "wb");
        if (!file) ::close(fd);
    } else {
        file = std::fopen(tmp, "wb");
    }
    if (!file) return false;
    const bool written = std::fwrite(data, 1, size, file) == size;
    const bool closed = std::fclose(file) == 0;
    if (written && closed && std::rename(tmp, path) == 0)
        return true;
    std::remove(tmp);
    return false;
}

bool write_atomic(const char *path, const char *data, std::size_t size)
{
    return write_plugin_file(path, data, size, false);
}

bool torrent_cache_path(const char *plugin_id, char *path, std::size_t capacity)
{
    if (!valid_name(plugin_id) || std::strlen(plugin_id) > 63)
        return false;
    const auto length = std::snprintf(path, capacity, "%s/%s.torrent", installed_dir, plugin_id);
    return length > 0 && static_cast<std::size_t>(length) < capacity;
}

duk_ret_t import_torrent(duk_context *ctx)
{
    duk_size_t encoded_size = 0;
    duk_require_lstring(ctx, 0, &encoded_size);
    if (!encoded_size || encoded_size > 4 * ((1024 * 1024 + 2) / 3))
        return duk_error(ctx, DUK_ERR_RANGE_ERROR, "Plugin torrent descriptor exceeds size limit");
    duk_base64_decode(ctx, 0);
    duk_size_t size = 0;
    const auto *bytes = static_cast<const char *>(duk_get_buffer_data(ctx, 0, &size));
    torrent::Metadata metadata;
    duk_memory_functions memory{};
    duk_get_memory_functions(ctx, &memory);
    const auto &budget = *static_cast<PluginBudget *>(memory.udata);
    char path[256];
    if (!torrent_cache_path(budget.plugin_id, path, sizeof path) ||
        !torrent::inspect_bytes(bytes, size, metadata) || !write_atomic(path, bytes, size))
        return duk_error(ctx, DUK_ERR_ERROR, "Could not import plugin torrent descriptor");
    duk_push_string(ctx, metadata.title);
    return 1;
}

duk_ret_t load_zip_module(duk_context *ctx)
{
    duk_size_t length = 0;
    const char *name = duk_require_lstring(ctx, 0, &length);
    if (length < 4 || length > 200 || std::strlen(name) != length ||
        std::strcmp(name + length - 3, ".js"))
        return duk_error(ctx, DUK_ERR_ERROR, "Invalid ZIP module path");
    for (const char *part = name; *part;)
    {
        const std::size_t size = std::strcspn(part, "/");
        if (!size || (size == 1 && part[0] == '.') ||
            (size == 2 && part[0] == '.' && part[1] == '.') ||
            std::strcspn(part, "\\:") < size)
            return duk_error(ctx, DUK_ERR_ERROR, "Invalid ZIP module path");
        part += size;
        if (*part) ++part;
    }
    duk_memory_functions memory{};
    duk_get_memory_functions(ctx, &memory);
    auto *archive = static_cast<Archive *>(static_cast<PluginBudget *>(memory.udata)->archive);
    if (!archive)
        return 0;
    const int index = mz_zip_reader_locate_file(&archive->zip, name, nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE);
    mz_zip_archive_file_stat stat{};
    if (index < 0 || !mz_zip_reader_file_stat(&archive->zip, index, &stat) ||
        !stat.m_uncomp_size || stat.m_uncomp_size > max_script)
        return 0;
    void *buffer = duk_push_fixed_buffer(ctx, static_cast<duk_size_t>(stat.m_uncomp_size));
    if (!mz_zip_reader_extract_to_mem(&archive->zip, index, buffer,
                                     static_cast<std::size_t>(stat.m_uncomp_size), 0))
        return 0;
    duk_buffer_to_string(ctx, -1);
    return 1;
}
duk_ret_t read_store(duk_context *ctx)
{
    duk_memory_functions memory{};
    duk_get_memory_functions(ctx, &memory);
    const auto &budget = *static_cast<PluginBudget *>(memory.udata);
    char path[256];
    if (!store_path(path, sizeof path, budget.plugin_id, duk_require_string(ctx, 0)))
        return 0;
    constexpr std::size_t limit = 32 * 1024 + 1;
    auto *buf = static_cast<char *>(duk_push_fixed_buffer(ctx, limit));
    auto *file = plugin_read(path);
    if (!file)
        return 0;
    const auto size = std::fread(buf, 1, limit, file);
    const bool ok = size < limit && !std::ferror(file);
    std::fclose(file);
    if (!ok)
        return 0;
    duk_push_lstring(ctx, buf, size);
    return 1;
}

duk_ret_t save_store(duk_context *ctx)
{
    duk_memory_functions memory{};
    duk_get_memory_functions(ctx, &memory);
    const auto &budget = *static_cast<PluginBudget *>(memory.udata);
    char path[256];
    const auto *name = duk_require_string(ctx, 0);
    duk_size_t size = 0;
    const auto *json = duk_require_lstring(ctx, 1, &size);
    duk_push_boolean(ctx, size <= 32 * 1024 && store_path(path, sizeof path, budget.plugin_id, name) &&
                          write_atomic(path, json, size));
    return 1;
}

duk_ret_t load_option(duk_context *ctx)
{
    duk_memory_functions mem{};
    duk_get_memory_functions(ctx, &mem);
    const auto &budget = *static_cast<PluginBudget *>(mem.udata);
    const auto *key = duk_require_string(ctx, 0);
    char value[256];
    if (!read_option(budget.plugin_id, key, value)) return 0;
    duk_push_string(ctx, value);
    return 1;
}

int session_request(const char *id, const char *url, bool post, Header *headers, int count,
                    const char *payload, std::size_t length, char *body, std::size_t capacity,
                    HttpResponse &response, int *cookie_sent = nullptr,bool allow_temporary=true,http_trace::Session *trace=nullptr)
{
    if (std::strncmp(url, "https://", 8) || !storage::valid_id(id))
    {
        if (cookie_sent) *cookie_sent = 0;
        return http_request(url, post, headers, count, payload, length, body, capacity, response);
    }
    // Serialize the session transaction with local Cookie Bridge worker
    // mutations. Never call bridge functions on the drawing/input thread.
    const std::lock_guard<cookie_bridge::JarLock> cookie_guard(cookie_bridge::lock_for(id));
    char temp_header[4096]{};
    bool explicit_cookie=false;
    for(int i=0;i<count;++i)if(!strcasecmp(headers[i].name,"Cookie")){explicit_cookie=true;if(trace){trace->source="explicit";trace->pair|=http_trace::auth_pair(headers[i].value);}}
    const auto token=allow_temporary?temporary_session::begin(id,url,time(nullptr),monotonic_ms(),temp_header,explicit_cookie):0;
    if(token) {
        const bool appended=!explicit_cookie&&*temp_header;
        if(appended){headers[count++]={"Cookie",temp_header};if(trace){trace->source="temporary";trace->pair=http_trace::auth_pair(temp_header);}}
        const int rc=http_request(url,post,headers,count,payload,length,body,capacity,response);
        if(appended)headers[count-1]={nullptr,nullptr};
        cookie_bridge::wipe(temp_header,sizeof temp_header);
        temporary_session::finish(id,url,token,response.headers,time(nullptr),monotonic_ms(),!rc&&!explicit_cookie);
        if(cookie_sent)*cookie_sent=appended?1:0;
        return rc; // Never read or write the persistent jar for this request.
    }
    char path[256];
    std::snprintf(path, sizeof path, "%s/%s.stores/httpcookies", installed_dir, id);
    auto *jar = static_cast<CookieJar *>(std::calloc(1, sizeof(CookieJar)));
    if (!jar)
    {
        if (cookie_sent) *cookie_sent = 0;
        return -1;
    }
    if (auto *file = plugin_read(path)) {
        if (std::fread(jar, sizeof *jar, 1, file) != 1 || std::fgetc(file) != EOF)
            *jar = {};
        std::fclose(file);
    }
    const auto now = time(nullptr);
    bool changed = jar->prune(now);
    char cookies[4096]{};
    bool cookie_appended = false;
    if (!explicit_cookie) {
        jar->header(url, cookies, now);
        if (*cookies) { headers[count++] = {"Cookie", cookies}; cookie_appended = true; if(trace){trace->source="persistent";trace->pair=http_trace::auth_pair(cookies);} }
    }
    const int rc = http_request(url, post, headers, count, payload, length, body, capacity, response);
    if (!rc) changed |= jar->update(url, response.headers, time(nullptr));
    if (changed && !write_plugin_file(path, reinterpret_cast<const char *>(jar), sizeof *jar, true))
        diagnostics::record("http", "cookie store write failed");
    erase(cookies, sizeof cookies);
    erase(reinterpret_cast<char *>(jar), sizeof *jar);
    std::free(jar);
    if(cookie_appended)headers[count-1]={nullptr,nullptr};
    if (cookie_sent) *cookie_sent = cookie_appended ? 1 : 0;
    return rc;
}

void recent_stage(const PluginBudget &budget,const char *stage,int rc=0) noexcept
{
    if(!budget.trace_recent||!settings::get().debug_log)return;
    if(auto *log=std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log","a")) {
        std::fprintf(log,"plugin recent stage=%s request=%u rc=%d\n",stage,budget.requests,rc);
        std::fclose(log);
    }
}
duk_ret_t request_http(duk_context *ctx)
{
    duk_memory_functions mem{};
    duk_get_memory_functions(ctx,&mem);
    auto &budget=*static_cast<PluginBudget *>(mem.udata);
    recent_stage(budget,"native-http-entry");
    const char *url = duk_require_string(ctx, 0);
    const bool post = duk_get_boolean(ctx, 1);
    duk_size_t length = 0;
    const char *payload = duk_get_lstring(ctx, 3, &length);
    if (std::strlen(url) >= 4096 || length > 64 * 1024)
        return duk_error(ctx, DUK_ERR_RANGE_ERROR, "HTTP input exceeds size limit");
    Header headers[25];
    int count = 0;
    if (duk_is_array(ctx, 2))
    {
        const auto len = duk_get_length(ctx, 2);
        duk_require_stack(ctx, 56);
        for (duk_uarridx_t i = 0; i + 1 < len && i < 48; i += 2)
        {
            duk_get_prop_index(ctx, 2, i);
            duk_get_prop_index(ctx, 2, i + 1);
            const char *name = duk_get_string(ctx, -2);
            const char *value = duk_get_string(ctx, -1);
            if (name && value && std::strlen(name) < 128 && std::strlen(value) < 4096)
                headers[count++] = {name, value};
            // Keep the strings rooted across the call.
        }
    }
    const bool kinozal = !std::strcmp(budget.plugin_id, kinozal_id);
    // KinoZal 0.1.3.10's Films route runs two loaders with three GETs each.
    const unsigned request_limit = kinozal ? 6 : 4;
    if (monotonic_ms() >= budget.deadline)
        return duk_error(ctx, DUK_ERR_RANGE_ERROR, "Plugin execution deadline reached");
    if (budget.requests >= request_limit)
        return duk_error(ctx, DUK_ERR_RANGE_ERROR, "Plugin HTTP request limit reached");
    ++budget.requests;
    constexpr std::size_t capacity = 1024 * 1024;
    auto *body = static_cast<char *>(duk_push_fixed_buffer(ctx, capacity));
    const duk_idx_t buffer = duk_get_top_index(ctx);
    HttpResponse response;
    // Count session restoration and the page fetch as HTTP wait time.
    const auto started = monotonic_ms();
    recent_stage(budget,"before-restore");
    const bool restored=kinozal&&kinozal_restore_session(url);
    recent_stage(budget,"after-restore",restored?1:0);
    http_trace::Session trace{};
    recent_stage(budget,"before-session");
    const int rc = session_request(budget.plugin_id,url,post,headers,count,payload,length,body,capacity,response,nullptr,true,&trace);
    recent_stage(budget,"after-session",rc);
    const auto elapsed = monotonic_ms() - started;
    budget.deadline += elapsed;
    if (kinozal)
        diagnostics::record("KinoZal.TV", "HTTP status=%d result=%#x bytes=%zu ms=%llu",
                            response.status, static_cast<unsigned>(rc), response.length,
                            static_cast<unsigned long long>(elapsed));
    if (auto *log = std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log", "a"))
    {
        std::fprintf(log, "v52 %s HTTP status=%d rc=%#x bytes=%zu ms=%llu stage=%s\n",
                     budget.plugin_id, response.status, static_cast<unsigned>(rc),
                     response.length, static_cast<unsigned long long>(elapsed),
                     response.failure_stage ? response.failure_stage : "-");
        if(settings::get().debug_log) {
            const auto m=rc>=0?http_trace::markers(body,response.length):http_trace::Markers{};
            std::fprintf(log,"plugin trace id=%s restore=%d source=%s auth_pair=%d login_form=%d browse_markup=%d details_link=%d logout_link=%d video_tag=%d iframe=%d playerjs=%d challenge=%d\n",budget.plugin_id,restored,trace.source,trace.pair,m.login,m.browse,m.details,m.logout,m.video,m.iframe,m.playerjs,m.challenge);
        }
        std::fclose(log);
    }
    if (rc < 0)
    {
        if (response.failure_stage)
            return duk_error(ctx, DUK_ERR_ERROR, "HTTP request failed (%x) at %s",
                             static_cast<unsigned>(rc), response.failure_stage);
        return duk_error(ctx, DUK_ERR_ERROR, "HTTP request failed (%x)", static_cast<unsigned>(rc));
    }
    duk_push_object(ctx);
    duk_push_int(ctx, response.status);
    duk_put_prop_string(ctx, -2, "status");
    duk_push_string(ctx, response.headers);
    duk_put_prop_string(ctx, -2, "headers");
    duk_push_lstring(ctx, body, response.length);
    duk_put_prop_string(ctx, -2, "body");
    duk_push_buffer_object(ctx, buffer, 0, response.length, DUK_BUFOBJ_UINT8ARRAY);
    duk_put_prop_string(ctx, -2, "bytes");
    return 1;
}

void install_bindings(duk_context *ctx,int year_hint)
{
    duk_push_int(ctx,year_hint);
    duk_put_global_string(ctx,"__movianRecentYear");
    duk_push_string(ctx, kinozal_primary_host);
    duk_put_global_string(ctx, "__movianKinozalPrimaryHost");
    duk_push_c_function(ctx, load_option, 1);
    duk_put_global_string(ctx, "__movianLoadOption");
    duk_push_c_function(ctx, request_http, 4);
    duk_put_global_string(ctx, "__movianHttp");
    duk_push_c_function(ctx, read_store, 1);
    duk_put_global_string(ctx, "__movianReadStore");
    duk_push_c_function(ctx, save_store, 2);
    duk_put_global_string(ctx, "__movianSaveStore");
    duk_push_c_function(ctx, import_torrent, 1);
    duk_put_global_string(ctx, "__movianImportTorrent");
    duk_push_c_function(ctx, load_zip_module, 1);
    duk_put_global_string(ctx, "__movianLoadZipModule");
#ifdef MOVIAN_HAVE_GUMBO
    install_html(ctx);
#endif
}

bool read_source(const char *path, char *buffer, std::size_t capacity, std::size_t &size) noexcept
{
    std::FILE *file = plugin_read(path);
    if (!file)
        return false;
    size = std::fread(buffer, 1, capacity, file);
    const bool ok = size > 0 && size < capacity && !std::ferror(file);
    std::fclose(file);
    return ok;
}

duk_ret_t decode_manifest(duk_context *ctx, void *)
{
    duk_json_decode(ctx, 0);
    return 1;
}

void property(duk_context *ctx, duk_idx_t object, const char *key, char *dest, int size)
{
    duk_get_prop_string(ctx, object, key);
    copy_text(dest, size, duk_get_string(ctx, -1));
    duk_pop(ctx);
}

bool parse_manifest(duk_context *ctx, const char *source, std::size_t size,
                    Plugin &plugin, char (&entry)[96], bool expose)
{
    if (!source)
        return false;
    duk_push_lstring(ctx, source, size);
    if (duk_safe_call(ctx, decode_manifest, nullptr, 1, 1) != DUK_EXEC_SUCCESS ||
        !duk_is_object(ctx, -1))
        return false;
    duk_get_prop_string(ctx, -1, "apiversion");
    const bool version_ok = duk_get_int(ctx, -1) == 2;
    duk_pop(ctx);
    duk_get_prop_string(ctx, -1, "id");
    duk_size_t id_size = 0;
    const char *id = duk_get_lstring(ctx, -1, &id_size);
    const bool id_ok = valid_name(id) && id_size == std::strlen(id) && id_size < sizeof plugin.id;
    copy_text(plugin.id, sizeof plugin.id, id);
    duk_pop(ctx);
    duk_get_prop_string(ctx, -1, "file");
    duk_size_t file_size = 0;
    const char *file = duk_get_lstring(ctx, -1, &file_size);
    const bool entry_ok = valid_name(file) && file_size == std::strlen(file) && file_size < sizeof entry;
    copy_text(entry, sizeof entry, file);
    duk_pop(ctx);
    property(ctx, -1, "title", plugin.title, sizeof plugin.title);
    property(ctx, -1, "version", plugin.version, sizeof plugin.version);
    property(ctx, -1, "synopsis", plugin.synopsis, sizeof plugin.synopsis);
    property(ctx, -1, "author", plugin.author, sizeof plugin.author);
    char icon[sizeof plugin.icon]{};
    property(ctx, -1, "icon", icon, sizeof icon);
    constexpr char archive_scheme[] = "plugin:/";
    constexpr auto scheme_length = sizeof archive_scheme - 1;
    const auto icon_length = std::strlen(icon);
    if (!std::strncmp(icon, "https://", 8) || !std::strncmp(icon, "plugin:/", 8))
        copy_text(plugin.icon, sizeof plugin.icon, icon);
    else if (icon[0] && icon[0] != '/' && !std::strstr(icon, "..") &&
             !std::strpbrk(icon, ":\\\r\n") && icon_length + scheme_length < sizeof plugin.icon)
    {
        std::memcpy(plugin.icon, archive_scheme, scheme_length);
        std::memcpy(plugin.icon + scheme_length, icon, icon_length + 1);
    }
    duk_pop(ctx);
    const bool valid = version_ok && id_ok && entry_ok && plugin.title[0];
    if (valid && expose)
    {
        duk_push_object(ctx);
        duk_push_string(ctx, plugin.id);
        duk_put_prop_string(ctx, -2, "id");
        duk_push_lstring(ctx, source, size);
        duk_put_prop_string(ctx, -2, "manifest");
        duk_push_string(ctx, "plugin:/");
        duk_put_prop_string(ctx, -2, "path");
        duk_put_global_string(ctx, "Plugin");
    }
    return valid;
}

bool read_manifest(duk_context *ctx, Plugin &plugin, char (&entry)[96], Archive *archive,
                   bool expose = false)
{
    std::size_t size = 0;
    if (archive)
    {
        char *source = archive->extract("plugin.json", 8192, size);
        const bool ok = parse_manifest(ctx, source, size, plugin, entry, expose);
        mz_free(source);
        return ok;
    }
    char source[16384];
    return read_source(manifest, source, sizeof source, size) &&
           parse_manifest(ctx, source, size, plugin, entry, expose);
}

// Only explicit, bounded seed entries are recognized. No JavaScript runs at
// startup. User-installed packages take precedence in catalog(), and the
// title-image seeds never write or replace profile files.
void read_preinstalled() noexcept
{
    seeded_count = 0;
    char index[2048]{};
    std::size_t size = 0;
    if (!read_source(MOVIAN_APP0 "/assets/plugins/preinstalled/index.txt", index, sizeof index, size))
        return;
    if (std::memchr(index, 0, size)) return;
    Engine engine;
    if (!engine.ctx) return;
    char *cursor = index;
    while (*cursor && seeded_count < max_installed - 1)
    {
        char *line = cursor;
        char *newline = std::strchr(cursor, '\n');
        if (newline) { *newline = 0; cursor = newline + 1; }
        else cursor += std::strlen(cursor);
        if (!storage::valid_id(line)) continue;
        char path[384];
        std::snprintf(path, sizeof path, "%s%s.zip", private_seed_root, line);
        Archive archive;
        Plugin plugin{};
        char entry[96];
        duk_set_top(engine.ctx, 0);
        if (!archive.load(path) || !read_manifest(engine.ctx, plugin, entry, &archive) ||
            std::strcmp(line, plugin.id)) continue;
        std::size_t script_size = 0;
        char *script = archive.extract(entry, max_script, script_size);
        if (!script) continue;
        const int compiled = duk_pcompile_lstring(engine.ctx, DUK_COMPILE_EVAL, script, script_size);
        mz_free(script);
        // Keep only packages with a syntactically valid entry point.
        if (compiled != DUK_EXEC_SUCCESS) continue;
        bool duplicate = false;
        for (int i = 0; i < seeded_count; ++i)
            if (!std::strcmp(seeded[i].id, plugin.id)) duplicate = true;
        if (duplicate) continue;
        copy_text(plugin.archive, sizeof plugin.archive, path);
        // Catalog rendering must not cause network requests for preinstalled seeds.
        if (std::strncmp(plugin.icon, "plugin:/", 8)) plugin.icon[0] = 0;
        seeded[seeded_count++] = plugin;
    }
}

bool evaluate(duk_context *ctx, const char *path, char *error, int capacity)
{
    auto *source = static_cast<char *>(std::malloc(max_script + 1));
    std::size_t size;
    if (source && host_source_size && !std::strcmp(path, bootstrap))
    {
        size = host_source_size;
        std::memcpy(source, host_source, size);
    }
    else if (!source || !read_source(path, source, max_script + 1, size))
    {
        std::free(source);
        copy_text(error, capacity, "Could not read plugin script");
        return false;
    }
    const bool ok = duk_peval_lstring(ctx, source, size) == DUK_EXEC_SUCCESS;
    std::free(source);
    if (!ok)
        copy_text(error, capacity, duk_safe_to_string(ctx, -1));
    duk_pop(ctx);
    return ok;
}

duk_ret_t read_page(duk_context *ctx, void *userdata)
{
    auto &page = *static_cast<Page *>(userdata);
    property(ctx, 0, "title", page.title, sizeof page.title);
    property(ctx, 0, "notice", page.notice, sizeof page.notice);
    duk_get_prop_string(ctx, 0, "items");
    const auto length = duk_get_length(ctx, -1);
    for (duk_uarridx_t i = 0; i < length && i < max_items; ++i)
    {
        duk_get_prop_index(ctx, -1, i);
        if (duk_is_object(ctx, -1))
        {
            Item &item = page.items[page.count];
            property(ctx, -1, "title", item.title, sizeof item.title);
            property(ctx, -1, "url", item.url, sizeof item.url);
            property(ctx, -1, "type", item.type, sizeof item.type);
            property(ctx, -1, "detail", item.detail, sizeof item.detail);
            property(ctx, -1, "icon", item.icon, sizeof item.icon);
            if (item.title[0] && (item.url[0] || !std::strcmp(item.type, "notice")))
                ++page.count;
        }
        duk_pop(ctx);
    }
    return 0;
}
#endif
} // namespace

void prepare_file_access() noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    (void)plugin_roots();
    std::size_t size = 0;
    if (read_source(bootstrap, host_source, sizeof host_source, size))
        host_source_size = size;
    remember_kinozal_startup();
    read_preinstalled();
#endif
}

int catalog(Plugin (&entries)[max_installed]) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    Engine engine;
    char entry[96];
    if (!engine.ctx)
        return 0;
    int count = 0;
    Plugin bundled{};
    if (read_manifest(engine.ctx, bundled, entry, nullptr))
        entries[count++] = bundled;
    fs::Entry files[max_installed * 4];
    int found = 0;
    fs::list_dir(installed_dir, files, max_installed * 4, &found, nullptr, true);
    for (int i = 0; i < found && count < max_installed; ++i)
    {
        const char *ext = std::strrchr(files[i].name, '.');
        if (!ext || std::strcmp(ext, ".zip") || files[i].kind == fs::Kind::directory)
            continue;
        Archive archive;
        Plugin plugin{};
        duk_set_top(engine.ctx, 0);
        if (archive.load(files[i].path) && read_manifest(engine.ctx, plugin, entry, &archive))
        {
            copy_text(plugin.archive, sizeof plugin.archive, files[i].path);
            // Preserve the validated KinoZal ZIP for a late first route open.
            if (!std::strcmp(plugin.id, kinozal_id)) archive.remember(plugin.archive, true);
            entries[count++] = plugin;
        }
    }
    for (int i = 0; i < seeded_count && count < max_installed; ++i)
    {
        bool duplicate = false;
        for (int j = 0; j < count; ++j)
            if (!std::strcmp(entries[j].id, seeded[i].id)) duplicate = true;
        if (!duplicate) entries[count++] = seeded[i];
    }
    std::sort(entries, entries + count, [](const Plugin &a, const Plugin &b) {
        const int title = strcasecmp(a.title, b.title);
        return title ? title < 0 : std::strcmp(a.id, b.id) < 0;
    });
    return count;
#else
    (void)entries;
    return 0;
#endif
}

bool inspect_package(const char *path, Plugin &plugin) noexcept
{
    plugin = {};
#ifdef MOVIAN_HAVE_DUKTAPE
    Archive archive;
    if (!archive.load(path)) return false;
    Engine engine;
    char entry[96];
    if (!engine.ctx || !read_manifest(engine.ctx, plugin, entry, &archive))
        return false;
    copy_text(plugin.archive, sizeof plugin.archive, path);
    return true;
#else
    (void)path;
    return false;
#endif
}

bool install(const char *path, char *error, int capacity) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    Archive archive;
    if (!archive.load(path)) {
        copy_text(error, capacity, "Could not read plugin ZIP (8 MiB maximum)");
        return false;
    }
    Engine engine;
    Plugin plugin{};
    char entry[96];
    if (!engine.ctx ||
        !read_manifest(engine.ctx, plugin, entry, &archive) || !std::strcmp(plugin.id, bundled_id))
    {
        copy_text(error, capacity, "Expected a Movian API v2 ZIP with plugin.json at the top level");
        return false;
    }
    std::size_t size = 0;
    char *script = archive.extract(entry, max_script, size);
    if (!script)
    {
        copy_text(error, capacity, "Plugin script missing, damaged, or too large");
        return false;
    }
    const int compiled = duk_pcompile_lstring(engine.ctx, DUK_COMPILE_EVAL, script, size);
    mz_free(script);
    if (compiled != DUK_EXEC_SUCCESS)
    {
        copy_text(error, capacity, duk_safe_to_string(engine.ctx, -1));
        return false;
    }
    mkdir(installed_dir, 0777);
    char dest[256], temp[256];
    std::snprintf(dest, sizeof dest, "%s/%s.zip", installed_dir, plugin.id);
    std::snprintf(temp, sizeof temp, "%s/.%s.tmp", installed_dir, plugin.id);
    struct stat existing{};
    if (stat(dest, &existing) != 0)
    {
        Plugin installed[max_installed];
        if (catalog(installed) == max_installed)
        {
            copy_text(error, capacity, "Installed plugins list is full");
            return false;
        }
    }
    auto *out = std::fopen(temp, "wb");
    if (out)
    {
        const bool written = std::fwrite(archive.data, 1, archive.size, out) == archive.size;
        const bool closed = std::fclose(out) == 0;
        if (written && closed && std::rename(temp, dest) == 0)
        {
            const std::lock_guard<ActivePackage> lock(active_package);
            active_package.forget(dest);
            temporary_session::clear_plugin(plugin.id);
            return true;
        }
        std::remove(temp);
    }
    copy_text(error, capacity, "Could not save installed plugin");
    return false;
#else
    (void)path;
    copy_text(error, capacity, "Plugin engine unavailable");
    return false;
#endif
}

bool included_version(const char *id, char *out, int capacity) noexcept
{
    if (!out || capacity <= 0) return false;
    out[0] = 0;
#ifdef MOVIAN_HAVE_DUKTAPE
    if (!id) return false;
    for (int i = 0; i < seeded_count; ++i)
        if (!std::strcmp(id, seeded[i].id) && seeded[i].version[0])
        {
            copy_text(out, capacity, seeded[i].version);
            return true;
        }
#else
    (void)id;
#endif
    return false;
}

bool removable(const Plugin &plugin) noexcept
{
    if (!storage::valid_id(plugin.id)) return false;
    char expected[384];
    std::snprintf(expected, sizeof expected, MOVIAN_DOWNLOAD0 "/plugins-v23/%s.zip", plugin.id);
    return !std::strcmp(expected, plugin.archive);
}

bool uninstall(const Plugin &plugin, char *error, int capacity) noexcept
{
    if (!removable(plugin)) {
        copy_text(error, capacity, "This plugin is included in the build");
        return false;
    }
    const auto ops=storage::descriptor_ops();
    if(!ops.removable()) {
        copy_text(error,capacity,"Plugin removal unavailable on this title runtime; nothing removed");
        return false;
    }
#ifdef MOVIAN_HAVE_DUKTAPE
    const std::lock_guard<ActivePackage> lock(active_package);
    active_package.forget(plugin.archive);
#endif
    const bool removed=storage::remove_plugin(plugin.id,plugin.archive,error,capacity,ops);
    if(removed)temporary_session::clear_plugin(plugin.id);
    return removed;
}

bool open(const Plugin &plugin, const char *url, Page &page, char *error, int capacity) noexcept
{
    page = {};
#ifdef MOVIAN_HAVE_DUKTAPE
    Engine engine;
    Archive archive;
    Plugin checked{};
    char entry[96];
    auto *ctx = engine.ctx;
    if (!ctx)
    {
        copy_text(error, capacity, "Plugin engine creation failed");
        return false;
    }
    const bool loaded = !plugin.archive[0] || archive.load(plugin.archive, true);
    if (!loaded || !read_manifest(ctx, checked, entry, plugin.archive[0] ? &archive : nullptr, true))
    {
        // File logging may fail at the same time. Keep the UI diagnostic path-free.
        const char *stage = loaded ? "manifest" : archive.data ? "ZIP" : "archive read";
        const char *path = plugin.archive[0] ? plugin.archive : manifest;
        auto *probe = plugin_read(path);
        const int access_error = probe ? 0 : errno;
        if (probe) std::fclose(probe);
        char detail[96];
        std::snprintf(detail, sizeof detail, "Plugin %s failed (reopen errno=%d)", stage, access_error);
        copy_text(error, capacity, detail);
        return false;
    }
    char path[sizeof root + sizeof entry];
    std::snprintf(path, sizeof path, "%s%s", root, entry);
    copy_text(engine.budget.plugin_id, sizeof engine.budget.plugin_id, checked.id);
    if (plugin.archive[0])
    {
        archive.remember(plugin.archive);
        engine.budget.archive = &archive;
    }
    engine.budget.trace_recent=recent_year::route(checked.id,url)&&recent_year::version(checked.version);
    const int year_hint=engine.budget.trace_recent?recent_year::hint(static_cast<std::int64_t>(time(nullptr))):0;
    install_bindings(ctx,year_hint);
    if (!evaluate(ctx, bootstrap, error, capacity))
        return false;
    engine.budget.deadline = monotonic_ms() + 300;
    if (plugin.archive[0])
    {
        std::size_t size = 0;
        char *script = archive.extract(entry, max_script, size);
        if (!script)
        {
            copy_text(error, capacity, "Could not read plugin script from ZIP");
            return false;
        }
        const bool ok = duk_peval_lstring(ctx, script, size) == DUK_EXEC_SUCCESS;
        mz_free(script);
        if (!ok)
        {
            copy_text(error, capacity, duk_safe_to_string(ctx, -1));
            return false;
        }
        duk_pop(ctx);
    }
    else if (!evaluate(ctx, path, error, capacity))
        return false;
    duk_get_global_string(ctx, "openPluginPage");
    duk_push_string(ctx, url ? url : "");
    recent_stage(engine.budget,"route-js-begin",year_hint?1:0);
    const int js_rc=duk_pcall(ctx,1);
    recent_stage(engine.budget,"route-js-return",js_rc);
    const bool page_ok=js_rc==DUK_EXEC_SUCCESS && duk_safe_call(ctx,read_page,&page,1,1)==DUK_EXEC_SUCCESS;
    recent_stage(engine.budget,"route-page-return",page_ok?0:1);
    if(settings::get().debug_log) {
        unsigned stream=0, directory=0;
        for(int i=0;i<page.count;++i){stream+=!std::strcmp(page.items[i].type,"stream")||!std::strcmp(page.items[i].type,"video");directory+=!std::strcmp(page.items[i].type,"directory");}
        if(auto *log=std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log","a")) {
            std::fprintf(log,"plugin route id=%s ok=%d http=%u rows=%d video_rows=%u directory_rows=%u notice=%d\n",checked.id,page_ok,engine.budget.requests,page.count,stream,directory,page.notice[0]!=0);
            std::fclose(log);
        }
    }
    if(!page_ok){copy_text(error,capacity,duk_safe_to_string(ctx,-1));return false;}
    return true;
#else
    (void)plugin;
    (void)url;
    copy_text(error, capacity, "Plugin engine unavailable");
    return false;
#endif
}

#ifdef MOVIAN_HAVE_DUKTAPE
static void log_torrent_fetch(int hop, int status, int rc, std::size_t bytes,
    const char *stage, const char *reason, int cookie, char body, const char *url) noexcept
{
    char shape[160];
    shape[0] = '-';
    shape[1] = 0;
    if (url && url[0]) {
        const char *start = std::strstr(url, "://");
        start = start ? start + 3 : url;
        const char *stop = start;
        while (*stop && *stop != '?' && *stop != '#') ++stop;
        const auto n = std::min<std::size_t>(static_cast<std::size_t>(stop - start), sizeof shape - 1);
        std::memcpy(shape, start, n);
        shape[n] = 0;
    }
    if (auto *log = std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log", "a")) {
        std::fprintf(log,
            "v70 torrent-fetch hop=%d status=%d rc=%d bytes=%zu stage=%s reason=%s cookie=%d body=%c path=%s\n",
            hop, status, rc, bytes, stage && *stage ? stage : "-", reason, cookie, body ? body : '-', shape);
        std::fclose(log);
    }
    diagnostics::record("http",
        "v70 torrent-fetch hop=%d status=%d rc=%d bytes=%zu stage=%s reason=%s cookie=%d body=%c",
        hop, status, rc, bytes, stage && *stage ? stage : "-", reason, cookie, body ? body : '-');
}
#endif

bool fetch_torrent(const Plugin &plugin, const char *url) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    char path[256];
    if (!torrent_cache_path(plugin.id, path, sizeof path))
    {
        log_torrent_fetch(0, 0, 0, 0, nullptr, "cache-path", 0, 0, url);
        return false;
    }
    torrent::Metadata metadata;
    if (!std::strncmp(url, "magnet:", 7))
    {
        const bool magnet_ok = torrent::resolve_magnet(url, "", metadata, write_atomic, path);
        log_torrent_fetch(0, 0, 0, 0, nullptr, magnet_ok ? "magnet-ok" : "magnet-fail", 0, 0, url);
        return magnet_ok;
    }
    char current[4096];
    if (std::strlen(url) >= sizeof current)
    {
        log_torrent_fetch(0, 0, 0, 0, nullptr, "url-length", 0, 0, url);
        return false;
    }
    copy_text(current, sizeof current, url);
    constexpr std::size_t limit = 1024 * 1024;
    auto *body = static_cast<char *>(std::malloc(limit));
    if (!body)
    {
        log_torrent_fetch(0, 0, 0, 0, nullptr, "no-memory", 0, 0, url);
        return false;
    }
    bool ok = false;
    const char *reason = "hops";
    const char *stage = nullptr;
    int hop = 0;
    int status = 0;
    int rc = 0;
    int cookie = 0;
    std::size_t bytes = 0;
    for (; hop < 4; ++hop)
    {
        Header headers[1];
        HttpResponse response;
        cookie = 0;
        rc = session_request(plugin.id, current, false, headers, 0, nullptr, 0, body, limit, response, &cookie);
        status = response.status;
        bytes = response.length;
        if (rc)
        {
            reason = "transport";
            stage = response.failure_stage;
            break;
        }
        if (response.status == 200)
        {
            if (!torrent::inspect_bytes(body, response.length, metadata))
            {
                reason = "inspect";
                break;
            }
            if (!write_atomic(path, body, response.length))
            {
                reason = "write";
                break;
            }
            ok = true;
            reason = "ok";
            break;
        }
        if (!torrent_redirect(current, sizeof current, response))
        {
            reason = "status";
            break;
        }
        reason = "redirect";
    }
    if (!ok && !std::strcmp(reason, "redirect")) reason = "hops";
    char body_class = 0;
    if (!bytes) body_class = 'e';
    else if (body[0] == 'd') body_class = 'd';
    else if (body[0] == '<') body_class = 'h';
    else body_class = 'o';
    std::free(body);
    log_torrent_fetch(hop, status, rc, bytes, stage, reason, cookie, body_class, url);
    return ok;
#else
    (void)plugin; (void)url;
    return false;
#endif
}

bool torrent_path(const Plugin &plugin, char *path, std::size_t capacity) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    return torrent_cache_path(plugin.id, path, capacity);
#else
    (void)plugin; (void)path; (void)capacity;
    return false;
#endif
}

bool set_option(const Plugin &plugin, const char *assignment) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    const char *sep = std::strchr(assignment, '=');
    char key[64]{};
    if (!sep || sep == assignment || sep - assignment >= static_cast<int>(sizeof key) ||
        std::strlen(sep + 1) >= 256)
        return false;
    std::memcpy(key, assignment, static_cast<std::size_t>(sep - assignment));
    if(!std::strcmp(plugin.id,bundled_id)&&!std::strcmp(key,iptv_url::key)&&sep[1]&&!iptv_url::allowed(sep+1))
        return false;
    char path[256];
    if (!option_path(path, sizeof path, plugin.id, key))
        return false;
    const bool written = write_atomic(path, sep + 1, std::strlen(sep + 1));
    if (written && !std::strcmp(plugin.id, kinozal_id))
        kinozal_startup_store(key, sep + 1);
    return written;
#else
    (void)plugin;
    (void)assignment;
#endif
    return false;
}

#ifdef MOVIAN_HAVE_DUKTAPE
static Category repo_category(const char *name) noexcept
{
    if (!strcasecmp(name, "tv")) return Category::tv;
    if (!strcasecmp(name, "video")) return Category::video;
    if (!strcasecmp(name, "music")) return Category::music;
    if (!strcasecmp(name, "subtitles")) return Category::subtitles;
    if (!strcasecmp(name, "osk") || !strcasecmp(name, "keyboard")) return Category::keyboards;
    if (!strcasecmp(name, "tvru") || !strcasecmp(name, "tv-ru")) return Category::regional_tv;
    return Category::other;
}
#endif

bool repository(const char *url, unsigned offset, Page &page, char *error, int capacity,
                bool refresh, Category category) noexcept
{
    page = {};
#ifdef MOVIAN_HAVE_DUKTAPE
    Engine engine;
    constexpr std::size_t limit = 1024 * 1024;
    constexpr char cached[] = MOVIAN_DOWNLOAD0 "/mprepo-cache.json";
    constexpr char seeded[] = MOVIAN_DATA_DIR "/mprepo-cache.json";
    const bool preferred_feed = url && (!std::strcmp(url, settings::mprepo_short_url) ||
                                        !std::strcmp(url, settings::mprepo_direct_url));
    auto *body = static_cast<char *>(std::malloc(limit));
    HttpResponse response;
    const bool snapshot = engine.ctx && body && preferred_feed && !refresh &&
                          (read_source(cached, body, limit, response.length) ||
                           read_source(seeded, body, limit, response.length));
    const bool use_direct = preferred_feed && refresh;
    if (!engine.ctx || !body || (!snapshot && !public_get(use_direct ? settings::mprepo_direct_url : url,
                                                         body, limit, response, true)))
    {
        std::free(body);
        copy_text(error, capacity, "Could not load HTTPS plugin repository");
        return false;
    }
    auto *ctx = engine.ctx;
    duk_push_lstring(ctx, body, response.length);
    if (duk_safe_call(ctx, decode_manifest, nullptr, 1, 1) != DUK_EXEC_SUCCESS ||
        !duk_is_object(ctx, -1))
    {
        std::free(body);
        copy_text(error, capacity, "Repository did not return valid JSON");
        return false;
    }
    duk_get_prop_string(ctx, -1, "plugins");
    if (!duk_is_array(ctx, -1))
    {
        std::free(body);
        copy_text(error, capacity, "Repository has no plugin list");
        return false;
    }
    if (preferred_feed && !snapshot)
        write_atomic(cached, body, response.length);
    std::free(body);
    copy_text(page.title, sizeof page.title, category_names[static_cast<int>(category)]);
    if (snapshot)
        copy_text(page.notice, sizeof page.notice, "Showing the saved bit.ly/mprepo catalog");
    const auto count = duk_get_length(ctx, -1);
    duk_uarridx_t i = offset;
    for (; i < count && page.count < max_items - (preferred_feed ? 2 : 1); ++i)
    {
        duk_get_prop_index(ctx, -1, i);
        if (duk_is_object(ctx, -1))
        {
            auto &item = page.items[page.count];
            item = {};
            property(ctx, -1, "title", item.title, sizeof item.title);
            property(ctx, -1, "synopsis", item.detail, sizeof item.detail);
            property(ctx, -1, "downloadURL", item.url, sizeof item.url);
            property(ctx, -1, "icon", item.icon, sizeof item.icon);
            property(ctx, -1, "id", item.id, sizeof item.id);
            property(ctx, -1, "version", item.version, sizeof item.version);
            property(ctx, -1, "author", item.author, sizeof item.author);
            char name[64]{};
            property(ctx, -1, "category", name, sizeof name);
            if ((category == Category::all || repo_category(name) == category) &&
                item.title[0] && !std::strncmp(item.url, "https://", 8))
            {
                copy_text(item.type, sizeof item.type, "package");
                ++page.count;
            }
        }
        duk_pop(ctx);
    }
    if (i < count)
    {
        auto &next = page.items[page.count++];
        copy_text(next.title, sizeof next.title, "More plugins");
        copy_text(next.type, sizeof next.type, "repo");
        std::snprintf(next.url, sizeof next.url, "%u", i);
    }
    if (preferred_feed)
    {
        auto &reload = page.items[page.count++];
        copy_text(reload.title, sizeof reload.title, "Refresh over HTTPS");
        copy_text(reload.type, sizeof reload.type, "repo-refresh");
    }
    return true;
#else
    (void)url;
    (void)offset;
    (void)refresh;
    (void)category;
    copy_text(error, capacity, "Plugin engine unavailable");
    return false;
#endif
}

bool install_remote(const char *url, char *error, int capacity) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    auto *body = static_cast<char *>(std::malloc(max_archive));
    HttpResponse response;
    if (!body || !public_get(url, body, max_archive, response))
    {
        std::free(body);
        copy_text(error, capacity, "Could not download plugin ZIP");
        return false;
    }
    mkdir(installed_dir, 0777);
    constexpr char temp[] = MOVIAN_PLUGIN_DIR "/.repository-download";
    auto *file = std::fopen(temp, "wb");
    bool saved = false;
    if (file)
    {
        const auto length = std::fwrite(body, 1, response.length, file);
        saved = std::fclose(file) == 0 && length == response.length;
    }
    std::free(body);
    if (!saved)
        copy_text(error, capacity, "Could not stage plugin ZIP");
    const bool installed = saved && install(temp, error, capacity);
    std::remove(temp);
    return installed;
#else
    (void)url;
    copy_text(error, capacity, "Plugin engine unavailable");
    return false;
#endif
}

bool artwork(const Plugin &plugin, const char *url, image::Image &out) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    constexpr std::size_t limit = 768 * 1024;
    char *body = nullptr;
    std::size_t size = 0;
    bool archive_bytes = false;
    if (!std::strncmp(url, "plugin:/", 8))
    {
        const char *entry = url + 8;
        if (!*entry || *entry == '/' || std::strstr(entry, "..") || std::strchr(entry, '\\'))
            return false;
        Archive archive;
        if (plugin.archive[0] && archive.load(plugin.archive))
        {
            body = archive.extract(entry, limit, size);
            archive_bytes = true;
        }
        else if (!plugin.archive[0])
        {
            char path[sizeof root + 512];
            const int length = std::snprintf(path, sizeof path, "%s%s", root, entry);
            if (length > 0 && length < static_cast<int>(sizeof path))
            {
                body = static_cast<char *>(std::malloc(limit));
                if (body && !read_source(path, body, limit, size)) size = 0;
            }
        }
    }
    else if (!std::strncmp(url, "https://", 8))
    {
        body = static_cast<char *>(std::malloc(limit));
        HttpResponse response;
        if (body && public_get(url, body, limit, response))
            size = response.length;
    }
    int w = 0, h = 0, channels = 0;
    unsigned char *pixels = nullptr;
    if (body && size &&
        stbi_info_from_memory(reinterpret_cast<unsigned char *>(body), static_cast<int>(size),
                              &w, &h, &channels) && w > 0 && h > 0 && w <= 1600 && h <= 1600)
        pixels = stbi_load_from_memory(reinterpret_cast<unsigned char *>(body),
                                       static_cast<int>(size), &w, &h, &channels, 4);
    if (archive_bytes)
        mz_free(body);
    else
        std::free(body);
    if (pixels)
    {
        out = {w, h, reinterpret_cast<std::uint32_t *>(pixels)};
        return true;
    }
#else
    (void)plugin;
    (void)url;
    (void)out;
#endif
    return false;
}

namespace {
#ifdef MOVIAN_HAVE_DUKTAPE
bool bridge_selected(const Plugin &plugin) noexcept
{
    if(!storage::valid_id(plugin.id)) return false;
    Plugin entries[max_installed]{};
    const int count=catalog(entries);
    for(int i=0;i<count;++i)
        if(!std::strcmp(entries[i].id,plugin.id)&&!std::strcmp(entries[i].archive,plugin.archive))
            return true;
    return false;
}
bool temporary_selected(const Plugin &plugin) noexcept
{
    if(!storage::valid_id(plugin.id))return false;
    Plugin entries[max_installed]{};
    const int count=catalog(entries);
    unsigned matches=0;bool exact=false;
    for(int i=0;i<count;++i)if(!std::strcmp(entries[i].id,plugin.id)){
        ++matches;exact|=!std::strcmp(entries[i].archive,plugin.archive);
    }
    return matches==1&&exact;
}
#endif
}
CookieBridgeResult cookie_bridge_import(const Plugin &plugin,const char *origin,const char *header,
                                        std::size_t length,unsigned ttl_seconds,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    const auto ops=storage::descriptor_ops();
    if(!ops.writable()||!bridge_selected(plugin)) return CookieBridgeResult::unavailable;
    return cookie_bridge::import_session(plugin_roots().profile.value,plugin.id,origin,header,length,time(nullptr),ttl_seconds,status,ops);
#else
    (void)plugin;(void)origin;(void)header;(void)length;(void)ttl_seconds;return CookieBridgeResult::unavailable;
#endif
}
CookieBridgeResult cookie_bridge_status(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    const auto ops=storage::descriptor_ops();
    if(!ops.readable()||!bridge_selected(plugin)) return CookieBridgeResult::unavailable;
    return cookie_bridge::inspect_session(plugin_roots().profile.value,plugin.id,origin,time(nullptr),false,status,ops);
#else
    (void)plugin;(void)origin;return CookieBridgeResult::unavailable;
#endif
}
CookieBridgeResult cookie_bridge_clear(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    const auto ops=storage::descriptor_ops();
    if(!ops.writable()||!bridge_selected(plugin)) return CookieBridgeResult::unavailable;
    return cookie_bridge::inspect_session(plugin_roots().profile.value,plugin.id,origin,time(nullptr),true,status,ops);
#else
    (void)plugin;(void)origin;return CookieBridgeResult::unavailable;
#endif
}

CookieBridgeResult temporary_cookie_bridge_import(const Plugin &plugin,const char *origin,const char *header,
    std::size_t length,unsigned ttl_seconds,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    if(!temporary_selected(plugin))return CookieBridgeResult::unavailable;
    const std::lock_guard<cookie_bridge::JarLock> lock(cookie_bridge::lock_for(plugin.id));
    return temporary_session::import(plugin.id,origin,header,length,time(nullptr),monotonic_ms(),ttl_seconds,status);
#else
    (void)plugin;(void)origin;(void)header;(void)length;(void)ttl_seconds;return CookieBridgeResult::unavailable;
#endif
}
CookieBridgeResult temporary_cookie_bridge_status(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    if(!temporary_selected(plugin))return CookieBridgeResult::unavailable;
    const std::lock_guard<cookie_bridge::JarLock> lock(cookie_bridge::lock_for(plugin.id));
    return temporary_session::inspect(plugin.id,origin,time(nullptr),monotonic_ms(),false,status);
#else
    (void)plugin;(void)origin;return CookieBridgeResult::unavailable;
#endif
}
CookieBridgeResult temporary_cookie_bridge_clear(const Plugin &plugin,const char *origin,CookieBridgeStatus &status) noexcept
{
    status={};
#ifdef MOVIAN_HAVE_DUKTAPE
    if(!temporary_selected(plugin))return CookieBridgeResult::unavailable;
    const std::lock_guard<cookie_bridge::JarLock> lock(cookie_bridge::lock_for(plugin.id));
    return temporary_session::inspect(plugin.id,origin,time(nullptr),monotonic_ms(),true,status);
#else
    (void)plugin;(void)origin;return CookieBridgeResult::unavailable;
#endif
}
void temporary_cookie_bridge_tick() noexcept { temporary_session::prune(time(nullptr),monotonic_ms()); }
void temporary_cookie_bridge_clear_all() noexcept { temporary_session::clear_all(); }

bool kinozal_login_origin(char (&origin)[264]) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    char domain[256]{}, protocol[256]{};
    if (read_option(kinozal_id, "protocol", protocol) && std::strcmp(protocol, "https://"))
        return false;
    if (!read_option(kinozal_id, "domain", domain))
        copy_text(domain, sizeof domain, "xdomain0");
    const bool first = !std::strcmp(domain, "xdomain0");
    if (first || !std::strcmp(domain, "xdomainx"))
    {
        if (!read_option(kinozal_id, first ? "domain0" : "domainx", domain) && first)
            copy_text(domain, sizeof domain, kinozal_primary_host);
    }
    // KinoZal.TV 0.1.3.10 stores its mirror choices as HTTPS origins.
    const char *host = !std::strncmp(domain, "https://", 8) ? domain + 8 : domain;
    if (!*host || std::strlen(host) > 253 || !std::strchr(host, '.')) return false;
    for (const char *label = host; *label;)
    {
        const auto length = std::strcspn(label, ".");
        if (!length || length > 63 || label[0] == '-' || label[length - 1] == '-' ||
            std::strspn(label, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-") != length)
            return false;
        if (!label[length]) break;
        label += length + 1;
        if (!*label) return false;
    }
    std::snprintf(origin, sizeof origin, "https://%s", host);
    return true;
#else
    (void)origin;
    return false;
#endif
}

namespace
{
// The keyring lives beside the cookie jar under <id>.stores and is written
// through the same 0600 tmp+rename path.
bool keyring_path(char *path, std::size_t capacity)
{
    const int written = std::snprintf(path, capacity, "%s/%s.stores/keyring", installed_dir, kinozal_id);
    return written > 0 && static_cast<std::size_t>(written) < capacity;
}

bool kinozal_keyring_save(const char *username, const char *password)
{
    Keyring key{};
    if (!Keyring::text(username, sizeof key.username) || !Keyring::text(password, sizeof key.password))
        return false;
    std::memcpy(key.username, username, std::strlen(username));
    std::memcpy(key.password, password, std::strlen(password));
    char path[256];
    const bool ok = keyring_path(path, sizeof path) &&
                    write_plugin_file(path, reinterpret_cast<const char *>(&key), sizeof key, true);
    erase(reinterpret_cast<char *>(&key), sizeof key);
    return ok;
}

bool kinozal_keyring_load(char *username, std::size_t username_capacity, char *password,
                          std::size_t password_capacity)
{
    char path[256];
    if (!keyring_path(path, sizeof path))
        return false;
    Keyring key{};
    auto *file = plugin_read(path);
    if (!file)
        return false;
    const auto size = std::fread(&key, sizeof key, 1, file);
    const bool ok = size == 1 && std::fgetc(file) == EOF && key.valid();
    std::fclose(file);
    if (ok && username_capacity >= sizeof key.username && password_capacity >= sizeof key.password) {
        std::memcpy(username, key.username, sizeof key.username);
        std::memcpy(password, key.password, sizeof key.password);
    }
    erase(reinterpret_cast<char *>(&key), sizeof key);
    return ok && username_capacity >= sizeof key.username && password_capacity >= sizeof key.password;
}
}

bool kinozal_login(const char *origin, const char *username, const char *password,
                   char *error, int capacity) noexcept
{
    char selected[264]{};
    if (!kinozal_login_origin(selected) || std::strcmp(origin, selected))
    {
        copy_text(error, capacity, "Select the KinoZal.TV domain and HTTPS in plugin settings");
        return false;
    }
    char form[1600] = "username=";
    char *out = form + sizeof("username=") - 1;
    constexpr char field[] = "&password=";
    const char *end = form + sizeof form;
    if (!username[0] || !password[0] || !form_value(out, end, username) ||
        end - out < static_cast<int>(sizeof field - 1))
    {
        erase(form, sizeof form);
        copy_text(error, capacity, "Invalid KinoZal.TV credentials");
        return false;
    }
    std::memcpy(out, field, sizeof field - 1);
    out += sizeof field - 1;
    constexpr char return_to[] = "&returnto=";
    if (!form_value(out, end, password) || end - out < static_cast<int>(sizeof return_to - 1))
    {
        erase(form, sizeof form);
        copy_text(error, capacity, "KinoZal.TV credentials too long");
        return false;
    }
    std::memcpy(out, return_to, sizeof return_to - 1);
    out += sizeof return_to - 1;
    constexpr std::size_t limit = 256 * 1024;
    auto *body = static_cast<char *>(std::malloc(limit));
    HttpResponse response;
    char url[288], referer[266];
    std::snprintf(url, sizeof url, "%s/takelogin.php", selected);
    std::snprintf(referer, sizeof referer, "%s/", selected);
    Header headers[4] = {{"Content-Type", "application/x-www-form-urlencoded"},
                         {"Referer", referer}, {"Origin", selected}};
#ifdef MOVIAN_HAVE_DUKTAPE
    const int rc = body ? session_request(kinozal_id,url,true,headers,3,form,
        static_cast<std::size_t>(out-form),body,limit,response,nullptr,false) : -1;
#else
    const int rc = body ? http_request(url,true,headers,3,form,
        static_cast<std::size_t>(out-form),body,limit,response) : -1;
#endif
    erase(form, sizeof form);
    std::free(body);
    char uid[256]{}, pass[256]{};
    const bool ok = rc >= 0 && response.status >= 200 && response.status < 400 &&
                    find_cookie(response.headers, "uid", uid, sizeof uid) &&
                    find_cookie(response.headers, "pass", pass, sizeof pass);
    if (!ok && rc < 0)
        copy_text(error, capacity, "KinoZal.TV login connection failed");
    else if (!ok && response.status == 429)
        copy_text(error, capacity, "KinoZal.TV rate limited the login (HTTP 429)");
    else if (!ok && response.status == 403)
        copy_text(error, capacity, "KinoZal.TV blocked the login request (HTTP 403)");
    else if (!ok)
        copy_text(error, capacity, "KinoZal.TV did not accept the login");
    diagnostics::record("KinoZal.TV", "login status=%d result=%#x authenticated=%d",
                        response.status, static_cast<unsigned>(rc), ok);
    if (auto *log = std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log", "a"))
    {
        std::fprintf(log, "v52 KinoZal.TV login status=%d rc=%#x authenticated=%d\n",
                     response.status, static_cast<unsigned>(rc), ok);
        std::fclose(log);
    }
    // Keep the accepted credentials like the Showtime keyring so a restart or
    // an expired session can restore the login without asking again.
    if (ok)
        kinozal_keyring_save(username, password);
    erase(uid, sizeof uid);
    erase(pass, sizeof pass);
    erase(response.headers, sizeof response.headers);
    return ok;
}

bool kinozal_restore_session(const char *url) noexcept
{
#ifdef MOVIAN_HAVE_DUKTAPE
    // A selected temporary session shadows only its exact HTTPS authority.
    // Do not read persistent credentials or auto-login while it is active.
    if(temporary_session::active(kinozal_id,url,time(nullptr),monotonic_ms()))return true;
    char origin[264];
    char host[264];
    const char *path;
    if (!kinozal_login_origin(origin) || !CookieJar::origin(url, host, path))
        return false;
    // Only the selected KinoZal.TV origin can use the stored login.
    if (std::strlen(host) + 8 != std::strlen(origin) || strncasecmp(host, origin + 8, std::strlen(host)))
        return false;
    char cookies_path[256];
    std::snprintf(cookies_path, sizeof cookies_path, "%s/%s.stores/httpcookies", installed_dir, kinozal_id);
    bool authenticated = false;
    {
        auto *jar = static_cast<CookieJar *>(std::calloc(1, sizeof(CookieJar)));
        if (!jar) return false;
        if (auto *file = plugin_read(cookies_path)) {
            if (std::fread(jar, sizeof *jar, 1, file) == 1 && std::fgetc(file) == EOF) {
                const auto now = time(nullptr);
                jar->prune(now);
                bool have_uid = false, have_pass = false;
                for (const auto &entry : jar->entries)
                    if (entry.expires > now && !strcasecmp(host, entry.authority)) {
                        if (!std::strncmp(entry.pair, "uid=", 4)) have_uid = true;
                        else if (!std::strncmp(entry.pair, "pass=", 5)) have_pass = true;
                    }
                authenticated = have_uid && have_pass;
            }
            std::fclose(file);
        }
        erase(reinterpret_cast<char *>(jar), sizeof *jar);
        std::free(jar);
    }
    if (authenticated)
        return true;
    char username[128]{}, password[192]{};
    if (!kinozal_keyring_load(username, sizeof username, password, sizeof password))
        return false;
    // Back off after a rejected login so page loads do not hammer the site.
    static std::int64_t retry_after = 0;
    const auto now = time(nullptr);
    if (now < retry_after) {
        erase(username, sizeof username);
        erase(password, sizeof password);
        return false;
    }
    char error[160]{};
    diagnostics::record("KinoZal.TV", "restoring stored login for %s", host);
    const bool restored = kinozal_login(origin, username, password, error, sizeof error);
    retry_after = restored ? 0 : now + 600;
    if (!restored)
        diagnostics::record("KinoZal.TV", "stored login failed: %s", error);
    if (auto *log = std::fopen(MOVIAN_DOWNLOAD0 "/plugin-http.log", "a"))
    {
        std::fprintf(log, "v52 KinoZal.TV auto-login restored=%d\n", restored);
        std::fclose(log);
    }
    erase(username, sizeof username);
    erase(password, sizeof password);
    return restored;
#else
    (void)url;
    return false;
#endif
}
} // namespace movian::plugins
