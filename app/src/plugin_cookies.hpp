// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <time.h>

namespace movian::plugins {
// One bounded file per plugin. Restrict even Domain cookies to the issuing
// HTTPS authority. Session cookies get a finite lifetime across restarts.
struct CookieJar {
    struct Entry {
        std::int64_t expires;
        char authority[264], path[256], pair[1024];
    };
    Entry entries[16];

    static bool origin(const char *url, char (&host)[264], const char *&path) {
        if (std::strncmp(url, "https://", 8)) return false;
        url += 8;
        const auto n = std::strcspn(url, "/?#");
        if (!n || n >= sizeof host || std::strcspn(url, "@\\ \r\n\t") < n) return false;
        std::memcpy(host, url, n);
        host[n] = 0;
        path = url[n] == '/' ? url + n : "/";
        return true;
    }

    bool prune(std::int64_t now) {
        bool changed = false;
        for (auto &e : entries) {
            if (!e.expires) continue;
            if (e.expires <= now || e.authority[sizeof e.authority-1] ||
                e.path[sizeof e.path-1] || e.pair[sizeof e.pair-1] ||
                e.path[0] != '/' || std::strpbrk(e.pair, ";\r\n") || !std::strchr(e.pair, '=')) {
                e = {};
                changed = true;
            }
        }
        return changed;
    }

    void header(const char *url, char (&out)[4096], std::int64_t now) const {
        char host[264];
        const char *path;
        out[0] = 0;
        if (!origin(url, host, path)) return;
        // Send the most specific path first when a site shadows a session cookie.
        const Entry *matches[16];
        std::size_t count = 0;
        for (const auto &e : entries) {
            if (e.expires <= now || strcasecmp(host, e.authority)) continue;
            const auto n = std::strlen(e.path);
            if (!n || std::strncmp(path, e.path, n) ||
                (e.path[n-1] != '/' && path[n] && !std::strchr("/?#", path[n]))) continue;
            auto i = count++;
            while (i && std::strlen(matches[i-1]->path) < n) {
                matches[i] = matches[i-1];
                --i;
            }
            matches[i] = &e;
        }
        for (std::size_t i = 0; i < count; ++i) {
            const auto &e = *matches[i];
            if (std::strlen(out) + std::strlen(e.pair) + 3 > sizeof out) break;
            if (*out) std::strcat(out, "; ");
            std::strcat(out, e.pair);
        }
    }

    // The title libc has neither strptime nor timegm. HTTP dates are UTC.
    static std::int64_t http_date(const char *text) {
        char month[4]{}, zone[4]{};
        int day, year, h, m, s;
        // Legacy Set-Cookie dates use DD-Mon-YYYY.
        if ((std::sscanf(text, "%*3s, %2d %3s %4d %2d:%2d:%2d %3s",
                        &day, month, &year, &h, &m, &s, zone) != 7 &&
            std::sscanf(text, "%*3s, %2d-%3s-%4d %2d:%2d:%2d %3s",
                        &day, month, &year, &h, &m, &s, zone) != 7) ||
            std::strcmp(zone, "GMT") || year < 1601 || h < 0 || h > 23 ||
            m < 0 || m > 59 || s < 0 || s > 59) return -1;
        constexpr char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
        const char *pos = std::strstr(months, month);
        if (!pos || (pos-months)%3 || std::strlen(month) != 3) return -1;
        const int index = (pos-months)/3;
        auto leaps = [](int y) { return y/4 - y/100 + y/400; };
        int lengths[] = {31, 28 + leaps(year) - leaps(year-1), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (day < 1 || day > lengths[index]) return -1;
        if (year < 1970) return 0;
        std::int64_t days = (year-1970)*365 + leaps(year-1) - leaps(1969) + day - 1;
        for (int i = 0; i < index; ++i) days += lengths[i];
        return days*86400 + h*3600 + m*60 + s;
    }

    bool set(const char *url, char *line, std::int64_t now) {
        Entry next{};
        const char *path;
        if (!origin(url, next.authority, path)) return false;
        const char *end = path + std::strcspn(path, "?#");
        while (end > path + 1 && end[-1] != '/') --end;
        const auto dir = end > path + 1 ? end - path - 1 : 1;
        if (dir >= static_cast<int>(sizeof next.path)) return false;
        std::memcpy(next.path, path, dir);
        next.expires = now + 30 * 86400;
        char *rest = nullptr;
        char *pair = strtok_r(line, ";", &rest);
        auto trim_end = [](char *field) {
            char *end = field + std::strlen(field);
            while (end > field && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
        };
        if (pair) trim_end(pair);
        const char *eq = pair ? std::strchr(pair, '=') : nullptr;
        if (!eq || eq == pair || std::strlen(pair) >= sizeof next.pair ||
            std::strpbrk(pair, " \t\r\n")) return false;
        std::strcpy(next.pair, pair);
        bool has_age = false;
        for (char *attr = strtok_r(nullptr, ";", &rest); attr; attr = strtok_r(nullptr, ";", &rest)) {
            attr += std::strspn(attr, " \t");
            trim_end(attr);
            if (!strncasecmp(attr, "Path=", 5)) {
                if (attr[5] != '/' || std::strlen(attr+5) >= sizeof next.path) return false;
                std::strcpy(next.path, attr+5);
            } else if (!strncasecmp(attr, "Domain=", 7)) {
                const char *domain = attr + 7 + (attr[7] == '.');
                if (std::strlen(domain) != std::strcspn(next.authority, ":") ||
                    strncasecmp(next.authority, domain, std::strlen(domain))) return false;
            } else if (!strncasecmp(attr, "Max-Age=", 8)) {
                char *tail;
                const long age = std::strtol(attr+8, &tail, 10);
                if (tail == attr+8 || *tail) return false;
                next.expires = age <= 0 ? 0 : now + (age > 34560000 ? 34560000 : age);
                has_age = true;
            } else if (!has_age && !strncasecmp(attr, "Expires=", 8)) {
                next.expires = http_date(attr+8);
                if (next.expires < 0) return false;
            }
        }
        // A full jar may have expired while a request was in flight.
        // Clear invalid/expired entries before selecting a writable slot.
        prune(now);
        Entry *slot = nullptr;
        for (auto &e : entries) {
            if (!e.expires && !slot) slot = &e;
            if (!strcasecmp(e.authority, next.authority) && !std::strcmp(e.path, next.path) &&
                !std::strncmp(e.pair, pair, eq - pair + 1)) {
                slot = &e;
                break;
            }
        }
        if (!slot) return false;
        *slot = next.expires > now && eq[1] ? next : Entry{};
        return true;
    }

    bool update(const char *url, const char *headers, std::int64_t now) {
        bool changed = false;
        for (auto line = headers; *line;) {
            const auto n = std::strcspn(line, "\r\n");
            char field[2048];
            if (n > 11 && n < sizeof field && !strncasecmp(line, "Set-Cookie:", 11)) {
                std::memcpy(field, line+11, n-11);
                field[n-11] = 0;
                changed |= set(url, field + std::strspn(field, " \t"), now);
            }
            line += n;
            line += std::strspn(line, "\r\n");
        }
        return changed;
    }
};
}
