/* Netplay's transport and lockstep (net.h), from the Amiga port's. */
#include "net.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock;
#define TAKEN WSAEADDRINUSE
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock;
#define INVALID_SOCKET (-1)
#define closesocket close
#define TAKEN EADDRINUSE
#endif

#define MAGIC 0x524F4441u /* "RODA"; the Amiga port's is RODL */
#define VERSION 2
enum { PKT_HELLO = 1, PKT_READY, PKT_INPUT, PKT_REJECT, PKT_BYE, PKT_PING, PKT_PONG };
#define HELLO_HEAD 6
#define READY_LEN 8
#define INPUT_HEAD 18
#define REJECT_HEAD 5
#define NUMBER_LEN 5 /* BYE, PING and PONG */
#define PROBE_MS 2000
#define MAX_PINGS 128 /* more than PROBE_MS / RESEND_MS */
#define BYES 3        /* sent at once: one of them gets through */
#define HELLO_MS 100
#define RESEND_MS 20 /* the keepalive, and the resend of whatever was lost */
#define RING 128     /* frames: more than the unacked or the received-ahead ever reach */
#define MAX_INPUTS 64

struct net {
    uint8_t local[RING], remote[RING]; /* each machine's inputs, by frame */
    uint32_t local_next;               /* the frame net_local queues next */
    uint32_t remote_next;              /* the frame the other's input is needed for next */
    uint32_t peer_next;                /* the same, for the other: what of ours it still needs */
    uint64_t sent_at;
    bool fresh; /* there's local input since the last INPUT */
    sock s;
    bool host;
    char build[NET_BUILD_LEN];
    struct sockaddr_storage peer;
    socklen_t peer_len;
    bool has_peer;  /* netplay host: a valid HELLO came; joiner: always, the address given */
    bool connected; /* the handshake is done */
    int delay, episode;
    uint64_t probe_at, ping_at; /* netplay host: the first HELLO came, the last PING went */
    uint32_t rtt[MAX_PINGS];    /* the round trips the PONGs gave */
    int pings, pongs;
    uint32_t median, p95;
    uint64_t hello_at; /* joiner: when the last HELLO went */
    uint64_t heard_at; /* when the other last sent anything; joiner: from the first HELLO */
    bool sent_hello;
    int drop;              /* RODLAND_NET_DROP */
    char why[NET_ERR_LEN]; /* why the session ended, or "" */
    /* The last two hashes each side took, by (frame / NET_HASH_EVERY) % 2, so the one behind still
       has the other's. Frame 0: none. */
    struct {
        uint32_t frame, hash;
    } mine[2], theirs[2];
};

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int last_error(void)
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

static bool start_sockets(void)
{
#ifdef _WIN32
    WSADATA wsa;
    return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#else
    return true;
#endif
}

static void stop_sockets(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

/* Binds s, not blocking, to port (0: any). */
static bool bind_socket(sock s, int family, uint16_t port)
{
    struct sockaddr_storage a;
    socklen_t len;
    memset(&a, 0, sizeof a); /* the address: any */
    if (family == AF_INET6) {
        struct sockaddr_in6 *a6 = (struct sockaddr_in6 *)&a;
        a6->sin6_family = AF_INET6;
        a6->sin6_port = htons(port);
        len = sizeof *a6;
        /* IPv4 comes in as ::ffff:a.b.c.d. Said outright, as Windows and some Linux setups default
           to IPv6 only. */
        int v6only = 0;
        if (setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&v6only, sizeof v6only))
            return false;
    } else {
        struct sockaddr_in *a4 = (struct sockaddr_in *)&a;
        a4->sin_family = AF_INET;
        a4->sin_port = htons(port);
        len = sizeof *a4;
    }
#ifdef _WIN32
    u_long on = 1;
    if (ioctlsocket(s, FIONBIO, &on))
        return false;
#else
    if (fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK))
        return false;
#endif
    return bind(s, (struct sockaddr *)&a, len) == 0;
}

/* Wi-Fi's voice queue (WMM), as the packets can't wait. Unmarked if it fails, and on Windows, which
   needs its QoS API for it. */
static void mark_urgent(sock s, int family)
{
#if defined(__APPLE__)
    (void)family;
    int voice = NET_SERVICE_TYPE_VO;
    setsockopt(s, SOL_SOCKET, SO_NET_SERVICE_TYPE, &voice, sizeof voice);
#elif !defined(_WIN32)
    int ef = 46 << 2; /* DSCP EF in the TOS byte */
    setsockopt(s, IPPROTO_IP, IP_TOS, &ef, sizeof ef);
#ifdef IPV6_TCLASS
    if (family == AF_INET6)
        setsockopt(s, IPPROTO_IPV6, IPV6_TCLASS, &ef, sizeof ef);
#endif
#else
    (void)s, (void)family;
#endif
}

/* On a socket of family, bound to port. NULL with the error in *error. */
static net *open_net(int family, uint16_t port, const char *build, int *error)
{
    if (!start_sockets()) {
        *error = last_error();
        return NULL;
    }
    net *n = calloc(1, sizeof *n);
    if (!n) {
        *error = ENOMEM;
        stop_sockets();
        return NULL;
    }
    snprintf(n->build, sizeof n->build, "%s", build);
    const char *drop = getenv("RODLAND_NET_DROP");
    n->drop = drop ? atoi(drop) : 0;
    if (n->drop > 0) /* each process its own losses */
        srand((unsigned)time(NULL) ^ (unsigned)(uintptr_t)n);
    n->s = socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (n->s == INVALID_SOCKET || !bind_socket(n->s, family, port)) {
        *error = last_error();
        net_close(n);
        return NULL;
    }
    mark_urgent(n->s, family);
    return n;
}

static void open_error(char err[NET_ERR_LEN], uint16_t port, int error)
{
#ifdef _WIN32
    snprintf(err, NET_ERR_LEN, "UDP port %u cannot be used: Winsock error %d", port, error);
#else
    snprintf(err, NET_ERR_LEN, "UDP port %u cannot be used: %s", port, strerror(error));
#endif
}

net *net_host(uint16_t port, int delay, int episode, const char *build, char err[NET_ERR_LEN])
{
    if (delay != NET_AUTO_DELAY && (delay < 1 || delay > NET_MAX_DELAY)) {
        snprintf(err, NET_ERR_LEN, "the delay has to be 1 to %d frames", NET_MAX_DELAY);
        return NULL;
    }
    int error = 0;
    net *n = open_net(AF_INET6, port, build, &error);
    if (!n && error != TAKEN) /* there's no IPv6 here */
        n = open_net(AF_INET, port, build, &error);
    if (n)
        n->host = true, n->delay = delay, n->episode = episode;
    else if (error == TAKEN)
        snprintf(err, NET_ERR_LEN, "UDP port %u is taken", port);
    else
        open_error(err, port, error);
    return n;
}

/* Both know that the inputs up to the delay are 0: nobody sends them. */
static void begin(net *n)
{
    n->local_next = n->remote_next = n->peer_next = (uint32_t)n->delay + 1;
    n->connected = true;
}

/* The first address that name has, of either family, in the system's order. */
static bool resolve(const char *name, const char *port, struct sockaddr_storage *a, socklen_t *len)
{
    struct addrinfo hint, *res;
    if (!start_sockets())
        return false;
    memset(&hint, 0, sizeof hint);
    hint.ai_family = AF_UNSPEC;
    hint.ai_socktype = SOCK_DGRAM;
    bool ok = !getaddrinfo(name, port, &hint, &res);
    if (ok) {
        memcpy(a, res->ai_addr, res->ai_addrlen);
        *len = (socklen_t)res->ai_addrlen;
        freeaddrinfo(res);
    }
    stop_sockets();
    return ok;
}

bool net_split_address(const char *address, char host[NET_ADDRESS_LEN], char port[NET_PORT_LEN])
{
    snprintf(host, NET_ADDRESS_LEN, "%s", address);
    port[0] = 0;
    char *colon = strchr(host, ':');
    if (host[0] == '[') { /* [ipv6] or [ipv6]:port */
        char *end = strchr(host, ']');
        if (!end || (end[1] && end[1] != ':'))
            return false;
        if (end[1])
            snprintf(port, NET_PORT_LEN, "%s", end + 2);
        *end = 0;
        memmove(host, host + 1, strlen(host));         /* the rest and its NUL */
    } else if (colon && colon == strrchr(host, ':')) { /* more than one: a bare IPv6 address */
        *colon = 0;
        snprintf(port, NET_PORT_LEN, "%s", colon + 1);
    }
    return true;
}

uint16_t net_port(const char *text)
{
    size_t len = strlen(text);
    if (len > 5 || text[strspn(text, "0123456789")])
        return 0;
    long port = strtol(text, NULL, 10);
    return port <= 65535 ? (uint16_t)port : 0;
}

const char *net_check_host(const char *host)
{
    static const char Name[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-";
    const char *colon = strchr(host, ':');
    if (!host[0])
        return "the host address is missing";
    if (colon && colon != strrchr(host, ':')) { /* fe80::1%en0 */
        const char *end = host + strspn(host, "ABCDEFabcdef0123456789:.");
        if (*end == '%')
            end += 1 + strspn(end + 1, Name);
        return *end ? "not an IPv6 address" : NULL;
    }
    return colon || host[strspn(host, Name)] ? "not a host name or IP address" : NULL;
}

const char *net_check_port(const char *port)
{
    return net_port(port) ? NULL : "the port has to be 1 to 65535";
}

/* ponytail: only the first address is tried, so a name with both families whose first has no way
   there ends in "no answer from the host". A literal address picks the family. */
net *net_join(const char *address, const char *build, char err[NET_ERR_LEN])
{
    char name[NET_ADDRESS_LEN], port[NET_PORT_LEN];
    bool ok = net_split_address(address, name, port);
    if (!port[0])
        snprintf(port, sizeof port, "%d", NET_PORT);
    const char *why = net_check_port(port);
    if (why) {
        snprintf(err, NET_ERR_LEN, "%s", why);
        return NULL;
    }
    struct sockaddr_storage peer;
    socklen_t peer_len = 0;
    memset(&peer, 0, sizeof peer);
    if (!ok || !resolve(name, port, &peer, &peer_len)) {
        snprintf(err, NET_ERR_LEN, "no address found for %s", address);
        return NULL;
    }
    int error = 0;
    net *n = open_net(peer.ss_family, 0, build, &error);
    if (n)
        n->peer = peer, n->peer_len = peer_len, n->has_peer = true;
    else
        open_error(err, 0, error);
    return n;
}

static void send_to(const net *n, const struct sockaddr_storage *to, socklen_t to_len,
                    const uint8_t *p, size_t len)
{
    if (n->drop > 0 && rand() % 100 < n->drop)
        return;
    /* if it fails, it's lost like any datagram, and what matters is sent again */
    sendto(n->s, (const char *)p, (int)len, 0, (const struct sockaddr *)to, to_len);
}

static void send_to_peer(const net *n, const uint8_t *p, size_t len)
{
    send_to(n, &n->peer, n->peer_len, p, len);
}

static void send_number(const net *n, uint8_t type, uint32_t v)
{
    uint8_t p[NUMBER_LEN] = {type};
    put32(p + 1, v);
    send_to_peer(n, p, sizeof p);
}

static void say_bye(const net *n, uint32_t desync)
{
    for (int i = 0; i < BYES; i++)
        send_number(n, PKT_BYE, desync);
}

void net_close(net *n)
{
    if (!n)
        return;
    if (n->s != INVALID_SOCKET) {
        if (n->has_peer && !n->why[0])
            say_bye(n, 0);
        closesocket(n->s);
    }
    free(n);
    stop_sockets();
}

/* But for the IPv6 flow label, which can change from one packet to the next. */
static bool same_address(const struct sockaddr_storage *a, const struct sockaddr_storage *b)
{
    if (a->ss_family != b->ss_family)
        return false;
    if (a->ss_family == AF_INET6) {
        const struct sockaddr_in6 *x = (const struct sockaddr_in6 *)a,
                                  *y = (const struct sockaddr_in6 *)b;
        return !memcmp(&x->sin6_addr, &y->sin6_addr, sizeof x->sin6_addr) &&
               x->sin6_port == y->sin6_port && x->sin6_scope_id == y->sin6_scope_id;
    }
    const struct sockaddr_in *x = (const struct sockaddr_in *)a, *y = (const struct sockaddr_in *)b;
    return x->sin_addr.s_addr == y->sin_addr.s_addr && x->sin_port == y->sin_port;
}

static void send_ready(const net *n)
{
    uint8_t p[READY_LEN] = {PKT_READY};
    put32(p + 1, MAGIC);
    p[5] = VERSION, p[6] = (uint8_t)n->delay, p[7] = (uint8_t)n->episode;
    send_to_peer(n, p, sizeof p);
}

/* The text of a packet, cut to what fits: printable ASCII only, as it's shown. */
static void text_from(const uint8_t *p, size_t len, char *text, size_t size)
{
    size_t i = 0;
    for (; i < len && i < size - 1; i++)
        text[i] = p[i] >= 0x20 && p[i] < 0x7F ? (char)p[i] : '?';
    text[i] = 0;
}

static void on_hello(net *n, const uint8_t *p, size_t len, const struct sockaddr_storage *from,
                     socklen_t from_len, uint64_t ms)
{
    if (!n->host || len < HELLO_HEAD || get32(p + 1) != MAGIC)
        return;
    uint8_t no[REJECT_HEAD + NET_ERR_LEN] = {PKT_REJECT};
    char build[NET_BUILD_LEN], *why = (char *)no + REJECT_HEAD;
    text_from(p + HELLO_HEAD, len - HELLO_HEAD, build, sizeof build);
    if (p[5] != VERSION)
        snprintf(why, NET_ERR_LEN, "the host has netplay version %d, this one has %d", VERSION,
                 p[5]);
    else if (strcmp(build, n->build))
        snprintf(why, NET_ERR_LEN, "the host has version %s, this one is %s", n->build, build);
    if (why[0]) { /* to each one, as a lost one is asked for again; and then wait on */
        put32(no + 1, MAGIC);
        send_to(n, from, from_len, no, REJECT_HEAD + strlen(why));
        return;
    }
    if (!n->has_peer) {
        n->peer = *from, n->peer_len = from_len, n->has_peer = true;
        if (n->delay == NET_AUTO_DELAY)
            n->probe_at = ms; /* READY comes after the probe */
        else
            begin(n);
    }
    if (n->connected)
        send_ready(n); /* to each HELLO: a lost READY is asked for again */
}

static void on_pong(net *n, uint32_t sent, uint64_t ms)
{
    if (!n->host || n->connected || n->pongs == MAX_PINGS || (uint32_t)ms - sent > PROBE_MS)
        return; /* not one of this probe's */
    n->rtt[n->pongs++] = (uint32_t)ms - sent;
}

/* The netplay host's, between the first HELLO and READY.
   ponytail: the delay stays what it was at the start. If the connection changes, the netplay host
   could announce another one from a later frame on. */
static void probe(net *n, uint64_t ms)
{
    if (ms - n->probe_at >= PROBE_MS) {
        n->delay = net_pick_delay(n->rtt, n->pongs, &n->median, &n->p95);
        begin(n);
        send_ready(n);
    } else if (!n->pings || ms - n->ping_at >= RESEND_MS) {
        send_number(n, PKT_PING, (uint32_t)ms);
        n->ping_at = ms, n->pings++;
    }
}

static void on_ready(net *n, const uint8_t *p, size_t len)
{
    if (n->host || n->connected || len != READY_LEN || get32(p + 1) != MAGIC || p[5] != VERSION ||
        p[6] < 1 || p[6] > NET_MAX_DELAY || p[7] < 1 || p[7] > 2)
        return;
    n->delay = p[6], n->episode = p[7];
    begin(n);
}

static void on_reject(net *n, const uint8_t *p, size_t len)
{
    if (n->host || n->connected || len <= REJECT_HEAD || get32(p + 1) != MAGIC)
        return;
    text_from(p + REJECT_HEAD, len - REJECT_HEAD, n->why, sizeof n->why);
}

static void on_input(net *n, const uint8_t *p, size_t len)
{
    if (!n->connected || len < INPUT_HEAD || len != (size_t)INPUT_HEAD + p[17])
        return;
    uint32_t next = get32(p + 1), first = get32(p + 5), hash_frame = get32(p + 9);
    if (next > n->peer_next && next <= n->local_next)
        n->peer_next = next;
    int slot = (int)(hash_frame / NET_HASH_EVERY % 2);
    if (hash_frame % NET_HASH_EVERY == 0 && hash_frame > n->theirs[slot].frame) /* not a late one */
        n->theirs[slot].frame = hash_frame, n->theirs[slot].hash = get32(p + 13);
    for (uint32_t i = 0; i < p[17]; i++)
        if (first + i == n->remote_next)
            n->remote[n->remote_next++ % RING] = p[INPUT_HEAD + i];
}

static void ended(net *n, uint32_t desync)
{
    if (desync)
        snprintf(n->why, sizeof n->why, "the two games drifted apart by frame %lu",
                 (unsigned long)desync);
    else
        snprintf(n->why, sizeof n->why, "the other player left");
}

/* Every input of ours that the other hasn't acked, or the oldest of them. */
static void send_input(const net *n)
{
    uint8_t p[INPUT_HEAD + MAX_INPUTS] = {PKT_INPUT};
    uint32_t count = n->local_next - n->peer_next;
    if (count > MAX_INPUTS)
        count = MAX_INPUTS;
    int latest = n->mine[1].frame > n->mine[0].frame;
    put32(p + 1, n->remote_next);
    put32(p + 5, n->peer_next);
    put32(p + 9, n->mine[latest].frame);
    put32(p + 13, n->mine[latest].hash);
    p[17] = (uint8_t)count;
    for (uint32_t i = 0; i < count; i++)
        p[INPUT_HEAD + i] = n->local[(n->peer_next + i) % RING];
    send_to_peer(n, p, INPUT_HEAD + count);
}

static void receive(net *n, uint64_t ms)
{
    uint8_t p[2048];
    for (;;) {
        struct sockaddr_storage from;
        socklen_t from_len = sizeof from;
        int got = (int)recvfrom(n->s, (char *)p, sizeof p, 0, (struct sockaddr *)&from, &from_len);
        if (got < 0) /* there's nothing more, or, on Windows, a closed port at the other end */
            return;
        if (got < 1 || (n->has_peer && !same_address(&from, &n->peer)))
            continue;
        size_t len = (size_t)got;
        if (p[0] == PKT_HELLO)
            on_hello(n, p, len, &from, from_len, ms);
        else if (!n->has_peer)
            continue;
        else if (p[0] == PKT_READY)
            on_ready(n, p, len);
        else if (p[0] == PKT_INPUT)
            on_input(n, p, len);
        else if (p[0] == PKT_REJECT)
            on_reject(n, p, len);
        else if (len != NUMBER_LEN)
            continue;
        else if (p[0] == PKT_PING && !n->host)
            send_number(n, PKT_PONG, get32(p + 1));
        else if (p[0] == PKT_PONG)
            on_pong(n, get32(p + 1), ms);
        else if (p[0] == PKT_BYE)
            ended(n, get32(p + 1));
        if (n->why[0])
            return;
        if (n->has_peer) /* the netplay host's comes with its first HELLO */
            n->heard_at = ms;
    }
}

/* The first frame both have a hash for, and not the same one, or 0. */
static uint32_t desync(const net *n)
{
    uint32_t frame = 0;
    for (int i = 0; i < 2; i++)
        if (n->mine[i].frame && n->mine[i].frame == n->theirs[i].frame &&
            n->mine[i].hash != n->theirs[i].hash && (!frame || n->mine[i].frame < frame))
            frame = n->mine[i].frame;
    return frame;
}

void net_pump(net *n, uint64_t ms)
{
    if (n->why[0])
        return;
    if (!n->host && !n->sent_hello)
        n->heard_at = ms;
    receive(n, ms);
    if (n->why[0])
        return;
    uint32_t apart = desync(n);
    if (apart) {
        say_bye(n, apart);
        ended(n, apart);
        return;
    }
    if (n->has_peer && ms - n->heard_at >= NET_LEFT_MS) {
        if (n->connected)
            snprintf(n->why, sizeof n->why, "nothing heard from the other player for %d seconds",
                     NET_LEFT_MS / 1000);
        else
            snprintf(n->why, sizeof n->why, "no answer from the host");
        return;
    }
    if (n->host && n->has_peer && !n->connected)
        probe(n, ms);
    if (n->connected && (n->fresh || ms - n->sent_at >= RESEND_MS)) {
        send_input(n);
        n->sent_at = ms, n->fresh = false;
    }
    if (!n->host && !n->connected && (!n->sent_hello || ms - n->hello_at >= HELLO_MS)) {
        uint8_t p[HELLO_HEAD + NET_BUILD_LEN] = {PKT_HELLO};
        size_t len = strlen(n->build);
        put32(p + 1, MAGIC);
        p[5] = VERSION;
        memcpy(p + HELLO_HEAD, n->build, len);
        send_to_peer(n, p, HELLO_HEAD + len);
        n->hello_at = ms, n->sent_hello = true;
    }
}

bool net_connected(const net *n) { return n->connected; }
const char *net_stopped(const net *n) { return n->why[0] ? n->why : NULL; }
int net_delay(const net *n) { return n->delay; }
int net_episode(const net *n) { return n->episode; }

bool net_ping(const net *n, uint32_t *median, uint32_t *p95)
{
    *median = n->median, *p95 = n->p95;
    return n->connected && n->pongs;
}

bool net_local(net *n, uint32_t frame, uint8_t input)
{
    if (!n->connected || frame + (uint32_t)n->delay != n->local_next)
        return false;
    n->local[n->local_next++ % RING] = input;
    n->fresh = true;
    return true;
}

bool net_inputs(const net *n, uint32_t frame, uint8_t out[2])
{
    if (!n->connected || frame >= n->local_next || frame >= n->remote_next)
        return false;
    bool before = frame <= (uint32_t)n->delay;
    out[!n->host] = before ? 0 : n->local[frame % RING];
    out[n->host] = before ? 0 : n->remote[frame % RING];
    return true;
}

static int by_value(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

int net_pick_delay(uint32_t *rtt_ms, int count, uint32_t *median, uint32_t *p95)
{
    *median = *p95 = 0;
    if (count <= 0)
        return NET_DELAY;
    qsort(rtt_ms, (size_t)count, sizeof *rtt_ms, by_value);
    *median = rtt_ms[count / 2];
    *p95 = rtt_ms[(count * 95 + 99) / 100 - 1]; /* nearest rank */
    uint32_t there_and_back = 2 * NET_FRAME_US;
    uint32_t delay = (*p95 * 1000 + there_and_back - 1) / there_and_back + 1;
    return delay < 2 ? 2 : delay > NET_MAX_DELAY ? NET_MAX_DELAY : (int)delay;
}

void net_hash(net *n, uint32_t frame, const uint8_t *ram, size_t len)
{
    uint32_t h = 0x811C9DC5u; /* 32-bit FNV-1a */
    for (size_t i = 0; i < len; i++)
        h = (h ^ ram[i]) * 0x01000193u;
    int slot = (int)(frame / NET_HASH_EVERY % 2);
    n->mine[slot].frame = frame, n->mine[slot].hash = h;
}
