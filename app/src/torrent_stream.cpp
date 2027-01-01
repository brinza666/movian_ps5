// SPDX-License-Identifier: GPL-3.0-or-later
#include "torrent.hpp"
#include "diagnostics.hpp"
#include "paths.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#if defined(__PROSPERO__)
extern "C" {
int sceKernelMapFlexibleMemory(void **, std::size_t, int, int);
int sceKernelMunmap(void *, std::size_t);
}
#endif

namespace movian::torrent
{
VerifiedFile::~VerifiedFile() { reset(); pthread_mutex_destroy(&lock_); }

void VerifiedFile::reset() noexcept
{
#if defined(__PROSPERO__)
    if (buffer_)
    {
        const int rc = sceKernelMunmap(buffer_, mapped_);
        diagnostics::record("cache", "unmap bytes=%zu rc=%d", mapped_, rc);
    }
#else
    std::free(buffer_);
#endif
    buffer_ = nullptr;
    mapped_ = 0;
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
    if (file_[0]) ::unlink(file_);
    file_[0] = 0;
    total_ = 0;
    verified_ = 0;
    piece_size_ = 0;
    slots_active_ = 0;
    rolling_slots_ = 0;
    tail_slots_ = 0;
    tail_start_ = 0;
    read_ahead_slots_ = 0;
    preload_slots_ = 0;
    requested_ = 0;
    reading_ = false;
    for (auto &slot : slots_) slot = {};
    state_ = State::idle;
}

bool VerifiedFile::allocate(std::size_t capacity, CacheStorage storage) noexcept
{
    if (storage == CacheStorage::ram)
    {
#if defined(__PROSPERO__)
        constexpr std::size_t page_mask = 16 * 1024 - 1;
        const auto bytes = (capacity + page_mask) & ~page_mask;
        void *mapping = nullptr;
        const int rc = sceKernelMapFlexibleMemory(&mapping, bytes, 0x03, 0);
        diagnostics::record("cache", "ram bytes=%zu result=%#x", bytes, static_cast<unsigned>(rc));
        if (auto *log = std::fopen(MOVIAN_LOG_PATH, "a"))
        {
            std::fprintf(log, "v52 torrent RAM allocate bytes=%zu rc=%#x\n", bytes,
                         static_cast<unsigned>(rc));
            std::fclose(log);
        }
        if (rc != 0 || !mapping) return false;
        mapped_ = bytes;
        buffer_ = static_cast<unsigned char *>(mapping);
#else
        buffer_ = static_cast<unsigned char *>(std::malloc(capacity));
        mapped_ = capacity;
#endif
        return buffer_ != nullptr;
    }
    timespec now{};
    clock_gettime(CLOCK_REALTIME, &now);
    const auto serial = static_cast<unsigned long long>(now.tv_sec) * 1000000000 + now.tv_nsec;
    auto create_file = [&](const char *directory) {
        for (unsigned attempt = 0; attempt < 4; ++attempt)
        {
            std::snprintf(file_, sizeof file_, "%s/.movian-cache-%llx", directory, serial + attempt);
            fd_ = ::open(file_, O_RDWR | O_CREAT | O_EXCL, 0600);
            if (fd_ >= 0 || errno != EEXIST) break;
        }
    };
    if (storage == CacheStorage::internal)
    {
        create_file(MOVIAN_DOWNLOAD0);
    }
    else if (storage == CacheStorage::usb)
    {
        for (int i = 0; i < 4 && fd_ < 0; ++i)
        {
            char directory[32];
#ifdef MOVIAN_HOST_PREVIEW
            std::snprintf(directory, sizeof directory, "usb%d", i);
#else
            std::snprintf(directory, sizeof directory, "/mnt/usb%d", i);
#endif
            create_file(directory);
        }
    }
    const int error = fd_ < 0 ? errno : 0;
    // Capture the name before unlink or clearing file_. Host builds do not log it.
#ifdef __PROSPERO__
    char opened[sizeof file_]{};
    if (fd_ >= 0) std::memcpy(opened, file_, sizeof opened);
#endif
    int unlinked = 0;
    if (fd_ >= 0 && storage == CacheStorage::internal && ::unlink(file_) == 0)
        unlinked = 1;
#ifdef __PROSPERO__
    diagnostics::record("cache", "storage mode=%d path=%s unlinked=%d errno=%d",
                        static_cast<int>(storage), fd_ < 0 ? "-" : opened, unlinked, error);
    if (auto *log = std::fopen(MOVIAN_LOG_PATH, "a"))
    {
        std::fprintf(log, "v52 torrent storage open mode=%d path=%s unlinked=%d errno=%d\n",
                     static_cast<int>(storage), fd_ < 0 ? "-" : opened, unlinked, error);
        std::fclose(log);
    }
#else
    (void)error;
#endif
    if (fd_ < 0)
    {
        file_[0] = 0;
        return false;
    }
    if (unlinked) file_[0] = 0;
    return true;
}

bool VerifiedFile::write_bytes(std::size_t offset, const void *data, std::size_t size) noexcept
{
    if (buffer_)
    {
        if (buffer_ + offset != data) std::memcpy(buffer_ + offset, data, size);
        return true;
    }
    if (::lseek(fd_, static_cast<off_t>(offset), SEEK_SET) < 0) return false;
    const auto requested = size;
    while (size)
    {
        const auto got = ::write(fd_, data, size);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return false;
        data = static_cast<const char *>(data) + got;
        size -= got;
    }
    diagnostics::record("disk", "write offset=%zu bytes=%zu", offset, requested);
    return true;
}

bool VerifiedFile::payload_location(bool &ram, long long &bytes) const noexcept
{
    if (buffer_)
    {
        ram = true;
        bytes = static_cast<long long>(mapped_);
        return true;
    }
    if (fd_ < 0) return false;
    struct stat info{};
    if (::fstat(fd_, &info) != 0) return false;
    ram = false;
    bytes = static_cast<long long>(info.st_size);
    return true;
}

bool VerifiedFile::read_bytes(std::size_t offset, void *data, std::size_t size) const noexcept
{
    if (buffer_)
    {
        std::memcpy(data, buffer_ + offset, size);
        return true;
    }
    if (::lseek(fd_, static_cast<off_t>(offset), SEEK_SET) < 0) return false;
    const auto requested = size;
    while (size)
    {
        const auto got = ::read(fd_, data, size);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return false;
        data = static_cast<char *>(data) + got;
        size -= got;
    }
    diagnostics::record("disk", "read offset=%zu bytes=%zu", offset, requested);
    return true;
}

bool VerifiedFile::open_cache(std::uint64_t total, std::uint32_t piece_size, CacheStorage storage,
                              CacheOptions options) noexcept
{
    if (state_ != State::idle || !total || !piece_size || piece_size > 16 * 1024 * 1024 ||
        (total - 1) / piece_size >= UINT32_MAX)
        return false;
    constexpr unsigned mib = 1024 * 1024;
    const auto budget = std::min(options.size_mib, cache_limit_mib(storage)) * mib;
    const auto slots = budget ? std::min(budget / piece_size, slot_count) :
        // Auto keeps a byte budget rather than limiting small pieces to eight slots.
        // Preserve the two-piece floor (at most 32 MiB for 16 MiB pieces).
        storage == CacheStorage::ram ? std::clamp<unsigned>((16 * mib) / piece_size, 2, slot_count) : 8;
    if (!slots) return false;
    const auto capacity = std::min<std::uint64_t>(total, std::uint64_t(slots) * piece_size);
    if (storage != CacheStorage::ram && options.free_space_percent)
    {
        // Charge the entire rolling window before creating its backing file.
        const auto percent = options.free_space_percent;
        if (percent > 95) return false;
        const auto free = options.available_bytes;
        const auto limit = (free / 100) * percent + (free % 100) * percent / 100;
        if (capacity > limit) return false;
    }
    if (!allocate(static_cast<std::size_t>(capacity), storage)) return false;
    slots_active_ = static_cast<unsigned>((capacity + piece_size - 1) / piece_size);
    rolling_slots_ = slots_active_;
    // A media demuxer may inspect an index near EOF before it resumes the
    // main stream. Keep a small independent tail window so reading that
    // index doesn't evict the head via the rolling ring's modulo mapping.
    // No extra memory, no effect on explicit budgets/disk or whole-file cache,
    // and no startup wait for the tail. Reserve at most 1/8 of Auto's slots.
    const auto pieces = (total - 1) / piece_size + 1;
    if (storage == CacheStorage::ram && !options.size_mib && options.preload_percent < 0 &&
        slots_active_ >= 8 && pieces > slots_active_)
    {
        tail_slots_ = std::min(slots_active_ / 8, (2 * mib + piece_size - 1) / piece_size);
        rolling_slots_ -= tail_slots_;
        tail_start_ = static_cast<std::uint32_t>(pieces - tail_slots_);
    }
    const auto read_percent = std::clamp(options.read_ahead_percent, 5u, 100u);
    read_ahead_slots_ = (rolling_slots_ * read_percent + 99) / 100;
    preload_slots_ = options.preload_percent < 0 ? std::min(slots_active_, 2u) :
        std::max(1u, (slots_active_ * static_cast<unsigned>(std::min(options.preload_percent, 100)) + 99) / 100);
#if defined(__PROSPERO__)
    diagnostics::record("cache", "capacity=%llu piece=%u slots=%u ahead=%u preload=%u tail=%u",
                        static_cast<unsigned long long>(capacity), piece_size, slots_active_,
                        read_ahead_slots_, preload_slots_, tail_slots_);
#endif
    total_ = total;
    piece_size_ = piece_size;
    state_.store(State::downloading, std::memory_order_release);
    return true;
}

bool probe_cache_budget() noexcept
{
    constexpr std::uint32_t piece_size = 8388608;
    constexpr std::uint64_t total = 19100857385ULL;
    VerifiedFile file;
    unsigned char *piece = nullptr;
    const auto fail = [&]() noexcept {
        std::free(piece);
        piece = nullptr;
        return false;
    };
    if (!file.open_cache(total, piece_size, CacheStorage::ram, CacheOptions{32, 50, 75}))
        return false;
    piece = static_cast<unsigned char *>(std::malloc(piece_size));
    if (!piece) return false;
    std::memset(piece, 0x69, piece_size);
    constexpr unsigned char ebml[] = {0x1a, 0x45, 0xdf, 0xa3};
    std::memcpy(piece, ebml, sizeof ebml);
    std::uint32_t index = 0;
    for (unsigned first = 0; first < 3; ++first)
    {
        if (!file.claim_piece(nullptr, 0, index) || index != first) return fail();
        if (!file.publish_piece(index, piece, piece_size)) return fail();
        const int can_start = file.can_start_mkv() ? 1 : 0;
        if (can_start != (first == 2)) return fail();
#if defined(__PROSPERO__)
        diagnostics::record("cache", "budget startup piece=%u can_start=%d", first, can_start);
#endif
    }
    if (file.claim_piece(nullptr, 0, index)) return fail();
#if defined(__PROSPERO__)
    diagnostics::record("cache", "budget startup extra=0");
#endif
    unsigned char bytes[8]{};
    std::size_t count = 0;
    if (file.read(2ULL * piece_size, bytes, sizeof bytes, count) != VerifiedFile::ReadResult::data)
        return fail();
    if (!file.claim_piece(nullptr, 0, index) || index != 3) return fail();
#if defined(__PROSPERO__)
    diagnostics::record("cache", "budget playback claim=3");
#endif
    if (!file.publish_piece(3, piece, piece_size)) return fail();
    if (file.claim_piece(nullptr, 0, index)) return fail();
#if defined(__PROSPERO__)
    diagnostics::record("cache", "budget playback extra=0");
#endif
    if (file.read(3ULL * piece_size, bytes, sizeof bytes, count) != VerifiedFile::ReadResult::data)
        return fail();
    if (!file.claim_piece(nullptr, 0, index) || index != 4) return fail();
#if defined(__PROSPERO__)
    diagnostics::record("cache", "budget forward claim=4");
#endif
    if (!file.publish_piece(4, piece, piece_size)) return fail();
    if (file.read(piece_size, bytes, sizeof bytes, count) != VerifiedFile::ReadResult::data ||
        count != sizeof bytes ||
        std::memcmp(bytes, "\x1a\x45\xdf\xa3\x69\x69\x69\x69", sizeof bytes) != 0)
        return fail();
    if (file.read(0, bytes, sizeof bytes, count) != VerifiedFile::ReadResult::waiting || count != 0)
        return fail();
#if defined(__PROSPERO__)
    diagnostics::record("cache", "budget retained=1 evicted=1");
#endif
    std::free(piece);
    piece = nullptr;
    file.reset();
    return true;
}

bool probe_seek_priority() noexcept
{
    VerifiedFile file;
    constexpr unsigned size = 262144;
    constexpr unsigned offset = 8 * size + 37;
    std::uint32_t first = 0, second = 0, third = 0;
    if (!file.open_cache(2640741, size, CacheStorage::ram, {2}) ||
        !file.claim_piece(nullptr, 0, first) || first != 0) return false;
    auto *start = file.piece_buffer(first);
    if (!start) return false;
    std::memset(start, 0, size);
    if (!file.publish_piece(first, start, size)) return false;

    // All pieces remain available. Demand must displace the old window and
    // come before both later pieces even while the target is still in flight.
    unsigned char byte = 0;
    std::size_t count = 1;
    const bool waiting = file.read(offset, &byte, 1, count) == VerifiedFile::ReadResult::waiting && !count;
    const bool claimed = file.claim_piece(nullptr, 0, first) &&
                         file.claim_piece(nullptr, 0, second) &&
                         file.claim_piece(nullptr, 0, third);
#if defined(__PROSPERO__)
    diagnostics::record("cache", "seek offset=%u waiting=%d claimed=%d order=%u,%u,%u",
                        offset, int(waiting), int(claimed), first, second, third);
#endif
    return waiting && claimed && first == 8 && second == 9 && third == 10;
}

ClearCacheResult clear_inactive_cache(VerifiedFile &file, bool transfer_active, bool player_active) noexcept
{
    if (transfer_active || player_active) return ClearCacheResult::busy;
    bool ram = false;
    long long size = 0;
    if (!file.payload_location(ram, size)) return ClearCacheResult::empty;
    file.reset();
    return ClearCacheResult::cleared;
}

bool probe_clear_cache() noexcept
{
    // Never truncate or remove an existing file, even after an interrupted probe.
    constexpr auto path = MOVIAN_DOWNLOAD0 "/movian-clear-test.keep";
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return false;
    constexpr char marker[] = "unrelated";
    const bool written = ::write(fd, marker, sizeof marker) == sizeof marker;
    const bool closed = ::close(fd) == 0;

    VerifiedFile file;
    constexpr unsigned char piece[] = {1, 2, 3, 4};
    unsigned char bytes[sizeof piece]{};
    std::uint32_t index = 0;
    std::size_t count = 0;
    bool ram = true;
    long long size = 0;
    const auto open = [&] { return file.open_cache(2 * sizeof piece, sizeof piece, CacheStorage::internal); };
    const bool populated = written && closed && open() &&
        file.claim_piece(nullptr, 0, index) && index == 0 &&
        file.publish_piece(index, piece, sizeof piece) &&
        file.payload_location(ram, size) && !ram && size == sizeof piece &&
        file.read(0, bytes, sizeof bytes, count) == VerifiedFile::ReadResult::data &&
        count == sizeof piece && !std::memcmp(bytes, piece, count);
    const bool guarded = clear_inactive_cache(file, true, false) == ClearCacheResult::busy &&
        clear_inactive_cache(file, false, true) == ClearCacheResult::busy &&
        file.read(0, bytes, sizeof bytes, count) == VerifiedFile::ReadResult::data &&
        count == sizeof piece && !std::memcmp(bytes, piece, count);
    const bool cleared = clear_inactive_cache(file, false, false) == ClearCacheResult::cleared;
    const bool released = cleared && clear_inactive_cache(file, false, false) == ClearCacheResult::empty &&
        !file.uses_cache() && !file.payload_location(ram, size);
    const bool empty = open() && file.payload_location(ram, size) && !ram && size == 0 &&
        file.read(0, bytes, sizeof bytes, count) == VerifiedFile::ReadResult::waiting && count == 0;
    file.reset();

    char check[sizeof marker + 1]{};
    const int reader = ::open(path, O_RDONLY);
    const bool preserved = reader >= 0 && ::read(reader, check, sizeof check) == sizeof marker &&
        !std::memcmp(check, marker, sizeof marker);
    if (reader >= 0) ::close(reader);
    const bool cleaned = ::unlink(path) == 0;
#if defined(__PROSPERO__)
    diagnostics::record("cache", "clear populated=%d released=%d reopened_empty=%d unrelated_intact=%d cleanup=%d",
                        populated, released, empty, preserved, cleaned);
#endif
    return populated && guarded && released && empty && preserved && cleaned;
}

bool probe_budgets() noexcept
{
    constexpr std::uint32_t piece_size = 8388608;
    constexpr std::uint64_t total = 19100857385ULL;
    constexpr long long mib = 1024 * 1024;
    auto *piece = static_cast<unsigned char *>(std::malloc(piece_size));
    if (!piece) return false;
    std::memset(piece, 0x69, piece_size);
    bool ok = true;
    {
        // Per-torrent cache size: a 16 MiB window evicts its head instead of growing.
        VerifiedFile file;
        bool ram = false;
        long long mapped = 0;
        std::uint32_t index = 0;
        unsigned char head[8]{};
        std::size_t count = 0;
        const bool sized =
            file.open_cache(total, piece_size, CacheStorage::ram, CacheOptions{16}) &&
            file.claim_piece(nullptr, 0, index) && index == 0 &&
            file.publish_piece(0, piece, piece_size) &&
            file.claim_piece(nullptr, 0, index) && index == 1 &&
            file.publish_piece(1, piece, piece_size) &&
            file.read(piece_size, head, sizeof head, count) == VerifiedFile::ReadResult::data &&
            count == sizeof head &&
            file.claim_piece(nullptr, 0, index) && index == 2 &&
            file.publish_piece(2, piece, piece_size) &&
            file.payload_location(ram, mapped) && ram && mapped == 16 * mib &&
            file.read(0, head, sizeof head, count) == VerifiedFile::ReadResult::waiting &&
            file.read(piece_size, head, sizeof head, count) == VerifiedFile::ReadResult::data;
        ok = ok && sized;
#if defined(__PROSPERO__)
        diagnostics::record("budgets", "cache size config_mib=16 mapped=%lld eviction_and_retention=%d",
                            mapped, static_cast<int>(sized));
#endif
        file.reset();
    }
    {
        // Active-memory limit: a 128 MiB request clamps to the 64 MiB RAM cap.
        VerifiedFile file;
        bool ram = false;
        long long mapped = 0;
        const bool limited =
            file.open_cache(total, piece_size, CacheStorage::ram, CacheOptions{128}) &&
            file.payload_location(ram, mapped) && ram && mapped == 64 * mib;
        ok = ok && limited;
#if defined(__PROSPERO__)
        diagnostics::record("budgets", "memory limit config_mib=128 mapped=%lld cap_mib=64 within=%d",
                            mapped, static_cast<int>(limited));
#endif
        file.reset();
    }
    {
        // Same 16 MiB window against a controlled 32 MiB free-space snapshot.
        // At 49% it cannot fit. At 50% fill both slots and measure the actual file.
        VerifiedFile disk;
        bool ram = true;
        long long used = 0;
        std::uint32_t index = 0;
        CacheOptions options{16, 100, -1, 49, 32 * mib};
        const bool refused = !disk.open_cache(total, piece_size, CacheStorage::internal, options) &&
                             !disk.uses_cache() && !disk.payload_location(ram, used);
        options.free_space_percent = 50;
        const bool within = refused && disk.open_cache(total, piece_size, CacheStorage::internal, options) &&
            disk.claim_piece(nullptr, 0, index) && index == 0 &&
            disk.publish_piece(index, piece, piece_size) &&
            disk.claim_piece(nullptr, 0, index) && index == 1 &&
            disk.publish_piece(index, piece, piece_size) &&
            disk.payload_location(ram, used) && !ram && used == 16 * mib;
        ok = ok && within;
#if defined(__PROSPERO__)
        diagnostics::record("budgets", "fixture_free_mib=32 refused_49=%d allowed_pct=50 used=%lld within=%d",
                            static_cast<int>(refused), used, static_cast<int>(within));
#endif
    }
    std::free(piece);
    return ok;
}

bool VerifiedFile::uses_cache() const noexcept
{
    return state_.load(std::memory_order_acquire) != State::idle && piece_size_ != 0;
}

unsigned VerifiedFile::cache_slot(std::uint32_t piece) const noexcept
{
    if (tail_slots_ && piece >= tail_start_ && piece - tail_start_ < tail_slots_)
        return rolling_slots_ + piece - tail_start_;
    return piece % rolling_slots_;
}

bool VerifiedFile::waiting_piece(CacheWait &wait) const noexcept
{
    if (!uses_cache() || state_ != State::downloading) return false;
    pthread_mutex_lock(&lock_);
    wait.piece = requested_;
    wait.slot = cache_slot(requested_);
    const auto &slot = slots_[wait.slot];
    wait.reserved_for = slot.state == SlotState::requested ? slot.piece : UINT32_MAX;
    const bool waiting = reading_ && (slot.piece != wait.piece || slot.state != SlotState::verified);
    pthread_mutex_unlock(&lock_);
    return waiting;
}

bool VerifiedFile::claim_piece(const unsigned char *bitfield, std::size_t size,
                               std::uint32_t &piece) noexcept
{
    if (!uses_cache() || state_ != State::downloading) return false;
    pthread_mutex_lock(&lock_);
    bool claimed = false;
    const std::uint64_t end = (total_ - 1) / piece_size_ + 1;
    const auto wanted = reading_ ? read_ahead_slots_ : std::max(read_ahead_slots_, preload_slots_);
    const auto claim = [&](std::uint64_t next) noexcept {
        if (bitfield && (next / 8 >= size || !(bitfield[next / 8] & (0x80 >> (next % 8)))))
            return false;
        const auto candidate = static_cast<std::uint32_t>(next);
        auto &slot = slots_[cache_slot(candidate)];
        if (slot.state == SlotState::requested ||
            (slot.state == SlotState::verified && slot.piece == candidate))
            return false;
        piece = candidate;
        slot = {piece, SlotState::requested};
        return true;
    };
    for (unsigned i = 0; i < wanted && !claimed; ++i)
    {
        const std::uint64_t next = static_cast<std::uint64_t>(requested_) + i;
        if (next >= end) break;
        claimed = claim(next);
    }
    // A peer that has no useful forward piece can work on the bounded tail,
    // but do not compete with the head's startup threshold. A direct reader
    // demand for the tail still wins immediately in the loop above.
    if (!claimed && tail_slots_)
    {
        bool started = reading_;
        if (!started)
        {
            started = true;
            for (unsigned i = 0; i < preload_slots_; ++i)
                started = started && slots_[i].piece == i && slots_[i].state == SlotState::verified;
        }
        for (std::uint64_t next = tail_start_; started && next < end && !claimed; ++next)
            claimed = claim(next);
    }
    pthread_mutex_unlock(&lock_);
    return claimed;
}

unsigned char *VerifiedFile::piece_buffer(std::uint32_t piece) noexcept
{
    if (!buffer_ || !uses_cache()) return nullptr;
    pthread_mutex_lock(&lock_);
    const auto &slot = slots_[cache_slot(piece)];
    auto *result = slot.piece == piece && slot.state == SlotState::requested ?
        buffer_ + static_cast<std::size_t>(cache_slot(piece)) * piece_size_ : nullptr;
    pthread_mutex_unlock(&lock_);
    return result;
}

std::uint64_t VerifiedFile::cached_bytes() const noexcept
{
    std::uint64_t bytes = 0;
    pthread_mutex_lock(&lock_);
    for (unsigned i = 0; i < slots_active_; ++i)
        if (slots_[i].state == SlotState::verified)
            bytes += std::min<std::uint64_t>(piece_size_, total_ - std::uint64_t(slots_[i].piece) * piece_size_);
    pthread_mutex_unlock(&lock_);
    return bytes;
}

bool VerifiedFile::publish_piece(std::uint32_t piece, const void *data, std::size_t size) noexcept
{
    if (!uses_cache() || !data) return false;
    const auto offset = static_cast<std::uint64_t>(piece) * piece_size_;
    if (offset >= total_ || size != std::min<std::uint64_t>(piece_size_, total_ - offset))
        return false;
    pthread_mutex_lock(&lock_);
    auto &slot = slots_[cache_slot(piece)];
    bool ok = slot.piece == piece && slot.state == SlotState::requested;
    if (ok)
    {
        const auto slot_offset = static_cast<std::size_t>(cache_slot(piece)) * piece_size_;
        ok = write_bytes(slot_offset, data, size);
        slot.state = ok ? SlotState::verified : SlotState::empty;
    }
    pthread_mutex_unlock(&lock_);
    return ok;
}

void VerifiedFile::release_piece(std::uint32_t piece) noexcept
{
    pthread_mutex_lock(&lock_);
    auto &slot = slots_[cache_slot(piece)];
    if (slot.piece == piece && slot.state == SlotState::requested)
        slot.state = SlotState::empty;
    pthread_mutex_unlock(&lock_);
}

VerifiedFile::ReadResult VerifiedFile::read_cache(std::uint64_t offset, void *buffer,
                                                   std::size_t capacity, std::size_t &count) const noexcept
{
    if (offset == total_) return ReadResult::eof;
    pthread_mutex_lock(&lock_);
    reading_ = true;
    requested_ = static_cast<std::uint32_t>(offset / piece_size_);
    const auto limit = std::min<std::uint64_t>(capacity, total_ - offset);
    auto result = ReadResult::waiting;
    while (count < limit)
    {
        const auto pos = offset + count;
        const auto piece = static_cast<std::uint32_t>(pos / piece_size_);
        const auto within = pos % piece_size_;
        const auto &slot = slots_[cache_slot(piece)];
        if (slot.piece != piece || slot.state != SlotState::verified) break;
        const auto want = std::min<std::uint64_t>(limit - count, piece_size_ - within);
        const auto slot_offset = static_cast<std::size_t>(cache_slot(piece)) * piece_size_ + within;
        if (!read_bytes(slot_offset, static_cast<char *>(buffer) + count, static_cast<std::size_t>(want)))
        {
            result = ReadResult::failed;
            break;
        }
        count += static_cast<std::size_t>(want);
        result = ReadResult::data;
    }
    pthread_mutex_unlock(&lock_);
    return result;
}

bool VerifiedFile::can_start_mkv() const noexcept
{
    if (!uses_cache()) return false;
    unsigned char header[4]{};
    constexpr unsigned char ebml[] = {0x1a, 0x45, 0xdf, 0xa3};
    pthread_mutex_lock(&lock_);
    bool ready = total_ >= sizeof header;
    for (unsigned i = 0; ready && i < preload_slots_; ++i)
        ready = slots_[i].piece == i && slots_[i].state == SlotState::verified;
    ready = ready && read_bytes(0, header, sizeof header) && std::memcmp(header, ebml, sizeof ebml) == 0;
    pthread_mutex_unlock(&lock_);
    return ready;
}

bool VerifiedFile::open(std::uint64_t total, CacheStorage storage) noexcept
{
    if (state_ != State::idle || !total || total > 96 * 1024 * 1024)
        return false;
    if (!allocate(static_cast<std::size_t>(total), storage))
        return false;
    total_ = total;
    state_.store(State::downloading, std::memory_order_release);
    return true;
}

bool VerifiedFile::append_verified(const void *data, std::size_t size) noexcept
{
    const auto offset = verified_.load(std::memory_order_relaxed);
    if (state_ != State::downloading || piece_size_ || !data || size > total_ - offset)
        return false;
    if (fd_ >= 0) pthread_mutex_lock(&lock_);
    const bool written = write_bytes(static_cast<std::size_t>(offset), data, size);
    if (fd_ >= 0) pthread_mutex_unlock(&lock_);
    if (!written) return false;
    verified_.store(offset + size, std::memory_order_release);
    return true;
}

void VerifiedFile::finish(bool success) noexcept
{
    state_.store(success && verified_ == total_ ? State::complete : State::failed,
                 std::memory_order_release);
}

std::uint64_t VerifiedFile::size() const noexcept
{
    const auto state = state_.load(std::memory_order_acquire);
    return state == State::idle || (state == State::failed && !piece_size_) ? 0 : total_;
}

bool VerifiedFile::complete() const noexcept
{
    return state_.load(std::memory_order_acquire) == State::complete;
}

bool VerifiedFile::can_start_mp4() const noexcept
{
    const auto total = size();
    const auto prefix = verified_.load(std::memory_order_acquire);
    if (prefix < 512 * 1024 || prefix >= total)
        return false;
    bool index = false;
    for (std::uint64_t offset = 0; offset + 8 <= prefix;)
    {
        unsigned char box[8];
        std::size_t count;
        if (read(offset, box, sizeof box, count) != ReadResult::data || count != sizeof box)
            return false;
        std::uint32_t length = 0, type = 0;
        for (int i = 0; i < 4; ++i)
        {
            length = (length << 8) | box[i];
            type = (type << 8) | box[i + 4];
        }
        if (offset == 0 && type != 0x66747970) // ftyp
            return false;
        if (type == 0x6d646174) // mdat
            return index && length >= 8 && length <= total - offset;
        if (length < 8 || length > prefix - offset)
            return false;
        index |= type == 0x6d6f6f76; // moov
        offset += length;
    }
    return false;
}

VerifiedFile::ReadResult VerifiedFile::read(std::uint64_t offset, void *buffer,
                                           std::size_t capacity, std::size_t &count) const noexcept
{
    count = 0;
    const auto state = state_.load(std::memory_order_acquire);
    if (!buffer || !capacity)
        return ReadResult::failed;
    if (state == State::idle)
        return ReadResult::waiting;
    if (offset > total_)
        return ReadResult::failed;
    if (piece_size_)
    {
        const auto result = read_cache(offset, buffer, capacity, count);
        return state == State::failed && result == ReadResult::waiting ? ReadResult::failed : result;
    }
    if (state == State::failed)
        return ReadResult::failed;
    const auto verified = verified_.load(std::memory_order_acquire);
    if (offset >= verified)
        return state == State::complete ? ReadResult::eof : ReadResult::waiting;
    const auto available = verified - offset;
    const auto requested = capacity < available ? capacity : static_cast<std::size_t>(available);
    if (fd_ >= 0) pthread_mutex_lock(&lock_);
    const bool read = read_bytes(static_cast<std::size_t>(offset), buffer, requested);
    if (fd_ >= 0) pthread_mutex_unlock(&lock_);
    if (!read) return ReadResult::failed;
    count = requested;
    return ReadResult::data;
}
}
