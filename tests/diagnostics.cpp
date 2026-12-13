#include "diagnostics.hpp"

#include <cassert>
#include <atomic>
#include <cstring>
#include <fstream>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace
{
int connect_local()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    assert(fd >= 0);
    timeval timeout{2, 0};
    assert(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0);
    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port = htons(movian::diagnostics::port);
    dest.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, reinterpret_cast<const sockaddr *>(&dest), sizeof dest) == 0) return fd;
    close(fd);
    return -1;
}

std::string request(const char *line)
{
    const int fd = connect_local();
    assert(fd >= 0);
    const std::string query = std::string(line) + "\r\nHost: localhost\r\n\r\n";
    assert(send(fd, query.data(), query.size(), 0) == static_cast<ssize_t>(query.size()));
    std::string result;
    char chunk[512];
    for (;;)
    {
        const auto got = recv(fd, chunk, sizeof chunk, 0);
        assert(got >= 0);
        if (!got) break;
        result.append(chunk, static_cast<std::size_t>(got));
    }
    close(fd);
    return result;
}
}

int main()
{
    using namespace movian::diagnostics;
    assert(connect_local() == -1);
    record("decoder", "evicted marker");
    for (int i = 0; i < 220; ++i) record("peer", "piece %d", i);
    record("decoder", "line\nbreak");
    Entry entries[192]{};
    assert(copy_entries(nullptr, 192) == 0);
    assert(copy_entries(entries, 0) == 0);
    assert(copy_entries(entries, 192) == 192);
    assert(entries[0].sequence == 31 && entries[191].sequence == 222);
    assert(std::strstr(entries[191].text, "[decoder] line break"));
    Entry latest[3]{};
    assert(copy_entries(latest, 3) == 3);
    assert(latest[0].sequence == 220 && latest[2].sequence == 222);
    record("ring", "new record");
    assert(copy_entries(entries, 192) == 192);
    assert(entries[190].sequence == latest[2].sequence);
    assert(std::strcmp(entries[190].text, latest[2].text) == 0);
    assert(enable(true));
    assert(request("GET /api/logfile HTTP/1.1").find("/api/logfile/0") != std::string::npos);
    assert(lan_enabled());
    const auto log = request("GET /api/logfile/0?mode=download HTTP/1.1");
    assert(request("GET /api/logfile/0 HTTP/1.1") == log);
    assert(log.starts_with("HTTP/1.1 200 OK"));
    assert(log.find("evicted marker") == std::string::npos);
    assert(log.find("[peer] piece 219\n") != std::string::npos);
    assert(log.find("[decoder] line break\n") != std::string::npos);
    assert(request("POST /api/logfile/0 HTTP/1.1").starts_with("HTTP/1.1 405"));
    assert(request("GET /settings.txt HTTP/1.1").starts_with("HTTP/1.1 404"));
    const int pending = connect_local();
    assert(pending >= 0 && enable(false));
    assert(!lan_enabled());
    close(pending);
    assert(connect_local() == -1);
    assert(enable(true) && enable(false));

    int occupied = socket(AF_INET, SOCK_STREAM, 0);
    assert(occupied >= 0);
    int reuse = 1;
    assert(setsockopt(occupied, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    assert(bind(occupied, reinterpret_cast<sockaddr *>(&address), sizeof address) == 0);
    assert(listen(occupied, 1) == 0);
    assert(enable(true) && !lan_enabled());
    record("fallback", "record written after TCP bind failed");
    assert(enable(false));
    std::ifstream log_file("download0/remote-diagnostics.log");
    const std::string saved((std::istreambuf_iterator<char>(log_file)), {});
    assert(saved.find("[fallback] record written after TCP bind failed") != std::string::npos);
    assert(!connect_test_client("203.0.113.1"));
    assert(connect_test_client("127.0.0.1"));
    const int peer = accept(occupied, nullptr, nullptr);
    assert(peer >= 0 && !lan_enabled());
    timeval timeout{2, 0};
    assert(setsockopt(peer, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0);
    const std::string get = "GET /api/logfile/0 HTTP/1.1\r\nHost: localhost\r\n\r\n";
    for (int i = 0; i < 2; ++i) {
        const auto marker = "paired marker " + std::to_string(i);
        record("test", "%s", marker.c_str());
        assert(send(peer, get.data(), get.size(), 0) == static_cast<ssize_t>(get.size()));
        std::string response;
        char buf[512];
        // Worker startup can append a log entry after our marker.
        std::size_t end = std::string::npos;
        while (response.size() < end) {
            const auto n = recv(peer, buf, sizeof buf, 0);
            assert(n > 0);
            response.append(buf, n);
            assert(response.size() <= 40000);
            const auto body = response.find("\r\n\r\n");
            if (end == std::string::npos && body != std::string::npos) {
                constexpr char field[] = "\r\nContent-Length: ";
                const auto pos = response.find(field);
                assert(pos < body);
                const auto length = std::stoul(response.substr(pos + sizeof(field) - 1));
                assert(length <= 192 * 200);
                end = body + 4 + length;
            }
        }
        assert(response.size() == end);
        assert(response.find("[test] " + marker + "\n") != std::string::npos);
        assert(response.starts_with("HTTP/1.1 200 OK"));
        assert(response.find("Connection: keep-alive") != std::string::npos);
    }
    assert(enable(false));
    char byte;
    assert(recv(peer, &byte, 1, 0) == 0);
    close(peer);
    close(occupied);

    assert(capture_file() && !lan_enabled());
    record("boot", "file-only capture before worker startup");
    assert(enable(false));
    std::ifstream boot_log("download0/remote-diagnostics.log");
    const std::string boot_saved((std::istreambuf_iterator<char>(boot_log)), {});
    assert(boot_saved.find("file-only capture before worker startup")!=std::string::npos);

    // A copied record's sequence and text must be one coherent publication even
    // while the ring wraps repeatedly on another thread.
    Entry before{};
    assert(copy_entries(&before, 1) == 1);
    std::atomic<bool> finished{false};
    std::thread writer([&] {
        for (int i = 1; i <= 3000; ++i) record("concurrent", "sequence-offset %d", i);
        finished = true;
    });
    do {
        const auto count = copy_entries(entries, 192);
        for (std::size_t i = 0; i < count; ++i) {
            assert(entries[i].text[199] == 0);
            if (i) assert(entries[i].sequence == entries[i - 1].sequence + 1);
            if (entries[i].sequence > before.sequence) {
                const auto marker = std::string("[concurrent] sequence-offset ") + std::to_string(entries[i].sequence - before.sequence);
                assert(std::strstr(entries[i].text, marker.c_str()));
            }
        }
    } while (!finished);
    writer.join();
    assert(copy_entries(&before, 1) == 1);
    assert(std::strstr(before.text, "[concurrent] sequence-offset 3000"));
    const char *areas[] = {"tracker", "connection", "download", "upload", "disk"};
    for (unsigned i = 0; i < 5; ++i)
    {
        set_torrent_categories(1u << i);
        const auto previous = before.sequence;
        for (auto area : areas) record(area, "fixture");
        assert(copy_entries(&before, 1) == 1 && before.sequence == previous + 1);
        assert(std::strstr(before.text, areas[i]));
    }
    set_torrent_categories(normal_categories);
}
