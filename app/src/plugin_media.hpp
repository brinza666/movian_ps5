// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "plugin_http.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>

namespace movian::plugins
{
enum class MediaKind { invalid, http_file, https_file, http_hls, https_hls };
struct MediaSource { MediaKind kind=MediaKind::invalid; const char *url=nullptr; };
[[nodiscard]] MediaSource media_source(const char *uri) noexcept;

// One bounded, seekable native HTTP(S) byte-range input. No URL/headers
// persisted and no credential forwarding. Each cache fill validates status,
// exact Content-Range and total before exposing bytes to the decoder.
class RangeMedia
{
public:
    using Request=decltype(&http_request);
    static constexpr int cache_bytes=512*1024;
    explicit RangeMedia(Request request=http_request) noexcept : request_(request) {}
    bool open(const char *url) noexcept;
    int read(std::int64_t total,std::int64_t offset,unsigned char *out,int size) noexcept;
    void close() noexcept;
    [[nodiscard]] std::int64_t size() const noexcept { return total_; }
private:
    Request request_;
    char url_[1024]{};
    std::int64_t total_=0, start_=0;
    int cached_=0;
    std::unique_ptr<unsigned char[]> cache_;
};
}
