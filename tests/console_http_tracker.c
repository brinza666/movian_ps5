// SPDX-License-Identifier: GPL-3.0-or-later
// One loopback announce and one or two peers. No storage or external swarm.
// Build with cc for --descriptor, and with prospero-clang for the PS5.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static int listener(unsigned short port, int type)
{
    struct sockaddr_in addr = {0};
#ifdef __FreeBSD__
    addr.sin_len = sizeof addr;
#endif
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    int fd = socket(AF_INET, type, 0);
    int yes = 1;
    if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) ||
        bind(fd, (struct sockaddr *)&addr, sizeof addr) || (type == SOCK_STREAM && listen(fd, 1)))
        return -1;
    return fd;
}

static int client(int fd, int timeout_ms)
{
    struct pollfd p = {fd, POLLIN, 0};
    if (poll(&p, 1, timeout_ms) != 1) return -1;
    int conn = accept(fd, NULL, NULL);
    close(fd);
    struct timeval limit = {5, 0};
    if (conn < 0 || setsockopt(conn, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit) ||
        setsockopt(conn, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit))
        return -1;
    return conn;
}

static int expect(int fd, const void *data, size_t size)
{
    unsigned char buf[68];
    return size <= sizeof buf && recv(fd, buf, size, MSG_WAITALL) == (ssize_t)size &&
           !memcmp(buf, data, size);
}

static int handshake(int fd, const char *request, int odd)
{
    unsigned char hello[68];
    if (recv(fd, hello, sizeof hello, MSG_WAITALL) != (ssize_t)sizeof hello ||
        memcmp(hello, "\x13" "BitTorrent protocol", 20))
        return 6;
#ifdef MOVIAN_UDP
    if (memcmp(hello + 28, request + 16, 40)) return 7;
#else
    for (int i = 0; i < 40; ++i)
    {
        const char *encoded = request + (i < 20 ? strlen("GET /announce?info_hash=") :
                                                    strlen("GET /announce?info_hash=") + 60 + strlen("&peer_id="));
        char octet[4];
        snprintf(octet, sizeof octet, "%%%02X", (unsigned)hello[28 + i]);
        if (memcmp(octet, encoded + 3 * (i % 20), 3)) return 7;
    }
#endif
    memcpy(hello + 48, odd ? "-TEST00-000000000002" : "-TEST00-000000000001", 20);
    if (send(fd, hello, sizeof hello, 0) != (ssize_t)sizeof hello ||
        !expect(fd, "\0\0\0\1\2", 5))
        return 9;
    return 0;
}

#ifdef MOVIAN_SHARED
#include "shared.h"
#define CLIP_PATH "assets/hevc-test.mp4"
#elif defined(MOVIAN_MKV)
#include "seeded.h"
#ifndef MOVIAN_MKV_EOF
#define MOVIAN_CACHE_STALL 4
#endif
#define CLIP_PATH "seeded.mkv"
#else
#define CLIP_SIZE 2640741
#ifdef MOVIAN_PUBLIC
#define CLIP_HASH "%E6%77%2F%51%CF%52%EC%7F%7F%B9%60%F6%EE%58%E6%A1%68%42%51%9A"
#else
#define CLIP_HASH "%EF%26%4B%D0%6C%6A%73%5E%6F%6A%4E%11%2E%81%0A%B9%4B%B2%9C%B3"
#endif
#define CLIP_PATH "assets/hevc-test.mp4"
#endif
#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)

#ifdef MOVIAN_UPLOAD
static int close_clip(FILE *clip, int code)
{
    fclose(clip);
    return code;
}

// Serve piece zero, then accept four slow reads of that same piece.
static int upload_blocks(int fd, FILE *clip)
{
    unsigned char reply[13 + 16384];
    const unsigned span = 262144, block = 16384;
    for (unsigned pos = 0; pos < span; pos += block)
    {
        uint32_t fields[] = {htonl(pos / span), htonl(pos % span), htonl(block)};
        if (!expect(fd, "\0\0\0\x0d\6", 5) || !expect(fd, fields, sizeof fields))
            return close_clip(clip, 13);
        uint32_t length = htonl(9 + block);
        memcpy(reply, &length, 4);
        reply[4] = 7;
        memcpy(reply + 5, fields, 8);
        if (fread(reply + 13, 1, block, clip) != block)
            return close_clip(clip, 14);
        for (size_t sent = 0; sent < 13 + block; )
        {
            ssize_t count = send(fd, reply + sent, 13 + block - sent, 0);
            if (count <= 0) return close_clip(clip, 15);
            sent += (size_t)count;
        }
    }
    struct timeval limit = {15, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit))
        return close_clip(clip, 16);
    if (!expect(fd, "\0\0\0\3\5\x80\0", 7)) return close_clip(clip, 25);
    if (!expect(fd, "\0\0\0\1\1", 5)) return close_clip(clip, 26);
    if (send(fd, "\0\0\0\1\2", 5, 0) != 5) return close_clip(clip, 27);

    struct timeval start = {0}, end = {0};
    int timed = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        unsigned char request[17];
        uint32_t be = htonl(13);
        memcpy(request, &be, 4);
        request[4] = 6;
        be = htonl(0);
        memcpy(request + 5, &be, 4);
        be = htonl(i * block);
        memcpy(request + 9, &be, 4);
        be = htonl(block);
        memcpy(request + 13, &be, 4);
        size_t sent = 0;
        while (sent < sizeof request)
        {
            ssize_t count = send(fd, request + sent, sizeof request - sent, 0);
            if (count <= 0) return close_clip(clip, 28);
            sent += (size_t)count;
        }
        unsigned char header[13];
        if (recv(fd, header, sizeof header, MSG_WAITALL) != (ssize_t)sizeof header)
            return close_clip(clip, 32);
        uint32_t got_len, got_index, got_begin;
        memcpy(&got_len, header, 4);
        memcpy(&got_index, header + 5, 4);
        memcpy(&got_begin, header + 9, 4);
        if (ntohl(got_len) != 9u + block || header[4] != 7 ||
            ntohl(got_index) != 0 || ntohl(got_begin) != i * block)
            return close_clip(clip, 29);
        if (fseek(clip, (long)(i * block), SEEK_SET))
            return close_clip(clip, 30);
        for (unsigned chunk = 0; chunk < 8; ++chunk)
        {
            unsigned char payload[2048];
            if (recv(fd, payload, sizeof payload, MSG_WAITALL) != (ssize_t)sizeof payload)
                return close_clip(clip, 32);
            if (!timed)
            {
                gettimeofday(&start, NULL);
                timed = 1;
            }
            if (i == 3 && chunk == 7)
                gettimeofday(&end, NULL);
            unsigned char file_bytes[2048];
            if (fread(file_bytes, 1, sizeof file_bytes, clip) != sizeof file_bytes)
                return close_clip(clip, 30);
            for (unsigned b = 0; b < sizeof payload; ++b)
                if (payload[b] != file_bytes[b])
                    return close_clip(clip, 30);
            if (!(i == 3 && chunk == 7))
                usleep(100000);
        }
    }
    long elapsed_ms = (end.tv_sec - start.tv_sec) * 1000L +
                      (end.tv_usec - start.tv_usec) / 1000L;
    fclose(clip);
    return elapsed_ms >= 2400 && elapsed_ms <= 8000 ? 0 : 31;
}
#endif

// 1 = matched, 0 = peer closed before any byte, -1 = mismatch or a short read.
static int match_or_close(int fd, const void *data, size_t size)
{
    unsigned char buf[68];
    if (size > sizeof buf) return -1;
    size_t got = 0;
    while (got < size)
    {
        ssize_t n = recv(fd, buf + got, size - got, 0);
        if (n == 0) return got == 0 ? 0 : -1;
        if (n < 0) return -1;
        got += (size_t)n;
    }
    return memcmp(buf, data, size) == 0 ? 1 : -1;
}

// Serve the packaged clip or its temporary Matroska remux.
// Reply to the native sequential single-file reader's exact block requests.
static int seed_clip(int fd)
{
#ifdef __FreeBSD__
    const char *path = "/data/homebrew/PPSA99456/" CLIP_PATH;
#elif defined(MOVIAN_MKV)
    const char *path = "build/" CLIP_PATH;
#else
    const char *path = "app/" CLIP_PATH;
#endif
    FILE *clip = fopen(path, "rb");
    if (!clip) return 11;
    const unsigned size = CLIP_SIZE, span = 262144, block = 16384;
    // Eleven available pieces, then unchoke.
    if (send(fd, "\0\0\0\3\5\xff\xe0\0\0\0\1\1", 12, 0) != 12) return 12;
#ifdef MOVIAN_UPLOAD
    return upload_blocks(fd, clip);
#endif
    unsigned char reply[13 + 16384];
#if defined(MOVIAN_WINDOW) || defined(MOVIAN_BLOCK_TIMEOUT)
    // Isolated policy S sets eight requests. Piece zero has sixteen blocks.
    for (unsigned i = 0; i < 8; ++i)
    {
        uint32_t fields[] = {0, htonl(i * block), htonl(block)};
        if (!expect(fd, "\0\0\0\x0d\6", 5) || !expect(fd, fields, sizeof fields)) return 18;
    }
    struct pollfd pending = {fd, POLLIN, 0};
#ifdef MOVIAN_BLOCK_TIMEOUT
    // Policy S allows nine seconds without progress. Require a clean EOF
    // between 8.5 and 10 seconds after the last request, with no retries.
    fclose(clip);
    if (poll(&pending, 1, 8500) != 0) return 22;
    if (poll(&pending, 1, 1500) != 1) return 23;
    return recv(fd, reply, 1, 0) == 0 ? 0 : 24;
#else
    if (poll(&pending, 1, 500) != 0) return 19;
#endif
#endif
#ifdef MOVIAN_CACHE_SEEK
    static const unsigned order[] = {0, 1, 8, 0};
    for (unsigned sent_bytes = 0; sent_bytes < 4 * span; sent_bytes += block)
    {
        const unsigned pos = order[sent_bytes / span] * span + sent_bytes % span;
        if (pos % span == 0 && fseek(clip, pos, SEEK_SET)) return 14;
#else
    for (unsigned pos = 0; pos < size; pos += block)
    {
#endif
        const unsigned n = size - pos < block ? size - pos : block;
        uint32_t fields[] = {htonl(pos / span), htonl(pos % span), htonl(n)};
#ifdef MOVIAN_WINDOW
        if (pos == span) break;
#else
        {
            const int head = match_or_close(fd, "\0\0\0\x0d\6", 5);
            const int body = head == 1 ? match_or_close(fd, fields, sizeof fields) : head;
#if !defined(MOVIAN_CORRUPT_FIRST_PIECE)
            // A one-piece cache probe closes after piece zero. A full read does not.
            if (head == 0 && pos >= span) return 0;
#endif
            if (body != 1) return 13;
        }
#endif
#ifdef MOVIAN_CACHE_STALL
        if (pos == MOVIAN_CACHE_STALL * span)
        {
            // Withhold the selected piece. Drain pipelined requests until the reader closes.
            fclose(clip);
            struct timeval limit = {35, 0};
            if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit)) return 16;
            ssize_t count;
            do { count = recv(fd, reply, sizeof reply, 0); } while (count > 0);
            close(fd);
            return count == 0 ? 0 : 17;
        }
#endif
        if (pos == 3 * span) usleep(700000);
        uint32_t length = htonl(9 + n);
        memcpy(reply, &length, 4);
        reply[4] = 7;
        memcpy(reply + 5, fields, 8);
#ifdef MOVIAN_SHARED
        const unsigned prefix = pos == 0 ? 37 : 0;
        const unsigned suffix = pos + n == size ? 19 : 0;
        memset(reply + 13, 'A', prefix);
        const unsigned media = n - prefix - suffix;
        if (fread(reply + 13 + prefix, 1, media, clip) != media) return 14;
        memset(reply + 13 + n - suffix, 'Z', suffix);
#else
        if (fread(reply + 13, 1, n, clip) != n) return 14;
#endif
#ifdef MOVIAN_CORRUPT_FIRST_PIECE
        // Flip only the last byte of piece zero on the wire.
        if (pos + n == span) reply[13 + n - 1] ^= 1;
#endif
        for (size_t sent = 0; sent < 13 + n; )
        {
            ssize_t count = send(fd, reply + sent, 13 + n - sent, 0);
            if (count <= 0) return 15;
            sent += count;
        }
#ifdef MOVIAN_WINDOW
        // Withhold the next reply until the freed slot is refilled.
        if (pos + 8 * block < span)
        {
            fields[1] = htonl(pos + 8 * block);
            if (!expect(fd, "\0\0\0\x0d\6", 5) || !expect(fd, fields, sizeof fields)) return 20;
            if (pos == 0 && poll(&pending, 1, 500) != 0) return 21;
        }
#endif
    }
    fclose(clip);
#ifdef MOVIAN_MKV_EOF
    // A rolling reader keeps its peer available for seeks until the player closes.
    struct timeval limit = {20, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit)) return 16;
    if (recv(fd, reply, sizeof reply, 0) != 0) return 17;
#endif
    return 0;
}

#ifdef MOVIAN_CACHE_PEERS
static int send_all(int fd, const void *data, size_t size)
{
    const unsigned char *next = data;
    size_t sent = 0;
    while (sent < size)
    {
        ssize_t count = send(fd, next + sent, size - sent, 0);
        if (count <= 0) return -1;
        sent += (size_t)count;
    }
    return 0;
}

static int timed(int fd)
{
    struct timeval limit = {20, 0};
    if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit))
        return -1;
    return fd;
}

// Accept both loopback peers before any piece is served.
static int accept_both(int even_l, int odd_l, int out[2])
{
    struct pollfd wait[2] = {{even_l, POLLIN, 0}, {odd_l, POLLIN, 0}};
    out[0] = out[1] = -1;
    for (int got = 0; got < 2; )
    {
        if (poll(wait, 2, 15000) <= 0) return -1;
        for (int i = 0; i < 2; ++i)
        {
            if (out[i] >= 0) continue;
            if (wait[i].revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
            if (!(wait[i].revents & POLLIN)) continue;
            int conn = timed(accept(wait[i].fd, NULL, NULL));
            if (conn < 0) return -1;
            out[i] = conn;
            wait[i].fd = -1;
            ++got;
        }
    }
    close(even_l);
    close(odd_l);
    return 0;
}

static int read_request(int fd, unsigned char req[17])
{
    size_t got = 0;
    while (got < 17)
    {
        ssize_t count = recv(fd, req + got, 17 - got, 0);
        if (count == 0) return got ? -1 : 0;
        if (count < 0) return -1;
        got += (size_t)count;
    }
    return 1;
}

static int serve_block(int fd, FILE *clip, unsigned index, unsigned begin, unsigned length)
{
    const unsigned span = 262144;
    const unsigned piece = index == 10 ? 19301u : span;
    if (index > 10 || length == 0 || length > 16384 || begin >= piece || length > piece - begin)
        return 13;
    if (fseek(clip, (long)index * span + begin, SEEK_SET)) return 14;
    unsigned char reply[13 + 16384];
    uint32_t net_index = htonl(index), net_begin = htonl(begin), net_len = htonl(9u + length);
    memcpy(reply, &net_len, 4);
    reply[4] = 7;
    memcpy(reply + 5, &net_index, 4);
    memcpy(reply + 9, &net_begin, 4);
    if (fread(reply + 13, 1, length, clip) != length) return 14;
    return send_all(fd, reply, 13u + length) ? 15 : 0;
}

// Even peer publishes pieces 0,2,4,6,8,10. Odd peer publishes 1,3,5,7,9.
// A request for the other parity sends nothing and fails the process.
static int serve_complement(int even_l, int odd_l, const char *request)
{
    int fd[2];
    if (accept_both(even_l, odd_l, fd)) return 8;
    static const unsigned char even_bits[12] = {0, 0, 0, 3, 5, 0xaa, 0xa0, 0, 0, 0, 1, 1};
    static const unsigned char odd_bits[12] = {0, 0, 0, 3, 5, 0x55, 0x40, 0, 0, 0, 1, 1};
    const unsigned char *bits[2] = {even_bits, odd_bits};
    for (int i = 0; i < 2; ++i)
    {
        int rc = handshake(fd[i], request, i);
        if (rc) return rc;
        if (send_all(fd[i], bits[i], 12)) return 12;
    }
#ifdef __FreeBSD__
    FILE *clip = fopen("/data/homebrew/PPSA99456/assets/hevc-test.mp4", "rb");
#else
    FILE *clip = fopen("app/assets/hevc-test.mp4", "rb");
#endif
    if (!clip) return 11;
    struct pollfd wait[2] = {{fd[0], POLLIN, 0}, {fd[1], POLLIN, 0}};
    int served[2] = {0, 0};
    int alive = 2;
    while (alive)
    {
        if (poll(wait, 2, 30000) <= 0) return 16;
        for (int i = 0; i < 2; ++i)
        {
            if (wait[i].fd < 0 || !wait[i].revents) continue;
            unsigned char req[17];
            int n = read_request(wait[i].fd, req);
            if (n == 0)
            {
                close(wait[i].fd);
                wait[i].fd = -1;
                --alive;
                continue;
            }
            if (n < 0 || memcmp(req, "\0\0\0\x0d\6", 5)) return 13;
            uint32_t index, begin, length;
            memcpy(&index, req + 5, 4);
            memcpy(&begin, req + 9, 4);
            memcpy(&length, req + 13, 4);
            index = ntohl(index);
            begin = ntohl(begin);
            length = ntohl(length);
            if ((index & 1u) != (unsigned)i) return 13;
            int rc = serve_block(wait[i].fd, clip, index, begin, length);
            if (rc) return rc;
            served[i] = 1;
        }
    }
    fclose(clip);
    return served[0] && served[1] ? 0 : 17;
}
#endif

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--descriptor"))
    {
        // SHA-1 of 64 repetitions of the bytes 0..255.
        static const char descriptor[] =
            "d8:announce31:http://127.0.0.1:48641/announce4:info"
            "d6:lengthi16384e4:name11:fixture.bin12:piece lengthi16384e6:pieces20:"
            "\x80\xcb\x9c\x43\x0d\x80\xc3\x08\x46\x49\xf6\x5e\x0c\xa2\x5d\xab\xbf\xfb\x1b\x62"
            "7:privatei1eee";
        return fwrite(descriptor, 1, sizeof descriptor - 1, stdout) != sizeof descriptor - 1;
    }
    int peer = listener(48642, SOCK_STREAM);
#ifdef MOVIAN_UDP
    int tracker = listener(48641, SOCK_DGRAM);
    if (tracker < 0 || peer < 0) return 1;
    struct pollfd wait = {tracker, POLLIN, 0};
    struct sockaddr_in source = {0};
    socklen_t len = sizeof source;
    char request[99];
    if (poll(&wait, 1, 120000) != 1 ||
        recvfrom(tracker, request, sizeof request, 0, (struct sockaddr *)&source, &len) != 16 ||
        memcmp(request, "\0\0\x04\x17\x27\x10\x19\x80\0\0\0\0", 12) ||
        connect(tracker, (struct sockaddr *)&source, len)) return 2;
    char connected[16] = {0};
    memcpy(connected + 4, request + 12, 4);
    memcpy(connected + 8, "MVTEST01", 8);
    if (send(tracker, connected, 16, 0) != 16 || poll(&wait, 1, 10000) != 1 ||
        recv(tracker, request, sizeof request, 0) != 98) return 3;
    uint32_t counters[6] = {0, 0, 0, htonl(CLIP_SIZE), 0, 0};
    if (memcmp(request, "MVTEST01\0\0\0\1", 12) ||
        memcmp(request + 56, counters, sizeof counters) ||
        memcmp(request + 80, "\0\0\0\2", 4)) return 4;
    // Started announce. Only this reply supplies the compact peer endpoint.
    unsigned char reply[26] = {0,0,0,1, 0,0,0,0, 0,0,0,60, 0,0,0,0, 0,0,0,1,
                               127,0,0,1, 0xbe,2};
    memcpy(reply + 4, request + 12, 4);
    if (send(tracker, reply, sizeof reply, 0) != sizeof reply) return 5;
    close(tracker);
    int fd = client(peer, 10000);
    const int video = 1;
#else
#ifdef MOVIAN_PUBLIC
    int tracker = listener(48643, SOCK_STREAM);
#else
    int tracker = listener(48641, SOCK_STREAM);
#endif
#ifdef MOVIAN_CACHE_PEERS
    int odd = listener(48643, SOCK_STREAM);
    if (tracker < 0 || peer < 0 || odd < 0) return 1;
#else
    if (tracker < 0 || peer < 0) return 1;
#endif
    int fd = client(tracker, 120000);
    if (fd < 0) return 2;
    char request[4096] = {0};
    size_t used = 0;
    while (!strstr(request, "\r\n\r\n"))
    {
        ssize_t n = recv(fd, request + used, sizeof request - 1 - used, 0);
        if (n <= 0) return 3;
        used += n;
    }
    static const char announce[] = "GET /announce?info_hash="
        "%0C%EA%2F%24%BB%8B%64%0C%62%FB%69%81%CB%59%49%0A%32%0F%09%8F&peer_id=";
    static const char playback[] = "GET /announce?info_hash="
        CLIP_HASH "&peer_id=";
    const int video = !strncmp(request, playback, sizeof playback - 1);
    if ((!video && strncmp(request, announce, sizeof announce - 1)) ||
        !strstr(request, video ? "&left=" STRINGIFY(CLIP_SIZE) "&compact=1&" : "&left=16384&compact=1&") ||
        !strstr(request, "&event=started "))
        return 4;
#ifdef MOVIAN_CACHE_PEERS
    if (video)
    {
        // "d5:peers12:" is 11 bytes, followed by two compact peers and e.
        static const unsigned char body[24] = {
            'd', '5', ':', 'p', 'e', 'e', 'r', 's', '1', '2', ':',
            0x7f, 0x00, 0x00, 0x01, 0xbe, 0x02,
            0x7f, 0x00, 0x00, 0x01, 0xbe, 0x03,
            'e'};
        static const char header[] =
            "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 24\r\n\r\n";
        if (send(fd, header, sizeof header - 1, 0) != (ssize_t)(sizeof header - 1) ||
            send(fd, body, sizeof body, 0) != (ssize_t)sizeof body)
            return 5;
        close(fd);
        return serve_complement(peer, odd, request);
    }
    close(odd);
#endif
    // The peer port (48642) is present only in this compact reply.
    static const char reply[] = "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 17\r\n\r\n"
                                 "d5:peers6:\x7f\0\0\1\xbe\x02" "e";
    if (send(fd, reply, sizeof reply - 1, 0) != sizeof reply - 1) return 5;
    close(fd);

    fd = client(peer, 10000);
#endif
    int rc = handshake(fd, request, 0);
    if (rc) return rc;
    if (video) return seed_clip(fd);
    if (send(fd, "\0\0\0\2\5\x80\0\0\0\1\1", 11, 0) != 11 ||
        !expect(fd, "\0\0\0\x0d\6\0\0\0\0\0\0\0\0\0\0\x40\0", 17)) return 9;
    unsigned char piece[13 + 16384] = {0, 0, 0x40, 9, 7};
    for (unsigned i = 0; i < 16384; ++i) piece[13 + i] = (unsigned char)i;
    int ok = send(fd, piece, sizeof piece, 0) == sizeof piece;
    close(fd);
    return ok ? 0 : 10;
}
