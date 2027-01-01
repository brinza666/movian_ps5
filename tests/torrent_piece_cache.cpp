#include "torrent.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

int main()
{
    using Stream = movian::torrent::VerifiedFile;
    constexpr unsigned piece_size = 8 * 1024 * 1024;
    constexpr std::uint64_t logical_size = 19100857385ULL;
    Stream cache;
    assert(cache.open_cache(logical_size, piece_size));
    assert(cache.size() == logical_size);
    std::vector<unsigned char> piece(piece_size, 0x69);
    std::uint32_t index = 0, second = 0;
    assert(cache.claim_piece(nullptr, 0, index) && index == 0);
    assert(cache.claim_piece(nullptr, 0, second) && second == 1);
    auto *reserved = cache.piece_buffer(second);
    assert(reserved && !cache.piece_buffer(2));
    std::memcpy(reserved, piece.data(), piece.size());
    assert(cache.publish_piece(second, reserved, piece.size()));
    assert(!cache.can_start_mkv());
    assert(!cache.piece_buffer(second));
    unsigned char bytes[8]{};
    std::size_t count;
    assert(cache.read(0, bytes, sizeof bytes, count) == Stream::ReadResult::waiting);
    constexpr unsigned char ebml[] = {0x1a, 0x45, 0xdf, 0xa3};
    std::memcpy(piece.data(), ebml, sizeof ebml);
    assert(cache.publish_piece(index, piece.data(), piece.size()));
    assert(cache.can_start_mkv());
    assert(cache.read(piece_size - 4, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(count == sizeof bytes && bytes[0] == 0x69 && bytes[7] == 0x69);
    constexpr unsigned target = 2048;
    constexpr auto offset = static_cast<std::uint64_t>(target) * piece_size;
    assert(cache.read(offset, bytes, sizeof bytes, count) == Stream::ReadResult::waiting);
    unsigned char bitfield[300]{};
    bitfield[target / 8] = 0x80;
    assert(cache.claim_piece(bitfield, sizeof bitfield, index) && index == target);
    assert(!cache.claim_piece(bitfield, sizeof bitfield, second));
    cache.release_piece(index);
    assert(cache.claim_piece(bitfield, sizeof bitfield, index) && index == target);
    piece[0] = 0xab;
    assert(cache.publish_piece(index, piece.data(), piece.size()));
    assert(cache.read(offset, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(count == sizeof bytes && bytes[0] == 0xab);
    assert(cache.read(0, bytes, sizeof bytes, count) == Stream::ReadResult::waiting);
    assert(cache.read(logical_size, bytes, sizeof bytes, count) == Stream::ReadResult::eof);
    cache.finish(false);
    assert(cache.size() == logical_size);
    assert(cache.read(offset, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(count == sizeof bytes && bytes[0] == 0xab);
    assert(cache.read(0, bytes, sizeof bytes, count) == Stream::ReadResult::failed);
    cache.reset();
    assert(!cache.size() && !cache.uses_cache());
    assert(cache.open(8));
    assert(cache.append_verified("test", 4));
    assert(cache.read(4, bytes, sizeof bytes, count) == Stream::ReadResult::waiting);
    assert(!cache.append_verified("overflow", 8));
    assert(cache.append_verified("data", 4));
    cache.finish(true);
    assert(cache.complete());
    assert(cache.read(0, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(count == 8 && bytes[0] == 't' && bytes[7] == 'a');
    assert(cache.read(8, bytes, sizeof bytes, count) == Stream::ReadResult::eof);
    cache.reset();
    std::puts("RAM cache: 19.1 GB logical seek and eviction, contiguous completion and reset passed");

    using movian::torrent::CacheStorage;
    assert(!cache.open_cache(logical_size, piece_size, CacheStorage::usb));
    std::filesystem::create_directory("download0");
    std::filesystem::create_directory("usb1");
    for (const auto storage : {CacheStorage::internal, CacheStorage::usb})
    {
        assert(cache.open_cache(logical_size, piece_size, storage));
        assert(cache.read(offset, bytes, sizeof bytes, count) == Stream::ReadResult::waiting);
        assert(cache.claim_piece(bitfield, sizeof bitfield, index) && index == target);
        assert(!cache.piece_buffer(index));
        assert(cache.publish_piece(index, piece.data(), piece.size()));
        assert(cache.read(offset, bytes, sizeof bytes, count) == Stream::ReadResult::data);
        assert(count == sizeof bytes && bytes[0] == 0xab);
        cache.reset();
        assert(cache.open(8, storage));
        assert(cache.append_verified("test", 4) && cache.append_verified("data", 4));
        assert(cache.read(0, bytes, sizeof bytes, count) == Stream::ReadResult::data);
        assert(count == sizeof bytes && std::memcmp(bytes, "testdata", sizeof bytes) == 0);
        cache.reset();
    }
    assert(std::filesystem::is_empty("download0") && std::filesystem::is_empty("usb1"));
    std::puts("Storage cache: explicit internal and USB, unavailable USB and cleanup passed");

    // Auto should provide byte-based headroom for small torrent pieces
    // without delaying startup or growing the fixed slot metadata array.
    constexpr unsigned mib = 1024 * 1024;
    constexpr unsigned kib = 1024;
    constexpr unsigned sizes[] = {kib, 4 * kib, 64 * kib, 256 * kib, mib, 8 * mib, 16 * mib};
    constexpr unsigned capacities[] = {4, 16, 16, 16, 16, 16, 32};
    constexpr unsigned tails[] = {512, 512, 32, 8, 2, 0, 0};
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
    {
        const auto size = sizes[i];
        assert(cache.open_cache(100ULL * mib, size));
        bool ram = false;
        long long mapped = 0;
        assert(cache.payload_location(ram, mapped) && ram && mapped == capacities[i] * mib);
        auto *start = static_cast<unsigned char *>(nullptr);
        assert(cache.claim_piece(nullptr, 0, index) && index == 0);
        start = cache.piece_buffer(index);
        assert(start);
        std::memset(start, 0, size);
        std::memcpy(start, ebml, sizeof ebml);
        assert(cache.publish_piece(index, start, size) && !cache.can_start_mkv());
        assert(cache.claim_piece(nullptr, 0, index) && index == 1);
        start = cache.piece_buffer(index);
        assert(start);
        std::memset(start, 0, size);
        assert(cache.publish_piece(index, start, size) && cache.can_start_mkv());
        const unsigned total_slots = capacities[i] * mib / size;
        const unsigned rolling = total_slots - tails[i];
        const unsigned end = (100 * mib + size - 1) / size;
        unsigned slots = 2;
        while (cache.claim_piece(nullptr, 0, index))
        {
            assert(index == (slots < rolling ? slots : end - tails[i] + slots - rolling));
            ++slots;
        }
        assert(slots == total_slots && slots <= 4096);
        cache.reset();
    }
    // Disk Auto remains an eight-piece window; explicit cache budgets unchanged.
    for (const auto storage : {CacheStorage::internal, CacheStorage::usb})
    {
        assert(cache.open_cache(100ULL * mib, 256 * kib, storage));
        for (unsigned i = 0; i < 8; ++i)
            assert(cache.claim_piece(nullptr, 0, index) && index == i);
        assert(!cache.claim_piece(nullptr, 0, index));
        cache.reset();
    }
    assert(std::filesystem::is_empty("download0") && std::filesystem::is_empty("usb1"));
    std::puts("Auto cache: byte-based RAM window, fixed slot cap, two-piece preload and unchanged disk defaults passed");

    // Independent tail reservoir (2 MiB of a 16 MiB Auto RAM window).
    // First two pieces still determine readiness; a tail-only peer does not
    // start speculative work before them. The file's final piece can be
    // requested immediately and must not overwrite useful head data.
    constexpr unsigned span = 256 * kib;
    constexpr unsigned pieces = 400;
    constexpr unsigned head_slots = 56;
    constexpr unsigned tail_start = 392;
    assert(cache.open_cache(pieces * std::uint64_t(span), span));
    unsigned char tail_only[pieces / 8]{};
    tail_only[tail_start / 8] = 0xff;
    assert(!cache.claim_piece(tail_only, sizeof tail_only, index));
    std::vector<unsigned char> data(span, 0x69);
    std::memcpy(data.data(), ebml, sizeof ebml);
    assert(cache.claim_piece(nullptr, 0, index) && index == 0);
    assert(cache.publish_piece(index, data.data(), data.size()) && !cache.can_start_mkv());
    assert(!cache.claim_piece(tail_only, sizeof tail_only, index));
    std::memset(data.data(), 0x29, data.size());
    assert(cache.claim_piece(nullptr, 0, index) && index == 1);
    assert(cache.publish_piece(index, data.data(), data.size()) && cache.can_start_mkv());
    assert(cache.claim_piece(tail_only, sizeof tail_only, index) && index == tail_start);
    auto *tail_buffer = cache.piece_buffer(index);
    assert(tail_buffer);
    std::memset(tail_buffer, 0xaa, span);
    assert(cache.publish_piece(index, tail_buffer, span));
    for (unsigned i = 2; i < head_slots; ++i)
    {
        assert(cache.claim_piece(nullptr, 0, index) && index == i);
        assert(cache.publish_piece(index, data.data(), data.size()));
    }
    const auto tail_offset = std::uint64_t(pieces - 1) * span;
    assert(cache.read(tail_offset, bytes, 1, count) == Stream::ReadResult::waiting);
    assert(cache.claim_piece(nullptr, 0, index) && index == pieces - 1);
    std::memset(data.data(), 0xbb, data.size());
    assert(cache.publish_piece(index, data.data(), data.size()));
    assert(cache.read(tail_offset, bytes, 1, count) == Stream::ReadResult::data && bytes[0] == 0xbb);
    // The same EOF read previously evicted head piece 15 (399 % 64).
    assert(cache.read(15ULL * span, bytes, 1, count) == Stream::ReadResult::data && bytes[0] == 0x29);
    assert(cache.read(0, bytes, 4, count) == Stream::ReadResult::data &&
           std::memcmp(bytes, ebml, sizeof ebml) == 0);
    // Normal rolling eviction leaves the independent tail intact.
    assert(cache.read(head_slots * std::uint64_t(span), bytes, 1, count) == Stream::ReadResult::waiting);
    assert(cache.claim_piece(nullptr, 0, index) && index == head_slots);
    assert(cache.publish_piece(index, data.data(), data.size()));
    assert(cache.read(0, bytes, 1, count) == Stream::ReadResult::waiting);
    assert(cache.read(tail_offset, bytes, 1, count) == Stream::ReadResult::data && bytes[0] == 0xbb);
    assert(cache.read(tail_start * std::uint64_t(span), bytes, 1, count) == Stream::ReadResult::data &&
           bytes[0] == 0xaa);
    assert(cache.cached_bytes() == std::uint64_t(head_slots + 2) * span);
    bool ram = false;
    long long mapped = 0;
    assert(cache.payload_location(ram, mapped) && ram && mapped == 16 * mib);
    cache.reset();
    // Whole-file Auto path must remain contiguous instead of reserving tail.
    assert(cache.open_cache(10ULL * span, span));
    for (unsigned i = 0; i < 10; ++i)
        assert(cache.claim_piece(nullptr, 0, index) && index == i);
    assert(!cache.claim_piece(nullptr, 0, index));
    cache.reset();
    std::puts("Auto tail: gated startup, idle-peer tail preload, exact seek priority and head/tail retention passed");

    std::memcpy(piece.data(), ebml, sizeof ebml);
    assert(!cache.open_cache(logical_size, 2 * piece_size, CacheStorage::ram, {8, 100, 0}));
    assert(cache.open_cache(logical_size, piece_size, CacheStorage::ram, {32, 50, 75}));
    for (unsigned first = 0; first < 3; ++first)
    {
        assert(cache.claim_piece(nullptr, 0, index) && index == first);
        assert(cache.publish_piece(index, piece.data(), piece.size()));
        assert(cache.can_start_mkv() == (first == 2));
    }
    assert(!cache.claim_piece(nullptr, 0, index));
    assert(cache.read(2ULL * piece_size, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(cache.claim_piece(nullptr, 0, index) && index == 3);
    assert(cache.publish_piece(index, piece.data(), piece.size()));
    assert(!cache.claim_piece(nullptr, 0, index));
    assert(cache.read(3ULL * piece_size, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    assert(cache.claim_piece(nullptr, 0, index) && index == 4);
    assert(cache.publish_piece(index, piece.data(), piece.size()));
    assert(cache.read(piece_size, bytes, sizeof bytes, count) == Stream::ReadResult::data);
    cache.reset();
    assert(cache.open_cache(logical_size, piece_size, CacheStorage::ram, {8, 5, 0}));
    assert(cache.claim_piece(nullptr, 0, index) && index == 0);
    assert(cache.publish_piece(index, piece.data(), piece.size()));
    assert(cache.can_start_mkv() && !cache.claim_piece(nullptr, 0, index));
    std::puts("Custom cache: configured budget, startup preload, read-ahead range and retained history passed");
    assert(movian::torrent::probe_cache_budget());
    assert(movian::torrent::probe_seek_priority());
    std::puts("Uncached seek claimed piece 8 before read-ahead pieces 9 and 10");
    assert(movian::torrent::probe_clear_cache());
    assert(std::filesystem::is_empty("download0"));
    std::puts("Clear cache: payload released, reopened empty and unrelated file preserved");
    assert(movian::torrent::probe_budgets());
    assert(std::filesystem::is_empty("download0"));
    Stream unknown;
    assert(!unknown.open_cache(logical_size, piece_size, movian::torrent::CacheStorage::internal,
                               {16, 100, -1, 50, 0}));
    std::puts("Budgets: cache size, active-memory limit and free-space percentage passed");
}
