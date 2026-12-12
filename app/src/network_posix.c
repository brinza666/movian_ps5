/* Numeric address adapter for the PS5 SMB2 and FFmpeg TCP transports.
 * Hostnames are resolved with sceNetResolver before entering these transports.
 * Pattern follows the public starter's examples/update-check/console_curl.c.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#if defined(__PROSPERO__) || defined(MOVIAN_NETWORK_POSIX_TEST)
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <errno.h>
#if defined(__PROSPERO__)
#include <pthread.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#endif

int movian_net_random_bytes(void *buffer, size_t length)
{
    unsigned char *out = buffer;
    size_t done = 0;
    if (!buffer && length) { errno = EINVAL; return -1; }
    while (done < length) {
        size_t count = length - done > 256 ? 256 : length - done;
        const size_t requested = count;
#if defined(__PROSPERO__)
        int result = sysctlbyname("kern.arandom", out + done, &count, NULL, 0);
#else
        extern int movian_net_test_entropy(void *, size_t *);
        int result = movian_net_test_entropy(out + done, &count);
#endif
        if (result != 0 || !count || count > requested) {
            memset(buffer, 0, length);
            if (!result) errno = EIO;
            return -1;
        }
        done += count;
    }
    return 0;
}

#if defined(__PROSPERO__)
extern int sceNetInit(void);
extern int sceNetPoolCreate(const char *, int, int);
extern int sceNetPoolDestroy(int);
extern int sceNetResolverCreate(const char *, int, int);
extern int sceNetResolverStartNtoa(int, const char *, struct in_addr *, int, int, int);
extern int sceNetResolverDestroy(int);

/* libSceNet is process-wide. Initialize once and tolerate the already
 * initialized status, mirroring movian::network::initialize_native(). */
static int dns_native_ready(void)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static int ready = 0;
    pthread_mutex_lock(&lock);
    if (!ready) {
        const int result = sceNetInit();
        ready = result == 0 || (unsigned)result == 0x80410110u;
    }
    pthread_mutex_unlock(&lock);
    return ready;
}

extern void movian_net_dns_note(int ready, int pool, int resolver, int ntoa);

/* One IPv4 address per name through sceNetResolver on the calling thread,
 * following the starter's console_curl.c lookup. Returns 1 on success. */
static int dns_lookup_v4(const char *host, struct in_addr *address)
{
    if (!dns_native_ready()) {
        movian_net_dns_note(0, -1, -1, -1);
        return 0;
    }
    const int pool = sceNetPoolCreate("movian_posix_dns", 16 * 1024, 0);
    if (pool < 0) {
        movian_net_dns_note(1, pool, -1, -1);
        return 0;
    }
    int ntoa = -1;
    const int resolver = sceNetResolverCreate("movian_posix_dns", pool, 0);
    if (resolver >= 0) {
        /* 2.5 s per try, 1 retry, like the SMB/FTP transport resolution. */
        ntoa = sceNetResolverStartNtoa(resolver, host, address, 2500000, 1, 0);
        (void)sceNetResolverDestroy(resolver);
    }
    (void)sceNetPoolDestroy(pool);
    movian_net_dns_note(1, pool, resolver, ntoa);
    return ntoa >= 0;
}

static void dns_file_line(const char *line, const char *mode)
{
    FILE *file = fopen("/download0/movian-dns.txt", mode);
    if (!file) return;
    fprintf(file, "%s\n", line);
    fflush(file);
    fclose(file);
}

void movian_net_dns_probe(void)
{
    struct in_addr address;
    char ip[INET_ADDRSTRLEN];
    char line[64];
    memset(&address, 0, sizeof address);
    dns_file_line("[movian-dns] probe begin", "w");
    fprintf(stderr, "[movian-dns] probe begin\n");
    fflush(stderr);
    if (dns_lookup_v4("example.com", &address) &&
        inet_ntop(AF_INET, &address, ip, sizeof ip))
        snprintf(line, sizeof line, "[movian-dns] addr=%s", ip);
    else
        snprintf(line, sizeof line, "[movian-dns] addr=none");
    dns_file_line(line, "a");
    fprintf(stderr, "%s\n", line);
    fflush(stderr);
}
#endif

int movian_net_getaddrinfo(const char *node, const char *service,
                           const struct addrinfo *hints, struct addrinfo **result)
{
    if (!result) return EAI_FAIL;
    *result = NULL;
    int family = hints ? hints->ai_family : AF_UNSPEC;
    if (family != AF_UNSPEC && family != AF_INET && family != AF_INET6) return EAI_FAMILY;
    char *end = NULL;
    long port = service ? strtol(service, &end, 10) : 0;
    if (service && (!service[0] || *end || port < 0 || port > 65535)) return EAI_SERVICE;
    struct in_addr ipv4;
    struct in6_addr ipv6;
    if (!node) {
        if (family == AF_UNSPEC) family = AF_INET;
        ipv4.s_addr = htonl(hints && (hints->ai_flags & AI_PASSIVE) ? INADDR_ANY : INADDR_LOOPBACK);
        ipv6 = hints && (hints->ai_flags & AI_PASSIVE) ? in6addr_any : in6addr_loopback;
    } else if (family != AF_INET6 && inet_pton(AF_INET, node, &ipv4) == 1) family = AF_INET;
    else if (family != AF_INET && inet_pton(AF_INET6, node, &ipv6) == 1) family = AF_INET6;
#if defined(__PROSPERO__) && !defined(MOVIAN_NETWORK_POSIX_TEST)
    /* Hostnames resolve through libSceNet; the host adapter stays numeric. */
    else if (family != AF_INET6 && dns_lookup_v4(node, &ipv4)) family = AF_INET;
#endif
    else return EAI_NONAME;
    struct addrinfo *entry = calloc(1, sizeof(*entry) + sizeof(struct sockaddr_storage));
    if (!entry) return EAI_MEMORY;
    entry->ai_addr = (struct sockaddr *)(entry + 1);
    entry->ai_family = family;
    entry->ai_socktype = hints && hints->ai_socktype ? hints->ai_socktype : SOCK_STREAM;
    entry->ai_protocol = hints && hints->ai_protocol ? hints->ai_protocol : IPPROTO_TCP;
    if (family == AF_INET) {
        struct sockaddr_in *in = (struct sockaddr_in *)entry->ai_addr;
#if defined(__FreeBSD__)
        in->sin_len = sizeof(*in);
#endif
        in->sin_family = AF_INET; in->sin_port = htons(port); in->sin_addr = ipv4;
        entry->ai_addrlen = sizeof(*in);
    } else {
        struct sockaddr_in6 *in = (struct sockaddr_in6 *)entry->ai_addr;
#if defined(__FreeBSD__)
        in->sin6_len = sizeof(*in);
#endif
        in->sin6_family = AF_INET6; in->sin6_port = htons(port); in->sin6_addr = ipv6;
        entry->ai_addrlen = sizeof(*in);
    }
    *result = entry;
    return 0;
}
void movian_net_freeaddrinfo(struct addrinfo *entry)
{
    while (entry) { struct addrinfo *next = entry->ai_next; free(entry); entry = next; }
}
const char *movian_net_gai_strerror(int error)
{
    switch (error) {
    case 0: return "no error";
    case EAI_MEMORY: return "out of memory";
    case EAI_FAMILY: return "unsupported address family";
    case EAI_SERVICE: return "invalid port";
    default: return "numeric address required";
    }
}
int movian_net_getnameinfo(const struct sockaddr *address, socklen_t length,
                           char *host, socklen_t host_length,
                           char *service, socklen_t service_length, int flags)
{
    (void)flags;
    const void *bytes;
    unsigned port;
    if (!address) return EAI_FAIL;
    if (address->sa_family == AF_INET && length >= sizeof(struct sockaddr_in)) {
        const struct sockaddr_in *in = (const struct sockaddr_in *)address;
        bytes = &in->sin_addr; port = ntohs(in->sin_port);
    } else if (address->sa_family == AF_INET6 && length >= sizeof(struct sockaddr_in6)) {
        const struct sockaddr_in6 *in = (const struct sockaddr_in6 *)address;
        bytes = &in->sin6_addr; port = ntohs(in->sin6_port);
    } else return EAI_FAMILY;
    if (host && host_length && !inet_ntop(address->sa_family, bytes, host, host_length)) return EAI_OVERFLOW;
    if (service && service_length && snprintf(service, service_length, "%u", port) >= (int)service_length) return EAI_OVERFLOW;
    return 0;
}
#endif
