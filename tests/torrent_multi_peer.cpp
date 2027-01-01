#include "torrent.hpp"
#include "plugin_http.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace { unsigned ports[2]; unsigned tracker_calls; unsigned primary_ports[2]; }

int movian::plugins::http_request(const char *url, bool post, const Header *, int, const char *,
                                  std::size_t, char *body, std::size_t capacity,
                                  HttpResponse &response) noexcept
{
    assert(!post && std::strstr(url, "&compact=1&numwant=24") && capacity >= 31);
    ++tracker_calls;
    if (!std::strncmp(url, "http://tracker.invalid/", sizeof("http://tracker.invalid/") - 1))
    {
        if (primary_ports[0])
        {
            unsigned char reply[] = {'d','5',':','p','e','e','r','s','1','2',':',
                                     127,0,0,1,0,0,127,0,0,1,0,0,'e'};
            for (int i = 0; i < 2; ++i)
            {
                reply[15 + i * 6] = static_cast<unsigned char>(primary_ports[i] >> 8);
                reply[16 + i * 6] = static_cast<unsigned char>(primary_ports[i]);
            }
            std::memcpy(body, reply, sizeof reply);
            response.length = sizeof reply;
        }
        else
        {
            constexpr char reply[] = "d5:peers0:e";
            std::memcpy(body, reply, sizeof reply - 1);
            response.length = sizeof reply - 1;
        }
        response.status = 200;
        return 0;
    }
    assert(std::strstr(url, "retracker.invalid"));
    unsigned char reply[] = {'d','5',':','p','e','e','r','s','1','8',':',
                             127,0,0,1,0,0,127,0,0,1,0,0,127,0,0,1,0,0,'e'};
    for (int i = 0; i < 2; ++i)
    {
        reply[15 + i * 6] = static_cast<unsigned char>(ports[i] >> 8);
        reply[16 + i * 6] = static_cast<unsigned char>(ports[i]);
    }
    std::memcpy(reply + 23, reply + 11, 6);
    movian::torrent::Endpoints parsed;
    assert(movian::torrent::tracker_peers(reinterpret_cast<const char *>(reply), sizeof reply, parsed));
    assert(parsed.count == 2 && parsed.seeders == -1 && parsed.leechers == -1);
    constexpr char counts[] = "d8:completei0e5:peers6:\x7f\0\0\1\xbe\x02" "10:incompletei9ee";
    assert(movian::torrent::tracker_peers(counts, sizeof counts - 1, parsed));
    assert(parsed.count == 1 && parsed.seeders == 0 && parsed.leechers == 9);
    std::memcpy(body, reply, sizeof reply);
    response.length = sizeof reply;
    response.status = 200;
    return 0;
}

int main(int argc, char **argv)
{
    using namespace std::chrono_literals;
    using Result = movian::torrent::VerifiedFile::ReadResult;
    using movian::torrent::magnet_hash;
    char hash[41];
    assert(magnet_hash("magnet:?xt=urn:btih:UVLD3QZWS6HA4IMVUTXDCOT6MJM3JX3V&dn=test", hash));
    assert(!std::strcmp(hash, "a5563dc336978e0e2195a4ee313a7e6259b4df75"));
    assert(magnet_hash("magnet:?dn=test&xt=urn:btih:uvld3qzws6ha4imvutxdcot6mjm3jx3v#end", hash));
    assert(!std::strcmp(hash, "a5563dc336978e0e2195a4ee313a7e6259b4df75"));
    // Upper-case hexadecimal hash and an encoded tracker URL with a
    // query flag remain parseable even when the display name is truncated.
    assert(magnet_hash("magnet:?xt=urn:btih:0123456789ABCDEF0123456789ABCDEF01234567&tr=http%3A%2F%2Ftracker.invalid%2Fann%3Fmagnet&dn=%D0%9A",hash));
    assert(!std::strcmp(hash,"0123456789ABCDEF0123456789ABCDEF01234567"));
    assert(!magnet_hash("magnet:?xt=urn:btih:UVLD3QZWS6HA4IMVUTXDCOT6MJM3JX30", hash));
    assert(!magnet_hash("magnet:?xt=urn:btih:UVLD3QZWS6HA4IMVUTXDCOT6MJM3JX3", hash));
    assert(!magnet_hash("magnet:?dn=x#&xt=urn:btih:UVLD3QZWS6HA4IMVUTXDCOT6MJM3JX3V", hash));
    movian::torrent::PeerInfo magnet{};
    movian::torrent::magnet_trackers("magnet:?tr=http%3a%2f%2fa%2fb%3fx%3d1%26y%3d2"
        "&tr=http://bad%00&tr=http://bad%2&tr=http://bad%gg&tr=udp://b:80"
        "&tr=udp://b:80#&tr=http://ignored", magnet);
    assert(magnet.tracker_count == 2);
    assert(!std::strcmp(magnet.trackers[0], "http://a/b?x=1&y=2"));
    assert(!std::strcmp(magnet.trackers[1], "udp://b:80"));
    assert(argc == 3 || argc == 4 || argc == 5);
    ports[0] = std::atoi(argv[1]);
    ports[1] = std::atoi(argv[2]);
    movian::torrent::VerifiedFile stream;
    char path[384]{}, error[128]{};
    std::atomic<bool> cancel{false}, done{false};
    std::atomic<unsigned> progress{0};
    bool ok = false;
    const bool small = argc == 4 && !std::strcmp(argv[3], "small");
    const bool trace = argc == 4 && !std::strcmp(argv[3], "trace");
    const bool collision = argc == 4 && !std::strcmp(argv[3], "collision");
    const bool unreliable = argc == 4 && !std::strcmp(argv[3], "unreliable");
    const bool udp = argc == 5;
    const bool dht = argc == 4 && !std::strcmp(argv[3], "dht");
    const bool private_dht = argc == 4 && !std::strcmp(argv[3], "private-dht");
    if (udp)
    {
        primary_ports[0] = std::atoi(argv[3]);
        primary_ports[1] = std::atoi(argv[4]);
    }
    if (collision || unreliable)
    {
        primary_ports[0] = ports[0];
        primary_ports[1] = ports[1];
    }
    char endpoint[24]{};
    if (small || trace)
        std::snprintf(endpoint, sizeof endpoint, "127.0.0.1:%u", ports[0]);
    std::thread transfer([&] {
        movian::torrent::TransferOptions options;
        options.connections = 2;
        options.cache = {2}; // Preserve the fixture's eight 256 KiB slots.
        if (trace) options.block_timeout_seconds = 4;
        if (collision || unreliable) options.retrackers = movian::torrent::RetrackersMode::original;
        ok = movian::torrent::download("fixture.torrent", endpoint, path, cancel,
                                        progress, error, sizeof error, stream,
                                        movian::torrent::CacheStorage::ram, options);
        done = true;
    });
    if (private_dht)
    {
        transfer.join();
        assert(!ok && tracker_calls == 1);
        return 0;
    }
    if (small)
    {
        transfer.join();
        if (!ok) std::fprintf(stderr, "%s\n", error);
        assert(ok && stream.complete() && progress == 100);
        assert(!std::strcmp(path, "fixture.mkv"));
        unsigned char sample[4]{};
        std::size_t count = 0;
        assert(stream.read(7 * 256 * 1024, sample, sizeof sample, count) == Result::data);
        assert(count == sizeof sample && sample[0] == 7);
        std::puts("Small torrent completed and remained readable in RAM");
        return 0;
    }
    unsigned char sample[4]{};
    auto read = [&](std::uint64_t offset) {
        const auto deadline = std::chrono::steady_clock::now() + (trace ? 12s : collision ? 3s : 8s);
        while (std::chrono::steady_clock::now() < deadline && !done)
        {
            std::size_t count = 0;
            if (stream.read(offset, sample, sizeof sample, count) == Result::data &&
                count == sizeof sample)
                return true;
            std::this_thread::sleep_for(10ms);
        }
        return false;
    };
    constexpr std::uint64_t span = 256 * 1024;
    if (collision)
    {
        // Start a forward request and wait for the fixture to send two of its blocks.
        const auto start_limit = std::chrono::steady_clock::now() + 5s;
        while (access("slow-peer-ready", F_OK) != 0 && std::chrono::steady_clock::now() < start_limit && !done)
        {
            std::size_t count = 0;
            assert(stream.read(10 * span, sample, sizeof sample, count) == Result::waiting);
            std::this_thread::sleep_for(10ms);
        }
        assert(access("slow-peer-ready", F_OK) == 0);
        const auto started = std::chrono::steady_clock::now();
        const bool verified = read(2 * span + span / 2) && sample[0] == 2 && sample[3] == 2;
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        cancel = true;
        transfer.join();
        std::printf("Backward read wanted=2 held=10 verified=%d elapsed_ms=%lld\n",
                    int(verified), static_cast<long long>(elapsed));
        if (!verified || !ok) return 1;
        return 0;
    }
    if (unreliable)
    {
        // An idle advertiser can vanish. Keep the productive peer available
        // until the replacement has actually delivered a verified piece.
        const bool verified = read(2 * span) && sample[0] == 2 && sample[3] == 2;
        cancel = true;
        transfer.join();
        assert(verified && ok);
        std::puts("Productive peer completed piece 2 despite an unreliable advertiser");
        return 0;
    }
    if (trace)
    {
        const bool verified = read(398 * span) && sample[0] == (398 & 255);
        cancel = true;
        transfer.join();
        assert(verified && ok);
        return 0;
    }
    const bool header = read(0) && sample[0] == 0x1a;
    if (header) std::this_thread::sleep_for(100ms);
    const bool even = header && read(398 * span) && sample[0] == (398 & 255);
    const bool odd = even && read(399 * span) && sample[0] == (399 & 255);
    cancel = true;
    transfer.join();
    if (!ok) std::fprintf(stderr, "%s\n", error);
    assert(header && even && odd && ok);
    if (dht)
    {
        assert(tracker_calls == 0);
        std::puts("DHT-only peers supplied verified pieces for a distant seek");
        return 0;
    }
    assert(tracker_calls == (udp ? 1u : 2u));
    using movian::torrent::RetrackersMode;
    movian::torrent::PeerInfo configured{};
    constexpr char tracker_file[] = "data/movian/trackers.txt";
    std::strcpy(configured.trackers[0], "http://original.invalid/announce");
    configured.tracker_count = 1;
    movian::torrent::configure_trackers(configured, tracker_file, RetrackersMode::original);
    assert(configured.tracker_count == 1);
    movian::torrent::configure_trackers(configured, tracker_file, RetrackersMode::replace);
    assert(configured.tracker_count == 2 && !std::strcmp(configured.trackers[0], "http://tracker.invalid/announce"));
    configured.private_torrent = true;
    movian::torrent::configure_trackers(configured, tracker_file, RetrackersMode::remove);
    assert(configured.tracker_count == 2);
    configured.private_torrent = false;
    movian::torrent::configure_trackers(configured, tracker_file, RetrackersMode::remove);
    assert(configured.tracker_count == 0);
    constexpr char missing_file[] = "data/movian/no-tracker-override.txt";
    movian::torrent::configure_trackers(configured, missing_file, RetrackersMode::add);
    assert(configured.tracker_count == 12);
    assert(!std::strcmp(configured.trackers[0], "http://retracker.local/announce"));
    assert(!std::strcmp(configured.trackers[11], "udp://explodie.org:6969/announce"));
    int http_count = 0, udp_count = 0;
    for (int i = 0; i < configured.tracker_count; ++i)
    {
        if (!std::strncmp(configured.trackers[i], "udp://", 6)) ++udp_count;
        else if (!std::strncmp(configured.trackers[i], "http://", 7) ||
                 !std::strncmp(configured.trackers[i], "https://", 8))
            ++http_count;
    }
    assert(http_count == 8 && udp_count == 4);
    {
        movian::torrent::PeerInfo mixed{};
        mixed.private_torrent=true;
        mixed.tracker_count=3;
        std::strcpy(mixed.trackers[0],"http://http.invalid/announce");
        std::strcpy(mixed.trackers[1],"udp://udp.invalid:1337/announce");
        std::strcpy(mixed.trackers[2],"https://https.invalid/announce");
        auto tcp=mixed,udp=mixed,both=mixed;
        using movian::torrent::TrackerProtocols;
        movian::torrent::filter_trackers(tcp,TrackerProtocols::tcp);
        movian::torrent::filter_trackers(udp,TrackerProtocols::udp);
        movian::torrent::filter_trackers(both,TrackerProtocols::tcp_udp);
        assert(tcp.tracker_count==2 && !std::strcmp(tcp.trackers[1],mixed.trackers[2]));
        assert(udp.tracker_count==1 && !std::strcmp(udp.trackers[0],mixed.trackers[1]));
        assert(both.tracker_count==3 && both.private_torrent && tcp.private_torrent && udp.private_torrent);
        movian::torrent::filter_trackers(udp,TrackerProtocols::tcp);
        assert(udp.tracker_count==0);
        std::puts("Tracker TCP/UDP selection filters effective announces and preserves private status");
    }
    movian::torrent::configure_trackers(configured, missing_file, RetrackersMode::add);
    assert(configured.tracker_count == 12);

    movian::torrent::PeerInfo saturated{};
    saturated.tracker_count = movian::torrent::PeerInfo::embedded_tracker_limit;
    for (int i = 0; i < saturated.tracker_count; ++i)
        std::snprintf(saturated.trackers[i], sizeof saturated.trackers[i], "http://original%d.invalid/announce", i);
    movian::torrent::configure_trackers(saturated, missing_file, RetrackersMode::add);
    assert(saturated.tracker_count == movian::torrent::PeerInfo::tracker_capacity);
    assert(!std::strcmp(saturated.trackers[saturated.tracker_count - 1], "udp://explodie.org:6969/announce"));
    assert(movian::torrent::probe_default_trackers());
    std::puts("Bundled default trackers: eight HTTP and four UDP loaded once; custom list takes precedence");
    std::puts("Two peers supplied complementary pieces for a distant seek");
}
