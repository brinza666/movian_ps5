// SPDX-License-Identifier: GPL-3.0-or-later
#include "plugin_http.hpp"
#include "network_runtime.hpp"
#include "input_file.hpp"
#include "paths.hpp"
#include <memory>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <time.h>

#ifndef MOVIAN_HOST_PREVIEW
extern "C" {
int sceNetPoolCreate(const char *, int, int);
int sceNetPoolDestroy(int);
int sceSslInit(std::size_t);
int sceSslTerm(int);
int sceHttpInit(int, int, std::size_t);
int sceHttpTerm(int);
int sceHttpCreateTemplate(int, const char *, int, int);
int sceHttpDeleteTemplate(int);
int sceHttpCreateConnectionWithURL(int, const char *, int);
int sceHttpDeleteConnection(int);
int sceHttpCreateRequestWithURL(int, int, const char *, std::uint64_t);
int sceHttpDeleteRequest(int);
int sceHttpSetAutoRedirect(int, int);
int sceHttpSetResolveTimeOut(int, std::uint32_t);
int sceHttpSetConnectTimeOut(int, std::uint32_t);
int sceHttpSetSendTimeOut(int, std::uint32_t);
int sceHttpSetRecvTimeOut(int, std::uint32_t);
struct CaData { const char *data; std::size_t size; };
int sceHttpsLoadCert(int, int, const CaData **, const CaData *, const CaData *);
int sceHttpsEnableOption(int, std::uint32_t);
int sceHttpAddRequestHeader(int, const char *, const char *, int);
int sceHttpSendRequest(int, const void *, std::size_t);
int sceHttpGetStatusCode(int, int *);
int sceHttpGetAllResponseHeaders(int, char **, std::size_t *);
int sceHttpReadData(int, void *, std::size_t);
}
#endif

namespace movian::plugins
{
const char *remote_torrent_url(const char *uri) noexcept
{
    if (!std::strncmp(uri, "magnet:", 7)) return uri;
    if (std::strncmp(uri, "torrent:", 8)) return nullptr;
    auto *url = uri + 8;
    if (!std::strncmp(url, "browse:", 7)) url += 7;
    else if (!std::strncmp(url, "video:", 6)) url += 6;
    if (!std::strncmp(url, "magnet:", 7)) return url;
    return !std::strncmp(url, "https://", 8) || !std::strncmp(url, "http://", 7) ? url : nullptr;
}

const char *torrent_item_class(const char *url) noexcept
{
    if (!url || !*url ||
        (std::strncmp(url, "magnet:", 7) && std::strncmp(url, "torrent:", 8)))
        return "other";
    if (!std::strncmp(url, "magnet:", 7))
        return "magnet";
    if (remote_torrent_url(url))
        return "remote";

    const char *rest = url + 8;
    int kind = 0;
    if (!std::strncmp(url, "torrent:browse:", 15))
    {
        rest = url + 15;
        kind = 1;
    }
    else if (!std::strncmp(url, "torrent:video:", 14))
    {
        rest = url + 14;
        kind = 2;
    }
    int shape = 3;
    if (!*rest)
        shape = 0;
    else if (rest[0] == '/' && rest[1] == '/')
        shape = 1;
    else if (rest[0] == '/')
        shape = 2;
    static const char *const label[3][4] = {
        {"plain-empty", "plain-scheme-rel", "plain-root", "plain-rel"},
        {"browse-empty", "browse-scheme-rel", "browse-root", "browse-rel"},
        {"video-empty", "video-scheme-rel", "video-root", "video-rel"},
    };
    return label[kind][shape];
}

bool absolute_torrent_item(const char *item_url, const char *origin, char *out, std::size_t cap) noexcept
{
    if (!item_url || !origin || !out || !cap || std::strncmp(origin, "https://", 8))
        return false;
    const char *host = origin + 8;
    if (!*host)
        return false;
    for (const char *p = host; *p; ++p)
        if (*p == '/' || *p == '@' || *p == '?' || *p == '#' || *p == '\\' ||
            static_cast<unsigned char>(*p) <= 32)
            return false;

    std::size_t prefix = 0;
    if (!std::strncmp(item_url, "torrent:browse:", 15))
        prefix = 15;
    else if (!std::strncmp(item_url, "torrent:video:", 14))
        prefix = 14;
    else
        return false;
    const char *rest = item_url + prefix;
    if (!*rest || (rest[0] == '/' && rest[1] == '/'))
        return false;

    const bool passthrough = !std::strncmp(rest, "magnet:", 7) ||
                             !std::strncmp(rest, "https://", 8) ||
                             !std::strncmp(rest, "http://", 7);
    if (!passthrough && rest[0] != '/')
    {
        const char *p = rest;
        if ((*p < 'A' || *p > 'Z') && (*p < 'a' || *p > 'z'))
            p = nullptr;
        else
        {
            ++p;
            while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
                   (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.')
                ++p;
            if (*p != ':')
                p = nullptr;
        }
        if (p)
            return false;
    }

    const char *middle = passthrough ? "" : origin;
    const bool insert_slash = !passthrough && rest[0] != '/';
    const auto middle_len = std::strlen(middle);
    const auto rest_len = std::strlen(rest);
    if (prefix >= cap || middle_len >= cap - prefix)
        return false;
    const auto after_middle = prefix + middle_len;
    if (insert_slash && after_middle + 1 >= cap)
        return false;
    if (rest_len >= cap - after_middle - (insert_slash ? 1 : 0))
        return false;
    std::memcpy(out, item_url, prefix);
    std::memcpy(out + prefix, middle, middle_len);
    auto pos = after_middle;
    if (insert_slash)
        out[pos++] = '/';
    std::memcpy(out + pos, rest, rest_len + 1);
    return true;
}

bool torrent_redirect(char *url, std::size_t capacity, const HttpResponse &response) noexcept
{
    switch (response.status)
    {
    case 301: case 302: case 303: case 307: case 308: break;
    default: return false;
    }
    const auto scheme = !std::strncmp(url, "https://", 8) ? 8u :
                        !std::strncmp(url, "http://", 7) ? 7u : 0u;
    if (!scheme) return false;
    const auto origin = scheme + std::strcspn(url + scheme, "/?#");
    if (origin == scheme || origin >= capacity) return false;
    auto prefix = origin;
    const char *path = nullptr;
    std::size_t size = 0;
    for (const char *line = response.headers; *line; )
    {
        const char *end = line + std::strcspn(line, "\n");
        if (!strncasecmp(line, "Location:", 9))
        {
            if (path) return false;
            path = line + 9;
            while (*path == ' ' || *path == '\t') ++path;
            const char *last = end;
            while (last > path && (last[-1] == '\r' || last[-1] == ' ' || last[-1] == '\t')) --last;
            // Reuse the original origin even for absolute Location values.
            if (static_cast<std::size_t>(last - path) > origin &&
                !strncasecmp(path, url, origin) && path[origin] == '/')
                path += origin;
            size = last - path;
            // A query-only Location replaces the query on the current descriptor path.
            if (size && path[0] == '?')
                prefix += std::strcspn(url + origin, "?#");
            else if (!size || (path[0] == '/' && path[1] == '/')) return false;
            else if (path[0] != '/') {
                // A sibling filename keeps the current directory, ignoring slashes in the query.
                std::size_t name = 0;
                while (name < size && !std::strchr("/?:", path[name])) ++name;
                if (url[origin] != '/' || (name < size && path[name] != '?') ||
                    (name == 1 && path[0] == '.') || (name == 2 && !std::strncmp(path, "..", 2)))
                    return false;
                prefix += std::strcspn(url + origin, "?#");
                while (prefix > origin && url[prefix - 1] != '/') --prefix;
            }
            if (prefix >= capacity || size >= capacity - prefix) return false;
            for (auto p = path; p < last; ++p)
                if (static_cast<unsigned char>(*p) <= 32 || *p == '\\' || *p == '#') return false;
        }
        line = *end ? end + 1 : end;
    }
    if (!path) return false;
    std::memcpy(url + prefix, path, size);
    url[prefix + size] = 0;
    return true;
}

std::int64_t range_total(const char *headers, std::int64_t start, std::int64_t end) noexcept
{
    if (start < 0 || end < start) return 0;
    char prefix[64];
    const int n = std::snprintf(prefix, sizeof prefix, "bytes %lld-%lld/",
        static_cast<long long>(start), static_cast<long long>(end));
    std::int64_t total = 0;
    for (const char *line = headers; *line; ) {
        const char *next = std::strstr(line, "\r\n");
        if (!next || next == line) break;
        if (!strncasecmp(line, "Content-Range:", 14)) {
            const char *p = line + 14;
            while (*p == ' ' || *p == '\t') ++p;
            if (total || strncasecmp(p, prefix, n)) return 0;
            p += n;
            while (*p >= '0' && *p <= '9') {
                const int digit = *p++ - '0';
                if (total > (INT64_MAX - digit) / 10) return 0;
                total = total * 10 + digit;
            }
            while (*p == ' ' || *p == '\t') ++p;
            if (p != next || total <= end) return 0;
        }
        line = next + 2;
    }
    return total;
}

#ifndef MOVIAN_HOST_PREVIEW
namespace
{
// ISRG Root X2 from https://letsencrypt.org/certs/isrg-root-x2.pem.
constexpr char kinozal_root_pem[] = R"PEM(-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)PEM";

struct Request
{
    int pool = -1, ssl = -1, http = -1, tmpl = -1, connection = -1, request = -1;
    ~Request()
    {
        if (request >= 0) sceHttpDeleteRequest(request);
        if (connection >= 0) sceHttpDeleteConnection(connection);
        if (tmpl >= 0) sceHttpDeleteTemplate(tmpl);
        if (http >= 0) sceHttpTerm(http);
        if (ssl >= 0) sceSslTerm(ssl);
        if (pool >= 0) sceNetPoolDestroy(pool);
    }
};

bool valid_header(const Header &header, bool tls)
{
    if (!header.name || !header.value || !header.name[0] || std::strpbrk(header.name, " :\t\r\n") ||
        std::strpbrk(header.value, "\r\n") ||
        !strcasecmp(header.name, "Host") || !strcasecmp(header.name, "Content-Length") ||
        !strcasecmp(header.name, "Transfer-Encoding"))
        return false;
    return tls || (strcasecmp(header.name, "Cookie") && strcasecmp(header.name, "Authorization"));
}

std::uint64_t now_ms()
{
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<std::uint64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}
}

int http_request(const char *url, bool post, const Header *headers, int count,
                 const char *payload, std::size_t length, char *body,
                 std::size_t capacity, HttpResponse &response) noexcept
{
    response = {};
    if (!url || !body || !capacity || count < 0 || count > 32 ||
        (count && !headers) || (length && !payload)) return -1;
    const bool tls = std::strncmp(url, "https://", 8) == 0;
    if ((!tls && std::strncmp(url, "http://", 7)) || std::strpbrk(url, "\r\n\t ") ||
        (post && !tls))
        return -1;
    const char *authority = url + (tls ? 8 : 7);
    const std::size_t authority_length = std::strcspn(authority, "/?#");
    if (!authority_length || std::memchr(authority, '@', authority_length))
        return -1;
    const auto deadline = now_ms() + 20000;
    // Limit each separately provisioned CA to its fixed fixture request.
    // Keep its bytes alive until this request's HTTP context has been destroyed.
    std::unique_ptr<char, decltype(&std::free)> ca(nullptr, std::free);
    CaData cert{};
    Request req;
    const char *stage = "net init";
    auto step = [&](const char *name, int value) { stage = name; return value; };
    auto failed = [&](int value) {
        response.failure_stage = stage;
        diagnostics::record("http", "stage=%s transport=sce-http tls=%d rc=0x%x status=%d bytes=%zu",
                            stage, tls, static_cast<unsigned>(value), response.status, response.length);
        return value;
    };
    int result = network::initialize_native();
    if (result >= 0) result = req.pool = step("pool create", sceNetPoolCreate("movian_plugin", 1024 * 1024, 0));
    if (result >= 0) result = req.ssl = step("ssl init", sceSslInit(304 * 1024));
    if (result >= 0) result = req.http = step("http init", sceHttpInit(req.pool, req.ssl, 4 * 1024 * 1024));
    const bool announce = !count &&
        !std::strncmp(url, test_retracker, sizeof test_retracker - 1) &&
        !std::strncmp(url + sizeof test_retracker - 1, test_announce, sizeof test_announce - 1);
    const bool clip = count == 1 && headers[0].name && !std::strcmp(headers[0].name, "Range") &&
        !std::strcmp(url, test_range_https);
    constexpr char site[] = "https://192.168.10.115:48645";
    const auto *route = !std::strncmp(url, site, sizeof site - 1) ? url + sizeof site - 1 : "";
    const bool rutor = !std::strcmp(route, "/top") || !std::strcmp(route, "/release/0") ||
                       !std::strcmp(route, "/download/0") || !std::strcmp(route, "/clip.torrent");
    if (result >= 0 && !post && !length && (announce || clip || rutor)) {
        const char *path = rutor ? MOVIAN_APP0 "/movian-rutor-ca.pem" :
                           clip ? MOVIAN_APP0 "/movian-range-ca.pem" : MOVIAN_APP0 "/movian-retracker-ca.pem";
        ca.reset(input::read_bounded(path, 4096, cert.size));
        cert.data = ca.get();
        const CaData *list[] = {&cert};
        result = step("fixture CA", ca ? sceHttpsLoadCert(req.http, 1, list, nullptr, nullptr) : -1);
    }
    constexpr std::size_t host_length = sizeof kinozal_primary_host - 1;
    const bool kinozal = tls && authority_length >= host_length &&
        !strncasecmp(authority, kinozal_primary_host, host_length) &&
        (authority_length == host_length ||
         (authority_length == host_length + 4 &&
          !std::memcmp(authority + host_length, ":443", 4)));
    if (result >= 0 && kinozal) {
        cert = {kinozal_root_pem, sizeof kinozal_root_pem - 1};
        const CaData *list[] = {&cert};
        result = step("KinoZal CA", sceHttpsLoadCert(req.http, 1, list, nullptr, nullptr));
    }
    if (result >= 0) result = req.tmpl = step("template create", sceHttpCreateTemplate(req.http, "Movian/PS5", 2, 0));
    // details.php on the KinoZal mirror took about 5 s; a 3 s timeout made
    // sceHttpSendRequest return 0x80431068 before the response headers.
    constexpr unsigned timeout = 15000000;
    if (result >= 0) result = step("redirect option", sceHttpSetAutoRedirect(req.tmpl, 0));
    if (result >= 0) result = step("resolve timeout", sceHttpSetResolveTimeOut(req.tmpl, timeout));
    if (result >= 0) result = step("connect timeout", sceHttpSetConnectTimeOut(req.tmpl, timeout));
    if (result >= 0) result = step("send timeout", sceHttpSetSendTimeOut(req.tmpl, timeout));
    if (result >= 0) result = step("receive timeout", sceHttpSetRecvTimeOut(req.tmpl, timeout));
    if (result >= 0 && tls) result = step("tls options", sceHttpsEnableOption(req.tmpl, 0xbd));
    if (result >= 0) result = req.connection = step("connection create", sceHttpCreateConnectionWithURL(req.tmpl, url, 0));
    if (result >= 0)
        result = req.request = step("request create", sceHttpCreateRequestWithURL(req.connection, post ? 1 : 0, url, length));
    for (int i = 0; i < count && result >= 0; ++i)
        if (valid_header(headers[i], tls))
            result = step("request header", sceHttpAddRequestHeader(req.request, headers[i].name, headers[i].value, 0));
    if (result >= 0) result = step("send request", sceHttpSendRequest(req.request, payload, length));
    if (result >= 0) result = step("status", sceHttpGetStatusCode(req.request, &response.status));
    if (result < 0)
        return failed(result);
    char *raw = nullptr;
    std::size_t raw_length = 0;
    if (sceHttpGetAllResponseHeaders(req.request, &raw, &raw_length) >= 0 && raw &&
        raw_length < sizeof response.headers)
        std::memcpy(response.headers, raw, raw_length);
    while (response.length < capacity)
    {
        if (now_ms() >= deadline)
            return failed(step("response deadline", -3));
        const int read = sceHttpReadData(req.request, body + response.length, capacity - response.length);
        if (read <= 0)
            return read < 0 ? failed(step("response read", read)) : read;
        response.length += static_cast<std::size_t>(read);
    }
    char extra;
    const int read = sceHttpReadData(req.request, &extra, 1);
    return read > 0 ? failed(step("response size limit", -2)) :
           read < 0 ? failed(step("response read", read)) : read;
}
#else
int http_request(const char *, bool, const Header *, int, const char *, std::size_t,
                 char *, std::size_t, HttpResponse &) noexcept
{
    return -1;
}
#endif
}
