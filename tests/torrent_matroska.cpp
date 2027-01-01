#include "avdec.cpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
using namespace movian::avdec;
using namespace std::chrono_literals;
using Cache = movian::torrent::VerifiedFile;
constexpr unsigned span = 512 * 1024;

void publish(Cache &cache, const std::vector<char> &media, std::uint32_t piece)
{
    const auto offset = std::size_t(piece) * span;
    assert(cache.publish_piece(piece, media.data() + offset,
                               std::min(media.size() - offset, std::size_t(span))));
}

void open_input(Cache &cache, const std::vector<char> &media)
{
    assert(cache.open_cache(media.size(), span, movian::torrent::CacheStorage::ram, {4})); // Eight 512 KiB slots.
    std::uint32_t index;
    assert(cache.claim_piece(nullptr, 0, index) && index == 0);
    publish(cache, media, index);
    assert(!cache.can_start_mkv());
    assert(cache.claim_piece(nullptr, 0, index) && index == 1);
    publish(cache, media, index);
    assert(cache.can_start_mkv());
    auto *buffer = static_cast<std::uint8_t *>(av_malloc(32768));
    g_torrent_offset = 0;
    g_torrent_seek_ms = -1;
    g_torrent_input = &cache;
    g_torrent_io = avio_alloc_context(buffer, 32768, 0, nullptr, torrent_read, nullptr, torrent_seek);
    g_fmt = avformat_alloc_context();
    g_fmt->pb = g_torrent_io;
    g_fmt->flags |= AVFMT_FLAG_CUSTOM_IO;
    assert(avformat_open_input(&g_fmt, "fixture.mkv", av_find_input_format("matroska"), nullptr) == 0);
    assert(g_fmt->nb_streams >= 1);
    g_pkt = av_packet_alloc();
    g_ended = g_torrent_error = false;
    g_run = true;
}

void close_input()
{
    assert(!g_torrent_seek_packet && !g_torrent_seek_deadline);
    av_packet_free(&g_pkt);
    avformat_close_input(&g_fmt);
    av_freep(&g_torrent_io->buffer);
    avio_context_free(&g_torrent_io);
    g_torrent_input = nullptr;
    g_run = false;
}

void test_sequential(const char *path, const std::vector<char> &media)
{
    Cache cache;
    open_input(cache, media);
    auto *reference = static_cast<AVFormatContext *>(nullptr);
    assert(avformat_open_input(&reference, path, av_find_input_format("matroska"), nullptr) == 0);
    auto *expected = av_packet_alloc();
    std::atomic<bool> publishing{false};
    std::thread writer([&] {
        for (int i = 0; i < 300 && !g_peer_buffering; ++i)
            std::this_thread::sleep_for(5ms);
        assert(g_peer_buffering);
        publishing = true;
        std::uint32_t n;
        while (cache.claim_piece(nullptr, 0, n))
            publish(cache, media, n);
    });
    int early = 0, packets = 0, rc;
    while (true)
    {
        pthread_mutex_lock(&g_lock);
        rc = read_packet();
        pthread_mutex_unlock(&g_lock);
        if (rc < 0) break;
        assert(av_read_frame(reference, expected) == 0 && g_pkt->size == expected->size);
        assert(g_pkt->stream_index == expected->stream_index);
        assert(!std::memcmp(g_pkt->data, expected->data, g_pkt->size));
        early += !publishing;
        ++packets;
        av_packet_unref(g_pkt);
        av_packet_unref(expected);
    }
    writer.join();
    assert(early > 0 && rc == AVERROR_EOF && av_read_frame(reference, expected) == AVERROR_EOF);
    assert(av_seek_frame(g_fmt, -1, 2000000, AVSEEK_FLAG_BACKWARD) >= 0);
    assert(av_seek_frame(reference, -1, 2000000, AVSEEK_FLAG_BACKWARD) >= 0);
    assert(av_read_frame(g_fmt, g_pkt) == 0 && av_read_frame(reference, expected) == 0);
    assert(g_pkt->pts == expected->pts && g_pkt->size == expected->size);
    std::printf("Matroska opened with two verified pieces, played %d early packets, matched %d through EOF and sought correctly\n", early, packets);
    av_packet_free(&expected);
    avformat_close_input(&reference);
    close_input();
}

// Use a 120-second H.264 + PCM MKV with a Cues element at EOF, larger than
// the eight-piece RAM window. Supply the tail only after AVIO requests it.
void test_rolling_seek(const char *path, const std::vector<char> &media, bool cancel)
{
    assert(media.size() > 8 * span);
    Cache cache;
    open_input(cache, media);
    // Prime the demuxer's index as playback would before R2.
    while (true)
    {
        pthread_mutex_lock(&g_lock);
        const int rc = read_packet();
        pthread_mutex_unlock(&g_lock);
        assert(rc == 0);
        const auto *stream = g_fmt->streams[g_pkt->stream_index];
        const bool keyframe = stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
                              (g_pkt->flags & AV_PKT_FLAG_KEY);
        av_packet_unref(g_pkt);
        if (keyframe)
            break;
    }

    std::atomic<bool> done{false};
    std::uint32_t first_demand = 0;
    std::thread writer([&] {
        for (int i = 0; i < 300 && !g_peer_buffering; ++i)
            std::this_thread::sleep_for(5ms);
        assert(g_peer_buffering);
        assert(cache.claim_piece(nullptr, 0, first_demand));
        assert(first_demand == (media.size() - 1) / span);
        std::this_thread::sleep_for(350ms);
        assert(g_peer_buffering);
        if (cancel)
        {
            g_run = false;
            return;
        }
        publish(cache, media, first_demand);
        while (!done)
        {
            std::uint32_t piece;
            if (cache.claim_piece(nullptr, 0, piece))
                publish(cache, media, piece);
            else
                std::this_thread::sleep_for(5ms);
        }
    });

    constexpr auto target = 95 * AV_TIME_BASE;
    pthread_mutex_lock(&g_lock);
    const int result = seek_input(target);
    pthread_mutex_unlock(&g_lock);
    if (cancel)
    {
        assert(result == AVERROR_EXIT && !g_peer_buffering);
    }
    else
    {
        assert(result == 0 && g_run);
        AVFormatContext *reference = nullptr;
        assert(avformat_open_input(&reference, path, av_find_input_format("matroska"), nullptr) == 0);
        assert(av_seek_frame(reference, -1, target, AVSEEK_FLAG_BACKWARD) == 0);
        auto *expected = av_packet_alloc();
        int audio_packets = 0;
        std::int64_t first_video_us = -1, last_video_us = -1;
        for (int i = 0; i < 120; ++i)
        {
            pthread_mutex_lock(&g_lock);
            const int rc = read_packet();
            pthread_mutex_unlock(&g_lock);
            assert(rc == 0 && av_read_frame(reference, expected) == 0);
            assert(g_pkt->stream_index == expected->stream_index && g_pkt->pts == expected->pts);
            assert(g_pkt->size == expected->size && !std::memcmp(g_pkt->data, expected->data, g_pkt->size));
            const auto *stream = g_fmt->streams[g_pkt->stream_index];
            if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO)
            {
                last_video_us = av_rescale_q(g_pkt->pts, stream->time_base, AV_TIME_BASE_Q);
                if (first_video_us < 0)
                    first_video_us = last_video_us;
            }
            else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
                ++audio_packets;
            av_packet_unref(g_pkt);
            av_packet_unref(expected);
        }
        assert(first_video_us >= target - 3 * AV_TIME_BASE && first_video_us <= target);
        assert(last_video_us > target && audio_packets > 0);
        std::printf("Rolling seek matched 120 packets including %d audio packets, video %.3f to %.3f s\n",
                    audio_packets, first_video_us / 1e6, last_video_us / 1e6);
        av_packet_free(&expected);
        avformat_close_input(&reference);
    }
    done = true;
    writer.join();
    std::printf("Rolling seek %s after waiting for tail piece %u\n", cancel ? "cancelled" : "completed", first_demand);
    close_input();
}

void test_evicted_seek(const char *path, const std::vector<char> &media, bool withhold)
{
    Cache cache;
    open_input(cache, media);

    // Piece 8 replaces piece 0 in the eight-slot RAM window. Move AVIO past
    // the evicted piece too, so it has to request that piece again from cache.
    char byte = 0;
    std::size_t count = 0;
    std::uint32_t piece = 0;
    constexpr auto later = 8 * span;
    assert(cache.read(later, &byte, 1, count) == Cache::ReadResult::waiting);
    assert(cache.claim_piece(nullptr, 0, piece) && piece == 8);
    publish(cache, media, piece);
    assert(cache.read(0, &byte, 1, count) == Cache::ReadResult::waiting);
    assert(avio_seek(g_torrent_io, later, SEEK_SET) == later);

    std::thread writer([&] {
        for (int i = 0; i < 400 && !g_peer_buffering; ++i)
            std::this_thread::sleep_for(5ms);
        assert(g_peer_buffering);
        std::uint32_t demand;
        assert(cache.claim_piece(nullptr, 0, demand) && demand == (media.size() - 1) / span);
        std::this_thread::sleep_for(700ms);
        publish(cache, media, demand);

        // The Cues or read-ahead work can still be active. A peer holding just
        // the evicted piece can claim it as soon as the seek demands it.
        const unsigned char early_only[] = {0x80};
        demand = 1;
        for (int i = 0; i < 400 && !cache.claim_piece(early_only, sizeof early_only, demand); ++i)
            std::this_thread::sleep_for(5ms);
        assert(demand == 0);
        if (!withhold)
            publish(cache, media, demand);
    });

    constexpr auto target = 2 * AV_TIME_BASE;
    constexpr auto budget_us = 1'000'000;
    pthread_mutex_lock(&g_lock);
    const auto started = monotonic_us();
    const int result = seek_input(target, budget_us);
    const auto elapsed_ms = (monotonic_us() - started) / 1000;
    pthread_mutex_unlock(&g_lock);
    writer.join();
    assert(!g_peer_buffering && !g_torrent_seek_deadline && g_run);
    if (withhold)
    {
        assert(result == AVERROR(ETIMEDOUT) && !g_torrent_seek_packet);
        assert(elapsed_ms >= 1000 && elapsed_ms < 1450);
        assert(end_state() == EndState::torrent_error);
        std::printf("Evicted piece timed out after %llu ms across Cues and media waits\n",
                    static_cast<unsigned long long>(elapsed_ms));
    }
    else
    {
        assert(result == 0 && g_torrent_seek_packet && end_state() == EndState::pending);
        AVFormatContext *reference = nullptr;
        auto *expected = av_packet_alloc();
        assert(avformat_open_input(&reference, path, av_find_input_format("matroska"), nullptr) == 0);
        assert(av_seek_frame(reference, -1, target, AVSEEK_FLAG_BACKWARD) == 0);
        for (int i = 0; i < 2; ++i)
        {
            pthread_mutex_lock(&g_lock);
            const int rc = read_packet();
            pthread_mutex_unlock(&g_lock);
            assert(rc == 0 && av_read_frame(reference, expected) == 0);
            assert(g_pkt->stream_index == expected->stream_index && g_pkt->pts == expected->pts);
            assert(g_pkt->size == expected->size && !std::memcmp(g_pkt->data, expected->data, g_pkt->size));
            av_packet_unref(g_pkt);
            av_packet_unref(expected);
        }
        av_packet_free(&expected);
        avformat_close_input(&reference);
        std::printf("Evicted piece re-requested and first two packets matched after %llu ms\n",
                    static_cast<unsigned long long>(elapsed_ms));
    }
    close_input();
}
}

int main(int argc, char **argv)
{
    assert(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--rolling-seek"));
    std::ifstream input(argv[1], std::ios::binary);
    const std::vector<char> media{std::istreambuf_iterator<char>(input), {}};
    assert(media.size() > 2 * span);
    if (argc == 2)
        test_sequential(argv[1], media);
    else
    {
        test_rolling_seek(argv[1], media, false);
        test_rolling_seek(argv[1], media, true);
        test_evicted_seek(argv[1], media, false);
        test_evicted_seek(argv[1], media, true);
    }
}
