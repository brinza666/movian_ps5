// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstddef>

namespace movian::network {
enum class ServiceProtocol { smb, ftp };
struct DiscoveredService {
    ServiceProtocol protocol=ServiceProtocol::smb;
    char name[96]{};
    char host[16]{}; // DNS-SD A record; IPv4 local addresses only
    unsigned port=0;
};
// One user-triggered mDNS/DNS-SD query; no address/port scanning, no auth.
// A service advertisement is not a successful connection or SMB share list.
class ServiceDiscovery {
public:
    static constexpr int limit=16;
    ~ServiceDiscovery(){cancel();}
    ServiceDiscovery()=default;
    ServiceDiscovery(const ServiceDiscovery &)=delete;
    bool start() noexcept;
    bool poll() noexcept; // true if results/status changed; nonblocking
    void cancel() noexcept;
    bool active() const noexcept {return fd_>=0;}
    int count() const noexcept {return count_;}
    bool failed() const noexcept {return failed_;}
    const DiscoveredService &result(int i) const noexcept {return results_[i];}
#ifdef MOVIAN_DISCOVERY_TEST
    bool start_test(unsigned port) noexcept;
#endif
private:
    struct Record {std::uint16_t type=0,port=0;char owner[256]{},target[256]{};std::uint32_t address=0;};
    bool begin(std::uint32_t address,unsigned port,bool loopback) noexcept;
    bool consume(const std::uint8_t *data,std::size_t size) noexcept;
    void rebuild() noexcept;
    int fd_=-1,count_=0,records_=0;
    std::uint16_t id_=0,port_=0;
    std::uint64_t deadline_=0;
    bool loopback_=false,failed_=false;
    Record cache_[48]{};
    DiscoveredService results_[limit]{};
};
// Explicitly select an advertisement. FTP uses its root; SMB requires an
// actual share name (never guess). Existing slots/credentials stay intact.
// Returns selected/saved slot, or -1 on invalid/full/save failure.
int add_discovered(const DiscoveredService &service,const char *share) noexcept;
} // namespace
