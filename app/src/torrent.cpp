// SPDX-License-Identifier: GPL-3.0-or-later
#include "torrent.hpp"
#include "paths.hpp"
#include "diagnostics.hpp"
#include "input_file.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <limits>
#include <sys/stat.h>

namespace movian::torrent
{
namespace
{
struct Slice
{
    const char *data = nullptr;
    std::size_t size = 0;

    bool equals(const char *literal) const
    {
        return std::strlen(literal) == size && !std::memcmp(data, literal, size);
    }
};

struct Reader
{
    const char *at, *end;
    char peek() const { return at < end ? *at : '\0'; }
    bool take(char token)
    {
        if (peek() != token || at == end) return false;
        ++at;
        return true;
    }
    bool number(std::uint64_t &value)
    {
        value = 0;
        if (peek() < '0' || peek() > '9') return false;
        if (take('0')) return peek() < '0' || peek() > '9';
        while (peek() >= '0' && peek() <= '9')
        {
            const unsigned digit = static_cast<unsigned>(*at++ - '0');
            if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) return false;
            value = value * 10 + digit;
        }
        return true;
    }
    bool text(Slice &value)
    {
        std::uint64_t length;
        if (!number(length) || !take(':') || length > static_cast<std::size_t>(end - at))
            return false;
        value = {at, static_cast<std::size_t>(length)};
        at += value.size;
        return true;
    }
    bool integer(std::uint64_t &value) { return take('i') && number(value) && take('e'); }

    bool skip(int depth = 0)
    {
        if (depth >= 24) return false;
        if (take('i'))
        {
            const bool negative = take('-');
            std::uint64_t value;
            return number(value) && (!negative || value != 0) && take('e');
        }
        const char kind = peek();
        if (kind == 'l' || kind == 'd')
        {
            ++at;
            while (!take('e'))
            {
                Slice key;
                if ((kind == 'd' && !text(key)) || !skip(depth + 1)) return false;
            }
            return true;
        }
        Slice ignored;
        return text(ignored);
    }
};

bool append_component(char *path, std::size_t capacity, Slice piece)
{
    if (!piece.size || piece.equals(".") || piece.equals(".."))
        return false;
    for (std::size_t i = 0; i < piece.size; ++i)
        if (static_cast<unsigned char>(piece.data[i]) < 32 || piece.data[i] == '/' ||
            piece.data[i] == '\\' || piece.data[i] == ':')
            return false;
    auto length = std::strlen(path);
    if ((length ? 1 : 0) + length + piece.size >= capacity)
        return false;
    if (length) path[length++] = '/';
    std::memcpy(path + length, piece.data, piece.size);
    path[length + piece.size] = 0;
    return true;
}

bool read_file(Reader &reader, File &file)
{
    bool length = false;
    bool path = false;
    if (!reader.take('d')) return false;
    while (!reader.take('e'))
    {
        Slice key;
        if (!reader.text(key)) return false;
        if (key.equals("length"))
        {
            if (length || !reader.integer(file.size)) return false;
            length = true;
        }
        else if (key.equals("path"))
        {
            if (path || !reader.take('l')) return false;
            while (!reader.take('e'))
            {
                Slice part;
                if (!reader.text(part) || !append_component(file.path, sizeof file.path, part))
                    return false;
            }
            path = file.path[0] != 0;
        }
        else if (!reader.skip())
            return false;
    }
    return length && path;
}

bool read_info(Reader &reader, Metadata &out, PeerInfo *peer)
{
    bool have_title = false, single = false, multiple = false, truncated = false;
    std::uint64_t size = 0;
    std::uint64_t piece_length = 0;
    Slice pieces{};
    if (!reader.take('d')) return false;
    while (!reader.take('e'))
    {
        Slice key;
        if (!reader.text(key)) return false;
        if (key.equals("name"))
        {
            Slice title;
            if (have_title || !reader.text(title) ||
                !append_component(out.title, sizeof out.title, title))
                return false;
            have_title = true;
        }
        else if (key.equals("length"))
        {
            if (single || !reader.integer(size)) return false;
            single = true;
        }
        else if (key.equals("files"))
        {
            if (multiple || !reader.take('l')) return false;
            multiple = true;
            while (!reader.take('e'))
            {
                File file{};
                if (!read_file(reader, file)) return false;
                if (file.size > UINT64_MAX - size) return false;
                size += file.size;
                if (out.count < max_files) out.files[out.count++] = file;
                else truncated = true;
            }
        }
        else if (key.equals("piece length"))
        {
            if (piece_length || !reader.integer(piece_length) || !piece_length)
                return false;
        }
        else if (key.equals("pieces"))
        {
            if (pieces.data || !reader.text(pieces)) return false;
        }
        else if (key.equals("private"))
        {
            std::uint64_t flag;
            if (!reader.integer(flag)) return false;
            if (peer) peer->private_torrent |= flag != 0;
        }
        else if (!reader.skip())
            return false;
    }
    if (!have_title || single == multiple) return false;
    out.stream_only = size > 96 * 1024 * 1024 || piece_length > 4 * 1024 * 1024;
    const auto *extension = std::strrchr(out.title, '.');
    const bool matroska = extension && (!strcasecmp(extension, ".mkv") ||
                                        !strcasecmp(extension, ".webm"));
    // Rolling cache addresses are still single-file only.
    out.direct_peer = (single || (!truncated && !out.stream_only)) && size &&
                      size <= 64ULL * 1024 * 1024 * 1024 && piece_length &&
                      piece_length <= 16 * 1024 * 1024 && (!out.stream_only || matroska) && pieces.data &&
                      ((size - 1) / piece_length + 1) * 20 == pieces.size;
    if (peer && !out.direct_peer)
        return false;
    if (peer)
    {
        peer->total_size = size;
        peer->piece_length = piece_length;
        peer->pieces = pieces.data;
        peer->hash_bytes = pieces.size;
        peer->stream_only = out.stream_only;
    }
    if (single)
    {
        std::snprintf(out.files[0].path, sizeof out.files[0].path, "%s", out.title);
        out.files[0].size = size;
        out.count = 1;
    }
    else
        for (int i = 0; i < out.count; ++i)
        {
            char file[384];
            const int length = std::snprintf(file, sizeof file, "%s/%s", out.title, out.files[i].path);
            if (length < 0 || length >= static_cast<int>(sizeof file)) return false;
            std::memcpy(out.files[i].path, file, static_cast<std::size_t>(length) + 1);
        }
    return out.count > 0;
}

void add_tracker(Slice url, Metadata &metadata, PeerInfo *peer,
                 int limit = PeerInfo::embedded_tracker_limit)
{
    if (url.size < 8 || url.size >= sizeof(PeerInfo::trackers[0]) ||
        (std::memcmp(url.data, "http://", 7) && std::memcmp(url.data, "https://", 8) &&
         std::memcmp(url.data, "udp://", 6)))
        return;
    for (std::size_t i = 0; i < url.size; ++i)
        if (static_cast<unsigned char>(url.data[i]) <= ' ' || url.data[i] == '#')
            return;
    metadata.has_trackers = true;
    if (!peer || peer->tracker_count >= limit)
        return;
    for (int i = 0; i < peer->tracker_count; ++i)
        if (url.equals(peer->trackers[i]))
            return;
    auto *destination = peer->trackers[peer->tracker_count++];
    std::memcpy(destination, url.data, url.size);
    destination[url.size] = 0;
}

bool parse(const char *data, std::size_t size, Metadata &out, PeerInfo *peer = nullptr)
{
    Reader reader{data, data + size};
    bool found = false;
    if (!reader.take('d')) return false;
    while (!reader.take('e'))
    {
        Slice key;
        if (!reader.text(key)) return false;
        if (key.equals("info"))
        {
            const char *start = reader.at;
            if (found || !read_info(reader, out, peer)) return false;
            if (peer)
            {
                peer->info = start;
                peer->info_size = static_cast<std::size_t>(reader.at - start);
            }
            found = true;
        }
        else if (key.equals("announce"))
        {
            Slice tracker;
            if (!reader.text(tracker)) return false;
            add_tracker(tracker, out, peer);
        }
        else if (key.equals("announce-list") && reader.take('l'))
        {
            while (!reader.take('e'))
            {
                if (!reader.take('l'))
                {
                    if (!reader.skip()) return false;
                    continue;
                }
                while (!reader.take('e'))
                {
                    Slice tracker;
                    if (!reader.text(tracker)) return false;
                    add_tracker(tracker, out, peer);
                }
            }
        }
        else if (!reader.skip())
            return false;
    }
    return found && reader.at == reader.end;
}
}

bool peer_info(const char *data, std::size_t size, PeerInfo &result, int index) noexcept
{
    result = {};
    Metadata metadata{};
    if (!data || !size || !parse(data, size, metadata, &result) ||
        index < 0 || index >= metadata.count) return false;
    for (int i = 0; i < index; ++i) result.file_offset += metadata.files[i].size;
    result.file = metadata.files[index];
    return result.file.size != 0;
}

void configure_trackers(PeerInfo &info, const char *path, RetrackersMode mode) noexcept
{
    if (info.private_torrent || mode == RetrackersMode::original) return;
    if (mode == RetrackersMode::replace || mode == RetrackersMode::remove) info.tracker_count = 0;
    if (mode == RetrackersMode::remove) return;
    auto *file = std::fopen(path, "rb");
    if (!file) file = std::fopen(MOVIAN_APP0 "/assets/trackers.txt", "rb");
    if (!file) return;
    Metadata metadata{};
    char line[514];
    for (int lines = 0; lines < 64 && info.tracker_count < PeerInfo::tracker_capacity &&
         std::fgets(line, sizeof line, file); ++lines)
    {
        const auto length = std::strcspn(line, "\r\n");
        if (length == sizeof line - 1) break;
        add_tracker({line, length}, metadata, &info, PeerInfo::tracker_capacity);
    }
    std::fclose(file);
}

bool probe_default_trackers() noexcept
{
    const auto schemes = [](const PeerInfo &info, int &http, int &udp) noexcept {
        http = 0;
        udp = 0;
        for (int i = 0; i < info.tracker_count; ++i)
        {
            if (!std::strncmp(info.trackers[i], "udp://", 6)) ++udp;
            else if (!std::strncmp(info.trackers[i], "http://", 7) ||
                     !std::strncmp(info.trackers[i], "https://", 8))
                ++http;
        }
    };
    const auto bundled_shape = [&](const PeerInfo &info) noexcept {
        int http = 0, udp = 0;
        schemes(info, http, udp);
        return info.tracker_count == 12 && http == 8 && udp == 4 &&
            !std::strcmp(info.trackers[0], "http://retracker.local/announce") &&
            !std::strcmp(info.trackers[11], "udp://explodie.org:6969/announce");
    };

    PeerInfo bundled{};
    const char *const absent_path = MOVIAN_DOWNLOAD0 "/movian-trackers-absent.txt";
    configure_trackers(bundled, absent_path, RetrackersMode::add);
    int bundled_http = 0, bundled_udp = 0;
    schemes(bundled, bundled_http, bundled_udp);
    const int bundled_total = bundled.tracker_count;
    const bool bundled_match = bundled_total == 12 && bundled_http == 8 && bundled_udp == 4 &&
        bundled_shape(bundled);
    configure_trackers(bundled, absent_path, RetrackersMode::add);
    const bool bundled_once = bundled_match && bundled.tracker_count == 12 && bundled_shape(bundled);

    const char *const production = MOVIAN_DATA_DIR "/trackers.txt";
    bool production_open = false;
    if (auto *existing = std::fopen(production, "rb"))
    {
        production_open = true;
        std::fclose(existing);
    }
    [[maybe_unused]] const bool path_absent = !production_open;
    bool path_match = false;
    const char *custom_path = nullptr;
    if (production_open)
    {
#if defined(__PROSPERO__)
        path_match = false;
#else
        // Host tests already own data/movian/trackers.txt. Do not read or replace it.
        path_match = true;
        custom_path = MOVIAN_DATA_DIR "/movian-custom-trackers.txt";
#endif
    }
    else
    {
        PeerInfo loaded{};
        configure_trackers(loaded, production, RetrackersMode::add);
        const bool first = bundled_shape(loaded);
        configure_trackers(loaded, production, RetrackersMode::add);
        path_match = first && loaded.tracker_count == 12 && bundled_shape(loaded);
        custom_path = production;
    }

    int custom_total = 0, custom_http = 0, custom_udp = 0;
    bool precedence = false, custom_once = false, removed = false, wrote = false, created = false;
    if (path_match && custom_path)
    {
        if (auto *out = std::fopen(custom_path, "wb"))
        {
            created = true;
            constexpr char body[] =
                "http://custom.invalid/announce\n"
                "udp://custom.invalid:6969/announce\n";
            const auto written = std::fwrite(body, 1, sizeof body - 1, out);
            wrote = written == sizeof body - 1 && std::fclose(out) == 0;
        }
        if (wrote)
        {
            PeerInfo custom{};
            configure_trackers(custom, custom_path, RetrackersMode::replace);
            schemes(custom, custom_http, custom_udp);
            custom_total = custom.tracker_count;
            bool bundled_left = false;
            for (int i = 0; i < custom.tracker_count; ++i)
            {
                if (!std::strcmp(custom.trackers[i], "http://retracker.local/announce") ||
                    !std::strcmp(custom.trackers[i], "udp://explodie.org:6969/announce"))
                    bundled_left = true;
            }
            precedence = custom_total == 2 && custom_http == 1 && custom_udp == 1 &&
                !bundled_left &&
                !std::strcmp(custom.trackers[0], "http://custom.invalid/announce") &&
                !std::strcmp(custom.trackers[1], "udp://custom.invalid:6969/announce");
            configure_trackers(custom, custom_path, RetrackersMode::add);
            schemes(custom, custom_http, custom_udp);
            custom_total = custom.tracker_count;
            custom_once = precedence && custom_total == 2 && custom_http == 1 && custom_udp == 1 &&
                !std::strcmp(custom.trackers[0], "http://custom.invalid/announce") &&
                !std::strcmp(custom.trackers[1], "udp://custom.invalid:6969/announce");
        }
    }
    if (created && custom_path)
    {
        std::remove(custom_path);
        if (auto *left = std::fopen(custom_path, "rb")) std::fclose(left);
        else removed = true;
    }

#if defined(__PROSPERO__)
    diagnostics::record("trackers", "bundled http=%d udp=%d total=%d once=%d match=%d",
                        bundled_http, bundled_udp, bundled_total,
                        bundled_once ? 1 : 0, bundled_match ? 1 : 0);
    diagnostics::record("trackers", "path absent=%d match=%d",
                        path_absent ? 1 : 0, path_match ? 1 : 0);
    diagnostics::record("trackers", "custom total=%d http=%d udp=%d precedence=%d once=%d removed=%d",
                        custom_total, custom_http, custom_udp, precedence ? 1 : 0,
                        custom_once ? 1 : 0, removed ? 1 : 0);
#endif
    return bundled_match && bundled_once && path_match && precedence && custom_once && removed;
}

void filter_trackers(PeerInfo &info, TrackerProtocols protocols) noexcept
{
    int kept = 0;
    for (int i = 0; i < info.tracker_count; ++i) {
        const bool udp = !std::strncmp(info.trackers[i], "udp://", 6);
        const bool tcp = !std::strncmp(info.trackers[i], "http://", 7) ||
                         !std::strncmp(info.trackers[i], "https://", 8);
        if ((udp && protocols != TrackerProtocols::tcp) ||
            (tcp && protocols != TrackerProtocols::udp)) {
            if (kept != i) std::memcpy(info.trackers[kept], info.trackers[i], sizeof info.trackers[0]);
            ++kept;
        }
    }
    info.tracker_count = kept;
}

bool compact_tracker_peers(const unsigned char *data, std::size_t size, Endpoints &result) noexcept
{
    result = {};
    if (!data || size % 6) return false;
    for (std::size_t i = 0; i < size && result.count < Endpoints::capacity; i += 6)
    {
        const auto *ip = data + i;
        const unsigned port = (unsigned(ip[4]) << 8) | ip[5];
        if (!port || !ip[0] || ip[0] >= 224) continue;
        char endpoint[sizeof result.values[0]];
        std::snprintf(endpoint, sizeof endpoint, "%u.%u.%u.%u:%u", unsigned(ip[0]),
                      unsigned(ip[1]), unsigned(ip[2]), unsigned(ip[3]), port);
        bool duplicate = false;
        for (int j = 0; j < result.count && !duplicate; ++j)
            duplicate = !std::strcmp(endpoint, result.values[j]);
        if (!duplicate) std::strcpy(result.values[result.count++], endpoint);
    }
    return result.count > 0;
}

bool tracker_peers(const char *data, std::size_t size, Endpoints &result) noexcept
{
    result = {};
    if (!data || !size || size > 64 * 1024) return false;
    Reader reader{data, data + size};
    bool found = false;
    int seeders = -1, leechers = -1;
    if (!reader.take('d')) return false;
    while (!reader.take('e'))
    {
        Slice key;
        if (!reader.text(key)) return false;
        if (key.equals("failure reason")) return false;
        if ((key.equals("complete") || key.equals("incomplete")) && reader.peek() == 'i')
        {
            std::uint64_t count;
            Reader field = reader;
            if (!field.integer(count))
            {
                if (!reader.skip()) return false;
                continue;
            }
            reader.at = field.at;
            if (count <= INT32_MAX)
                (key.equals("complete") ? seeders : leechers) = static_cast<int>(count);
            continue;
        }
        if (!key.equals("peers") || reader.peek() == 'l')
        {
            if (!reader.skip()) return false;
            continue;
        }
        Slice peers;
        if (found || !reader.text(peers) || peers.size % 6) return false;
        found = true;
        compact_tracker_peers(reinterpret_cast<const unsigned char *>(peers.data), peers.size, result);
    }
    result.seeders = seeders;
    result.leechers = leechers;
    return found && reader.at == reader.end && result.count > 0;
}

#if defined(MOVIAN_TORRENT_DHT)
bool dht_reply(const char *data, std::size_t size, DhtReply &result) noexcept
{
    result = {};
    Reader packet{data, data + size};
    bool transaction = false, response = false, values = false;
    if (!packet.take('d')) return false;
    while (!packet.take('e'))
    {
        Slice key;
        if (!packet.text(key)) return false;
        if (key.equals("t"))
        {
            Slice id;
            if (transaction || !packet.text(id) || id.size != sizeof result.transaction) return false;
            std::memcpy(result.transaction, id.data, id.size);
            transaction = true;
        }
        else if (key.equals("y"))
        {
            Slice type;
            if (response || !packet.text(type) || !type.equals("r")) return false;
            response = true;
        }
        else if (key.equals("r"))
        {
            if (values || !packet.take('d')) return false;
            bool node_id = false;
            while (!packet.take('e'))
            {
                Slice field, text;
                if (!packet.text(field)) return false;
                if (field.equals("id"))
                {
                    if (node_id || !packet.text(text) || text.size != 20) return false;
                    node_id = true;
                }
                else if (field.equals("nodes"))
                {
                    if (!packet.text(text) || text.size % DhtReply::node_size) return false;
                    result.node_bytes = text.size < sizeof result.nodes ? text.size : sizeof result.nodes;
                    std::memcpy(result.nodes, text.data, result.node_bytes);
                }
                else if (field.equals("values"))
                {
                    if (!packet.take('l')) return false;
                    while (!packet.take('e'))
                    {
                        if (!packet.text(text)) return false;
                        if (text.size == DhtReply::peer_size && result.peer_bytes < sizeof result.peers)
                        {
                            std::memcpy(result.peers + result.peer_bytes, text.data, text.size);
                            result.peer_bytes += text.size;
                        }
                    }
                }
                else if (!packet.skip()) return false;
            }
            if (!node_id) return false;
            values = true;
        }
        else if (!packet.skip()) return false;
    }
    return packet.at == packet.end && transaction && response && values;
}
#endif

bool inspect(const char *path, Metadata &result) noexcept
{
    result = {};
    std::size_t size = 0;
    auto *data = input::read_bounded(path, 1024 * 1024, size);
    const bool valid = data && parse(data, size, result);
    std::free(data);
    if (!valid) result = {};
    return valid;
}

bool inspect_bytes(const char *data, std::size_t size, Metadata &result) noexcept
{
    result = {};
    return data && size && size <= 1024 * 1024 && parse(data, size, result);
}

bool local_path(const char *descriptor, const File &file, char (&result)[384]) noexcept
{
    const char *slash = std::strrchr(descriptor, '/');
    if (!slash || !file.path[0]) return false;
    const int length = std::snprintf(result, sizeof result, "%.*s/%s",
                                     static_cast<int>(slash - descriptor), descriptor, file.path);
    struct stat info{};
    return length > 0 && length < static_cast<int>(sizeof result) &&
           stat(result, &info) == 0 && S_ISREG(info.st_mode) &&
           info.st_size >= 0 && static_cast<std::uint64_t>(info.st_size) == file.size;
}

// BEP 10 extension negotiation and BEP 9 metadata (reserve eight bytes for the descriptor wrapper).
bool metadata_offer(const char *data, std::size_t size, unsigned char &id, std::size_t &bytes) noexcept
{
    Reader r{data, data + size};
    std::uint64_t extension = 0, length = 0;
    if (!r.take('d')) return false;
    while (!r.take('e'))
    {
        Slice key;
        if (!r.text(key)) return false;
        if (key.equals("metadata_size"))
        {
            if (length || !r.integer(length) || !length || length > 1024 * 1024 - 8) return false;
        }
        else if (key.equals("m"))
        {
            if (!r.take('d')) return false;
            while (!r.take('e'))
            {
                if (!r.text(key)) return false;
                if (key.equals("ut_metadata"))
                {
                    if (extension || !r.integer(extension) || !extension || extension > 255) return false;
                }
                else if (!r.skip()) return false;
            }
        }
        else if (!r.skip()) return false;
    }
    id = static_cast<unsigned char>(extension);
    bytes = length;
    return id && bytes && r.at == r.end;
}

bool metadata_payload(const char *data, std::size_t size, std::size_t bytes, unsigned index) noexcept
{
    const auto offset = std::size_t(index) * metadata_piece_size;
    if (offset >= bytes) return false;
    const auto chunk = std::min<std::size_t>(metadata_piece_size, bytes - offset);
    if (chunk >= size) return false;
    Reader r{data, data + size - chunk};
    bool type = false, piece = false, total = false;
    if (!r.take('d')) return false;
    while (!r.take('e'))
    {
        Slice key;
        std::uint64_t value;
        if (!r.text(key)) return false;
        if (key.equals("msg_type"))
        {
            if (type || !r.integer(value) || value != 1) return false;
            type = true;
        }
        else if (key.equals("piece"))
        {
            if (piece || !r.integer(value) || value != index) return false;
            piece = true;
        }
        else if (key.equals("total_size"))
        {
            if (total || !r.integer(value) || value != bytes) return false;
            total = true;
        }
        else if (!r.skip()) return false;
    }
    return type && piece && total && r.at == r.end;
}

void magnet_trackers(const char *uri, PeerInfo &info) noexcept
{
    if (std::strncmp(uri, "magnet:?", 8)) return;
    Metadata metadata{};
    for (auto *part = uri + 8; *part && *part != '#'; )
    {
        const auto *end = part + std::strcspn(part, "&#");
        if (end - part > 3 && !std::strncmp(part, "tr=", 3))
        {
            char url[sizeof info.trackers[0]];
            std::size_t n = 0;
            auto *p = part + 3;
            while (p < end && n < sizeof url)
            {
                if (*p != '%')
                {
                    url[n++] = *p++;
                    continue;
                }
                constexpr auto digits = "0123456789abcdefABCDEF";
                if (end - p < 3 || !std::strchr(digits, p[1]) || !std::strchr(digits, p[2])) break;
                char code[] = {p[1], p[2], 0};
                url[n++] = static_cast<char>(std::strtoul(code, nullptr, 16));
                p += 3;
            }
            if (p == end) add_tracker({url, n}, metadata, &info);
        }
        part = end + (*end == '&');
    }
}

bool magnet_hash(const char *uri, char (&hash)[41]) noexcept
{
    constexpr char prefix[] = "xt=urn:btih:";
    if (std::strncmp(uri, "magnet:?", 8)) return false;
    for (const char *part = uri + 8; *part && *part != '#'; )
    {
        const auto size = std::strcspn(part, "&#");
        if (size == sizeof prefix - 1 + 32 && !strncasecmp(part, prefix, sizeof prefix - 1))
        {
            // A 160-bit BTIH is exactly 32 unpadded Base32 symbols.
            const char *value = part + sizeof prefix - 1;
            unsigned bits = 0, pending = 0, out = 0;
            for (int i = 0; i < 32; ++i)
            {
                const char c = value[i];
                unsigned digit;
                if (c >= 'A' && c <= 'Z') digit = c - 'A';
                else if (c >= 'a' && c <= 'z') digit = c - 'a';
                else if (c >= '2' && c <= '7') digit = c - '2' + 26;
                else return false;
                bits = (bits << 5) | digit;
                pending += 5;
                while (pending >= 4)
                {
                    pending -= 4;
                    hash[out++] = "0123456789abcdef"[(bits >> pending) & 15];
                }
            }
            hash[out] = 0;
            return true;
        }
        if (size == sizeof prefix - 1 + 40 && !strncasecmp(part, prefix, sizeof prefix - 1))
        {
            const char *value = part + sizeof prefix - 1;
            for (int i = 0; i < 40; ++i)
                if (!std::strchr("0123456789abcdefABCDEF", value[i]))
                    return false;
            std::memcpy(hash, value, 40);
            hash[40] = 0;
            return true;
        }
        part += size;
        if (*part == '&') ++part;
    }
    return false;
}
}
