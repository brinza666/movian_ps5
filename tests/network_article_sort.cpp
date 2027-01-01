// SPDX-License-Identifier: GPL-3.0-or-later
// Run in a disposable working directory and isolated loopback network namespace.
#include "network.hpp"
#include "fs.hpp"
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace movian;
int main()
{
    std::filesystem::create_directories("download0");
    std::filesystem::create_directories("data/movian");
    for (auto *name : {"The Alpha.mp4", "Beta.mp4", "Theatre.mp4"})
        std::ofstream(std::string("data/movian/") + name) << "fixture";
    auto &cfg = network::config();
    cfg.ftp_server = true;
    cfg.ftp_port = 24091;
    std::strcpy(cfg.ftp_user, "fixture");
    std::strcpy(cfg.ftp_password, "fixture-pass");
    std::snprintf(cfg.connections[0].url, sizeof cfg.connections[0].url, "ftp://127.0.0.1:%d/", cfg.ftp_port);
    std::strcpy(cfg.connections[0].user, "fixture");
    std::strcpy(cfg.connections[0].password, "fixture-pass");
    assert(network::restart_server());
    fs::Entry entries[8]; int count=0, error=0;
    auto read = [&](bool ignore_the) {
        for (int i=0;i<800;++i) {
            if (fs::list_directory("net://0/Movian library", entries, 8, &count, &error, false,
                    fs::SortOrder::filename, true, nullptr, ignore_the) == 0) return true;
            if (error != EAGAIN) { std::fprintf(stderr, "list failed: %d\n", error); return false; }
            usleep(10000); (void)network::poll();
        }
        return false;
    };
    assert(read(false) && count==3 && !std::strcmp(entries[0].name,"Beta.mp4"));
    assert(read(true) && count==3 && !std::strcmp(entries[0].name,"The Alpha.mp4"));
    assert(!std::strcmp(entries[0].path,"net://0/Movian library/The Alpha.mp4"));
    assert(read(false) && count==3 && !std::strcmp(entries[0].name,"Beta.mp4"));
    cfg.ftp_server=false; assert(network::restart_server());
    puts("Isolated FTP article-sort toggle, async refresh and original filename/path passed");
}
