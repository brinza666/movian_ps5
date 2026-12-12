// SPDX-License-Identifier: GPL-3.0-or-later
// One loopback announce and one peer. No storage or external swarm.
// Build with cc for --descriptor, and with prospero-clang for the PS5.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static int listener(unsigned short port)
{
    struct sockaddr_in addr = {0};
#ifdef __FreeBSD__
    addr.sin_len = sizeof addr;
#endif
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) ||
        bind(fd, (struct sockaddr *)&addr, sizeof addr) || listen(fd, 1))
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

// Serve only the packaged clip, with a pause after the fast-start prefix.
// Reply to the native sequential single-file reader's exact block requests.
static int seed_clip(int fd)
{
#ifdef __FreeBSD__
    const char *path = "/data/homebrew/PPSA99456/assets/hevc-test.mp4";
#else
    const char *path = "app/assets/hevc-test.mp4";
#endif
    FILE *clip = fopen(path, "rb");
    if (!clip) return 11;
    const unsigned size = 2640741, span = 262144, block = 16384;
    // Eleven available pieces, then unchoke.
    if (send(fd, "\0\0\0\3\5\xff\xe0\0\0\0\1\1", 12, 0) != 12) return 12;
    unsigned char reply[13 + 16384];
    for (unsigned pos = 0; pos < size; pos += block)
    {
        const unsigned n = size - pos < block ? size - pos : block;
        uint32_t fields[] = {htonl(pos / span), htonl(pos % span), htonl(n)};
        if (!expect(fd, "\0\0\0\x0d\6", 5) || !expect(fd, fields, sizeof fields)) return 13;
        if (pos == 3 * span) usleep(700000);
        uint32_t length = htonl(9 + n);
        memcpy(reply, &length, 4);
        reply[4] = 7;
        memcpy(reply + 5, fields, 8);
        if (fread(reply + 13, 1, n, clip) != n) return 14;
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
    }
    fclose(clip);
    return 0;
}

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
    int tracker = listener(48641), peer = listener(48642);
    if (tracker < 0 || peer < 0) return 1;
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
        "%EF%26%4B%D0%6C%6A%73%5E%6F%6A%4E%11%2E%81%0A%B9%4B%B2%9C%B3&peer_id=";
    const int video = !strncmp(request, playback, sizeof playback - 1);
    if ((!video && strncmp(request, announce, sizeof announce - 1)) ||
        !strstr(request, video ? "&left=2640741&compact=1&" : "&left=16384&compact=1&") ||
        !strstr(request, "&event=started "))
        return 4;
    // The peer port (48642) is present only in this compact reply.
    static const char reply[] = "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 17\r\n\r\n"
                                 "d5:peers6:\x7f\0\0\1\xbe\x02" "e";
    if (send(fd, reply, sizeof reply - 1, 0) != sizeof reply - 1) return 5;
    close(fd);

    fd = client(peer, 10000);
    unsigned char hello[68];
    if (fd < 0 || recv(fd, hello, sizeof hello, MSG_WAITALL) != sizeof hello ||
        memcmp(hello, "\x13" "BitTorrent protocol", 20)) return 6;
    // Both the info hash and the peer ID must match the HTTP announce.
    for (int i = 0; i < 40; ++i)
    {
        const char *encoded = request + (i < 20 ? strlen("GET /announce?info_hash=") : sizeof announce - 1);
        char octet[4];
        snprintf(octet, sizeof octet, "%%%02X", (unsigned)hello[28 + i]);
        if (memcmp(octet, encoded + 3 * (i % 20), 3)) return 7;
    }
    memcpy(hello + 48, "-TEST00-000000000001", 20);
    if (send(fd, hello, sizeof hello, 0) != sizeof hello ||
        !expect(fd, "\0\0\0\1\2", 5)) return 9;
    if (video) return seed_clip(fd);
    if (send(fd, "\0\0\0\2\5\x80\0\0\0\1\1", 11, 0) != 11 ||
        !expect(fd, "\0\0\0\x0d\6\0\0\0\0\0\0\0\0\0\0\x40\0", 17)) return 9;
    unsigned char piece[13 + 16384] = {0, 0, 0x40, 9, 7};
    for (unsigned i = 0; i < 16384; ++i) piece[13 + i] = (unsigned char)i;
    int ok = send(fd, piece, sizeof piece, 0) == sizeof piece;
    close(fd);
    return ok ? 0 : 10;
}
