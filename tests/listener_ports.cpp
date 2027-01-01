// SPDX-License-Identifier: GPL-3.0-or-later
#include "diagnostics.hpp"
#include "network.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <unistd.h>

int main() {
    using movian::network::valid_ftp_port;
    static_assert(valid_ftp_port(movian::network::Config{}.ftp_port));
    static_assert(!valid_ftp_port(movian::diagnostics::port));
    constexpr long reserved[] = {
        -1, 0, 1023, 1337, 2121, 2159, 2323, 3232, 8080, 8081,
        9020, 9021, 9028, 9081, 9090, 9120, 10101, 12800, 30001, 42000, 65535
    };
    for (long n : reserved) assert(!valid_ftp_port(n));
    for (long n = 12000; n <= 12010; ++n) assert(!valid_ftp_port(n));
    assert(valid_ftp_port(1024) && valid_ftp_port(7777) && valid_ftp_port(30000));
    for (unsigned seed = 0; seed < 10000; ++seed)
        for (unsigned i = 0; i < movian::network::dynamic_attempts; ++i)
            assert(valid_ftp_port(movian::network::dynamic_port(seed,i)));
    using namespace movian::network;
    auto &cfg = config();
    cfg.ftp_server = true;
    std::strcpy(cfg.system_name, "fixture");
    std::strcpy(cfg.ftp_user, "fixture");
    std::strcpy(cfg.ftp_password, "fixture");
    std::strcpy(cfg.connections[0].url, "ftp://localhost/share");
    assert(save());

    // Simulate an older saved config without permitting new invalid saves.
    cfg.ftp_port = 30001;
    assert(!save() && !restart_server());
    auto *file = std::fopen("download0/network-private.bin", "r+b");
    assert(file && !std::fseek(file, -static_cast<long>(sizeof cfg), SEEK_END));
    assert(std::fwrite(&cfg, sizeof cfg, 1, file) == 1 && !std::fclose(file));
    load();
    assert(!cfg.ftp_server && cfg.ftp_port == Config{}.ftp_port);
    assert(!std::strcmp(cfg.connections[0].url, "ftp://localhost/share"));
    assert(!std::strcmp(cfg.system_name, "fixture"));

    cfg.ftp_server = true;
    cfg.ftp_port = 18000 + getpid() % 1000;
    assert(save());
    load();
    assert(cfg.ftp_server && restart_server());
    std::printf("%u\n", cfg.ftp_port);
    std::fflush(stdout);
    std::getchar();
    cfg.ftp_server = false;
    assert(restart_server());
}
