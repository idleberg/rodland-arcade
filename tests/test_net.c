/* Netplay's transport, over loopback: from the Amiga port's test. */
#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock;
#define INVALID_SOCKET (-1)
#define closesocket close
#endif

#define PORT 47777 /* not the default, so a running rodland doesn't clash */
#define LOCAL "127.0.0.1:47777"
#define BUILD "1.2"
#define EPISODE 2 /* what these netplay hosts have set */

static uint64_t Ms;
static char Err[NET_ERR_LEN];

static void set_drop(const char *percent)
{
#ifdef _WIN32
    _putenv_s("RODLAND_NET_DROP", percent);
#else
    setenv("RODLAND_NET_DROP", percent, 1);
#endif
}

static net *host_a_game(int delay)
{
    net *h = net_host(PORT, delay, EPISODE, BUILD, Err);
    if (!h)
        fprintf(stderr, "%s\n", Err);
    assert(h);
    return h;
}

static net *join_a_game(const char *address, const char *build)
{
    net *j = net_join(address, build, Err);
    if (!j)
        fprintf(stderr, "%s\n", Err);
    assert(j);
    return j;
}

/* A bare UDP socket playing the joiner, or the netplay host, so the tests see the wire format
   itself. Open it after the other machine: on Windows that starts Winsock. */
typedef struct {
    sock s;
    struct sockaddr_in peer;
} raw;

/* port: 0 for any, as the joiner has. */
static raw raw_open(uint16_t port)
{
    raw r;
    memset(&r, 0, sizeof r);
    r.s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in any;
    memset(&any, 0, sizeof any);
    any.sin_family = AF_INET;
    any.sin_port = htons(port);
    assert(bind(r.s, (struct sockaddr *)&any, sizeof any) == 0);
#ifdef _WIN32
    u_long on = 1;
    assert(ioctlsocket(r.s, FIONBIO, &on) == 0);
#else
    assert(fcntl(r.s, F_SETFL, fcntl(r.s, F_GETFL) | O_NONBLOCK) == 0);
#endif
    r.peer.sin_family = AF_INET;
    r.peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    r.peer.sin_port = htons(PORT);
    return r;
}

static void raw_send(const raw *r, const void *p, int len)
{
    assert(sendto(r->s, p, len, 0, (const struct sockaddr *)&r->peer, sizeof r->peer) == len);
}

static int raw_recv(const raw *r, uint8_t *p, int len)
{
    return (int)recv(r->s, (char *)p, len, 0);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void nap(void)
{
#ifdef _WIN32
    Sleep(1);
#else
    usleep(1000);
#endif
}

/* Pumps the netplay host, 1 ms a round in real time too (loopback isn't instant), until it sends a
   datagram of len bytes that starts with want's first head. That datagram, or NULL after
   500 ms. */
static const uint8_t *host_sends(net *h, const raw *r, const void *want, int head, int len)
{
    static uint8_t p[2048];
    for (int i = 0; i < 500; i++, Ms++) {
        net_pump(h, Ms);
        for (int got; (got = raw_recv(r, p, sizeof p)) >= 0;)
            if (got == len && !memcmp(p, want, (size_t)head))
                return p;
        nap();
    }
    return NULL;
}

static bool host_is_ready(net *h, const raw *r, int delay)
{
    uint8_t ready[8] = {2, 'R', 'O', 'D', 'A', 2, (uint8_t)delay, EPISODE};
    return host_sends(h, r, ready, sizeof ready, sizeof ready);
}

static void raw_hello(const raw *r) { raw_send(r, "\1RODA\2" BUILD, 9); }

/* The reason the netplay host's REJECT gives for this HELLO, or NULL if it gives none. */
static const char *host_rejects(net *h, const raw *r, const char *hello, int len)
{
    static char why[200];
    uint8_t got[200];
    raw_send(r, hello, len);
    for (int i = 0; i < 100; i++, Ms++) {
        net_pump(h, Ms);
        int n = raw_recv(r, got, sizeof got - 1);
        if (n >= 5 && !memcmp(got, "\4RODA", 5)) {
            memcpy(why, got + 5, (size_t)n - 5), why[n - 5] = 0;
            return why;
        }
        assert(n < 0); /* nor anything else */
        nap();
    }
    return NULL;
}

/* The netplay host's INPUT with this header and hash: its n inputs, or NULL if none came. */
static const uint8_t *host_sends_hashed(net *h, const raw *r, uint32_t next, uint32_t first,
                                        uint32_t hash_frame, uint32_t hash, int n)
{
    uint8_t head[18] = {3};
    put32(head + 1, next), put32(head + 5, first);
    put32(head + 9, hash_frame), put32(head + 13, hash);
    head[17] = (uint8_t)n;
    const uint8_t *p = host_sends(h, r, head, sizeof head, 18 + n);
    return p ? p + 18 : NULL;
}

/* The same, before any hash. */
static const uint8_t *host_sends_input(net *h, const raw *r, uint32_t next, uint32_t first, int n)
{
    return host_sends_hashed(h, r, next, first, 0, 0, n);
}

/* The raw joiner's input for a frame: salt tells a resend from the first. */
static uint8_t raw_held(uint32_t frame, uint8_t salt) { return (uint8_t)(frame ^ salt); }

static void raw_input(const raw *r, uint32_t next, uint32_t first, int n, uint8_t salt)
{
    uint8_t p[18 + 64] = {3};
    put32(p + 1, next), put32(p + 5, first), p[17] = (uint8_t)n;
    for (int i = 0; i < n; i++)
        p[18 + i] = raw_held(first + (uint32_t)i, salt);
    raw_send(r, p, 18 + n);
}

/* A netplay host with the raw socket as its joiner, both in the session. */
static net *raw_pair(raw *r, int delay)
{
    net *h = host_a_game(delay);
    *r = raw_open(0);
    raw_hello(r);
    assert(host_is_ready(h, r, delay));
    return h;
}

static void raw_close(net *h, const raw *r)
{
    closesocket(r->s);
    net_close(h);
}

/* The netplay host's input for a frame is the frame's own number, from frame `from` to `to`. */
static void host_queues(net *h, uint32_t from, uint32_t to)
{
    uint32_t delay = (uint32_t)net_delay(h);
    for (uint32_t f = from; f <= to; f++)
        assert(net_local(h, f - delay, (uint8_t)f));
}

/* The joiner's input for a frame as the netplay host has it, or -1 while it hasn't. */
static int host_has(net *h, uint32_t frame)
{
    uint8_t out[2];
    return net_inputs(h, frame, out) ? out[1] : -1;
}

/* Byte for byte: a HELLO gets READY with the delay and the episode, and INPUT carries the frame
   needed next, then every unacked input from the first one. */
static void test_the_wire_format(void)
{
    raw r;
    uint8_t out[2];
    net *h = raw_pair(&r, 2);
    assert(host_sends_input(h, &r, 3, 3, 0));
    assert(net_local(h, 1, 0x21) && net_local(h, 2, 0x02)); /* for frames 3 and 4 */
    const uint8_t *in = host_sends_input(h, &r, 3, 3, 2);
    assert(in && in[0] == 0x21 && in[1] == 0x02);

    raw_input(&r, 3, 3, 3, 0x15); /* the joiner's for frames 3 to 5 */
    assert(host_sends_input(h, &r, 6, 3, 2));
    assert(net_inputs(h, 3, out) && out[0] == 0x21 && out[1] == (3 ^ 0x15));
    assert(net_inputs(h, 4, out) && out[0] == 0x02 && out[1] == (4 ^ 0x15));
    assert(!net_inputs(h, 5, out)); /* its own for 5 isn't queued */
    assert(net_inputs(h, 1, out) && !out[0] && !out[1]);
    assert(net_inputs(h, 2, out) && !out[0] && !out[1]);

    raw_input(&r, 5, 6, 0, 0); /* acks the netplay host's 3 and 4 */
    assert(host_sends_input(h, &r, 6, 5, 0));
    raw_input(&r, 4, 6, 0, 0); /* a stale ack, overtaken */
    raw_input(&r, 5, 6, 1, 0x15);
    assert(host_sends_input(h, &r, 7, 5, 0));
    raw_close(h, &r);
}

/* Only the next frame's is kept: a resend of what's in, or one past a gap, is dropped, and the ack
   waits for the gap to fill. */
static void test_duplicate_and_stale_inputs_are_dropped(void)
{
    raw r;
    net *h = raw_pair(&r, 1);
    host_queues(h, 2, 11);
    raw_input(&r, 12, 2, 3, 0xA0);
    assert(host_sends_input(h, &r, 5, 12, 0));
    raw_input(&r, 12, 2, 3, 0xB0); /* a duplicate */
    raw_input(&r, 12, 4, 3, 0xB0); /* overlaps: 4 is stale, 5 and 6 are new */
    assert(host_sends_input(h, &r, 7, 12, 0));
    for (uint32_t f = 2; f < 7; f++)
        assert(host_has(h, f) == raw_held(f, f < 5 ? 0xA0 : 0xB0));

    raw_input(&r, 12, 8, 2, 0xC0); /* 8 and 9 overtook 7 */
    raw_input(&r, 12, 7, 1, 0xC0);
    assert(host_sends_input(h, &r, 8, 12, 0));
    assert(host_has(h, 8) == -1);
    raw_input(&r, 12, 7, 3, 0xD0); /* the resend fills it */
    assert(host_sends_input(h, &r, 10, 12, 0));
    assert(host_has(h, 7) == raw_held(7, 0xC0) && host_has(h, 9) == raw_held(9, 0xD0));
    raw_close(h, &r);
}

/* A packet carries the oldest 64 unacked inputs. Past 128 frames both rings wrap, and still hand
   back the right frame's. */
static void test_64_inputs_a_packet_and_the_rings_wrap(void)
{
    raw r;
    uint8_t out[2];
    net *h = raw_pair(&r, 2);
    host_queues(h, 3, 102);
    const uint8_t *in = host_sends_input(h, &r, 3, 3, 64);
    assert(in);
    for (int i = 0; i < 64; i++)
        assert(in[i] == 3 + i);
    raw_input(&r, 67, 3, 64, 0x55); /* acks 3 to 66, sends 3 to 66 */
    assert((in = host_sends_input(h, &r, 67, 67, 36)) && in[35] == 102);

    host_queues(h, 103, 152); /* 128 on wrap */
    assert((in = host_sends_input(h, &r, 67, 67, 64)));
    for (int i = 0; i < 64; i++)
        assert(in[i] == 67 + i);
    raw_input(&r, 131, 67, 64, 0x55);
    raw_input(&r, 131, 131, 22, 0x55);
    assert((in = host_sends_input(h, &r, 153, 131, 22)));
    for (int i = 0; i < 22; i++)
        assert(in[i] == 131 + i);
    for (uint32_t f = 25; f < 153; f++) /* the rings' last 128 */
        assert(net_inputs(h, f, out) && out[0] == f && out[1] == raw_held(f, 0x55));
    raw_close(h, &r);
}

/* INPUT carries the latest hash, by FNV-1a's published vectors. */
static void test_input_carries_the_latest_hash(void)
{
    raw r;
    net *h = raw_pair(&r, 2);
    net_hash(h, 50, (const uint8_t *)"a", 1);
    assert(host_sends_hashed(h, &r, 3, 3, 50, 0xE40C292Cu, 0));
    net_hash(h, 100, (const uint8_t *)"foobar", 6);
    assert(host_sends_hashed(h, &r, 3, 3, 100, 0xBF9CF968u, 0));
    raw_close(h, &r);
}

/* Without a set delay the netplay host pings the joiner every 20 ms for 2 s from its first HELLO,
   and the joiner echoes each. Only then comes READY, with the delay from the round trips. This
   joiner's echoes are 260 ms early. */
static void test_the_auto_delay_handshake(void)
{
    net *h = host_a_game(NET_AUTO_DELAY);
    raw r = raw_open(0);
    raw_hello(&r);
    uint64_t from = Ms;
    int pings = 0;
    bool ready = false;
    uint8_t p[200];
    for (; !ready && Ms - from < 3000; Ms += 5) {
        net_pump(h, Ms);
        for (int got; (got = raw_recv(&r, p, sizeof p)) >= 0;) {
            if (got == 5 && p[0] == 6) {
                uint32_t sent =
                    (uint32_t)p[1] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 8 | p[4];
                assert(sent >= from && sent <= Ms); /* the ms it went at */
                uint8_t pong[5] = {7};
                put32(pong + 1, sent - 260);
                raw_send(&r, pong, sizeof pong);
                pings++;
            } else if (got == 8 && !memcmp(p, "\2RODA\2", 6)) {
                assert(p[6] == 9 && p[7] == EPISODE && Ms - from >= 2000);
                ready = true;
            }
        }
        if (Ms - from == 500)
            raw_hello(&r); /* one in the middle gets no READY yet */
        nap();
    }
    assert(ready && pings >= 90 && pings <= 110);
    assert(net_connected(h) && net_delay(h) == 9);
    uint32_t median, p95;
    assert(net_ping(h, &median, &p95));
    assert(median >= 260 && median < 280 && p95 >= 260 && p95 < 284);
    raw_close(h, &r);
}

/* With every outgoing packet dropped, a HELLO gets no READY. */
static void test_drop_all_answers_nothing(void)
{
    set_drop("100");
    net *h = host_a_game(2);
    set_drop("0");
    raw r = raw_open(0);
    raw_hello(&r);
    assert(!host_is_ready(h, &r, 2));
    raw_close(h, &r);
}

/* Pumps both, 1 ms a round, until done() or 2 s have passed. */
static bool pump_until(net *h, net *j, bool (*done)(net *, net *))
{
    for (int i = 0; i < 2000; i++, Ms++) {
        net_pump(h, Ms);
        net_pump(j, Ms);
        if (done(h, j))
            return true;
        if (i > 100)
            nap(); /* real time too, if it's slow to arrive */
    }
    return false;
}

static bool both_connected(net *h, net *j) { return net_connected(h) && net_connected(j); }
static bool both_stopped(net *h, net *j) { return net_stopped(h) && net_stopped(j); }
static bool joiner_stopped(net *h, net *j)
{
    (void)h;
    return net_stopped(j);
}

static void pair(net **h, net **j, int delay)
{
    *h = host_a_game(delay);
    *j = join_a_game(LOCAL, BUILD);
    assert(pump_until(*h, *j, both_connected));
}

static void close_both(net *h, net *j)
{
    net_close(h);
    net_close(j);
}

/* The netplay host's one socket takes a joiner over IPv6 too. Skipped without IPv6 loopback. */
static void test_they_connect_over_ipv6(void)
{
    net *h = host_a_game(2); /* first: on Windows it starts Winsock */
    sock s = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in6 lo;
    memset(&lo, 0, sizeof lo);
    lo.sin6_family = AF_INET6, lo.sin6_addr = in6addr_loopback;
    bool v6 = s != INVALID_SOCKET && bind(s, (struct sockaddr *)&lo, sizeof lo) == 0;
    if (s != INVALID_SOCKET)
        closesocket(s);
    if (!v6) {
        puts("net: no IPv6 loopback, so its test is skipped");
        net_close(h);
        return;
    }
    net *j = join_a_game("[::1]:47777", BUILD);
    assert(pump_until(h, j, both_connected));
    assert(net_delay(j) == 2);
    close_both(h, j);
}

static void test_the_joiner_learns_a_set_delay(void)
{
    net *h, *j;
    uint32_t median, p95;
    pair(&h, &j, 5);
    assert(net_delay(h) == 5 && net_delay(j) == 5);
    assert(!net_ping(h, &median, &p95) && !net_ping(j, &median, &p95)); /* not measured */
    close_both(h, j);
}

static void test_the_joiner_learns_the_episode(void)
{
    for (int episode = 1; episode <= 2; episode++) {
        net *h = net_host(PORT, 2, episode, BUILD, Err);
        assert(h);
        net *j = join_a_game(LOCAL, BUILD);
        assert(pump_until(h, j, both_connected));
        assert(net_episode(h) == episode && net_episode(j) == episode);
        close_both(h, j);
    }
}

/* Pumps a joiner, 1 ms a round in real time too, until it has its answer or so many have passed. */
static void pump_joiner(net *j, int ms)
{
    for (; ms && !net_connected(j) && !net_stopped(j); ms--, Ms++)
        net_pump(j, Ms), nap();
}

/* A joiner with the raw socket as its netplay host, which has its HELLO. Before that, the last
   test's goodbyes can still come in on the port. */
static net *raw_joined(raw *r)
{
    uint8_t p[200];
    net *j = join_a_game(LOCAL, BUILD);
    *r = raw_open(PORT);
    for (int i = 0; i < 500; i++) {
        pump_joiner(j, 1);
        socklen_t len = sizeof r->peer;
        int got = (int)recvfrom(r->s, (char *)p, sizeof p, 0, (struct sockaddr *)&r->peer, &len);
        if (got == 9 && !memcmp(p, "\1RODA\2" BUILD, 9))
            return j;
    }
    assert(!"no HELLO came");
    return NULL;
}

static void test_an_invalid_ready_connects_nothing(void)
{
    static const uint8_t Bad[][8] = {
        {2, 'R', 'O', 'D', 'L', 2, 3, 2}, /* the magic */
        {2, 'R', 'O', 'D', 'A', 1, 3, 2}, /* the version */
        {2, 'R', 'O', 'D', 'A', 2, 0, 2},  {2, 'R', 'O', 'D', 'A', 2, 31, 2},
        {2, 'R', 'O', 'D', 'A', 2, 3, 0},  {2, 'R', 'O', 'D', 'A', 2, 3, 3},
        {2, 'R', 'O', 'D', 'A', 2, 3, 255}};
    static const uint8_t Good[8] = {2, 'R', 'O', 'D', 'A', 2, 3, 2};
    raw r;
    net *j = raw_joined(&r);
    for (size_t i = 0; i < sizeof Bad / sizeof *Bad; i++) {
        raw_send(&r, Bad[i], sizeof Bad[i]);
        pump_joiner(j, 10);
        assert(!net_connected(j) && !net_stopped(j));
    }
    raw_send(&r, Good, 7); /* without the episode */
    pump_joiner(j, 10);
    assert(!net_connected(j) && !net_stopped(j));
    raw_send(&r, Good, sizeof Good);
    pump_joiner(j, 500);
    assert(net_connected(j) && net_delay(j) == 3 && net_episode(j) == 2);
    raw_close(j, &r);
}

/* REJECT has the same layout in every version, so this one can still say why. */
static void test_an_older_netplay_host_turns_this_one_away(void)
{
    static const char Reject[] = "\4RODAthe host has netplay version 1, this one has 2";
    raw r;
    net *j = raw_joined(&r);
    raw_send(&r, Reject, sizeof Reject - 1);
    pump_joiner(j, 500);
    assert(net_stopped(j) && !strcmp(net_stopped(j), Reject + 5));
    raw_close(j, &r);
}

/* Measured on loopback, the delay is the least there is, on both. */
static void test_the_joiner_learns_the_measured_delay(void)
{
    net *h = host_a_game(NET_AUTO_DELAY), *j = join_a_game(LOCAL, BUILD);
    uint64_t from = Ms;
    for (; !both_connected(h, j) && Ms - from < 3000; Ms += 5)
        net_pump(h, Ms), net_pump(j, Ms), nap();
    assert(both_connected(h, j) && Ms - from >= 2000); /* after the probe */
    uint32_t median, p95;
    assert(net_ping(h, &median, &p95) && p95 < 36);
    assert(net_delay(h) == 2 && net_delay(j) == 2);
    close_both(h, j);
}

static net *Waiting;
static uint32_t WaitFrame;
static bool arrived(net *h, net *j)
{
    (void)h, (void)j;
    uint8_t out[2];
    return net_inputs(Waiting, WaitFrame, out);
}

/* Both see the same two inputs for every frame: the netplay host's first, 0 up to the delay, and
   each machine's own the delay after it queued it. */
static void test_both_play_the_same_inputs(const char *drop)
{
    net *h, *j;
    set_drop(drop);
    pair(&h, &j, 2);
    set_drop("0");
    for (uint32_t f = 1; f <= 200; f++) {
        assert(net_local(h, f, (uint8_t)(f & 0x3F)) && !net_local(h, f, 0)); /* once a frame */
        assert(net_local(j, f, (uint8_t)(~f & 0x3F)));
        uint8_t ho[2], jo[2];
        Waiting = h, WaitFrame = f;
        assert(pump_until(h, j, arrived));
        Waiting = j;
        assert(pump_until(h, j, arrived));
        assert(net_inputs(h, f, ho) && net_inputs(j, f, jo));
        assert(!memcmp(ho, jo, sizeof ho));
        assert(ho[0] == (f <= 2 ? 0 : (f - 2) & 0x3F));
        assert(ho[1] == (f <= 2 ? 0 : ~(f - 2) & 0x3F));
    }
    close_both(h, j);
}

/* Pumps both for about 30 ms of real time. */
static void pump_a_while(net *h, net *j)
{
    for (int i = 0; i < 30; i++, Ms += 5)
        net_pump(h, Ms), net_pump(j, Ms), nap();
}

/* A machine that hasn't queued its input for a frame holds the other one there. */
static void test_a_missing_input_stalls(void)
{
    net *h, *j;
    uint8_t out[2];
    pair(&h, &j, 1);
    pump_a_while(h, j);
    assert(net_inputs(h, 1, out)); /* up to the delay there's no wait */
    assert(net_local(h, 1, 0));    /* the joiner never queues frame 2's */
    pump_a_while(h, j);
    assert(!net_inputs(h, 2, out));
    assert(!net_inputs(j, 2, out)); /* it hasn't its own either */
    close_both(h, j);
}

/* The same hash plays on, one that only one machine has taken isn't compared, and a difference
   stops both, with the frame. */
static void test_other_ram_is_a_desync_on_both(void)
{
    static uint8_t ram[4096], other[4096];
    other[1234] = 1;
    net *h, *j;
    pair(&h, &j, 2);
    net_hash(h, 50, ram, sizeof ram);
    net_hash(j, 50, ram, sizeof ram);
    pump_a_while(h, j);
    assert(!net_stopped(h) && !net_stopped(j));
    net_hash(h, 100, ram, sizeof ram); /* the joiner's isn't in */
    pump_a_while(h, j);
    assert(!net_stopped(h) && !net_stopped(j));
    net_hash(j, 100, other, sizeof other);
    assert(pump_until(h, j, both_stopped));
    assert(!strcmp(net_stopped(h), "the two games drifted apart by frame 100"));
    assert(!strcmp(net_stopped(j), "the two games drifted apart by frame 100"));
    close_both(h, j);
}

/* The one that notices first closes at once, and the other still hears why: it can't compare any
   more. */
static void test_a_desync_reaches_the_other_one_in_the_goodbye(void)
{
    raw r;
    net *h = raw_pair(&r, 2);
    raw_send(&r, "\5\0\0\0\x96", 5);
    for (int i = 0; i < 100 && !net_stopped(h); i++, Ms++)
        net_pump(h, Ms), nap();
    assert(net_stopped(h));
    assert(!strcmp(net_stopped(h), "the two games drifted apart by frame 150"));
    raw_close(h, &r);

    h = raw_pair(&r, 2);
    net_hash(h, 150, (const uint8_t *)"a", 1);
    uint8_t in[18] = {3, 0, 0, 0, 3, 0, 0, 0, 3, 0, 0, 0, 150, 1, 2, 3, 4, 0};
    raw_send(&r, in, sizeof in);
    assert(host_sends(h, &r, "\5\0\0\0\x96", 5, 5));
    raw_close(h, &r);
}

/* REJECT is u8 4, the magic, then the reason. A HELLO of another build gets one each time, and the
   netplay host waits on. */
static void test_another_build_is_turned_away_with_the_reason(void)
{
    net *h = host_a_game(2);
    raw r = raw_open(0);
    const char *why = host_rejects(h, &r, "\1RODA\1" BUILD, 9);
    assert(why && !strcmp(why, "the host has netplay version 2, this one has 1"));
    assert((why = host_rejects(h, &r, "\1RODA\3" BUILD, 9)));
    assert(!strcmp(why, "the host has netplay version 2, this one has 3"));
    assert((why = host_rejects(h, &r,
                               "\1RODA\2"
                               "1.3",
                               9)));
    assert(!strcmp(why, "the host has version 1.2, this one is 1.3"));
    assert((why = host_rejects(h, &r, "\1RODA\2" BUILD " pace", 14)));
    assert(!strcmp(why, "the host has version 1.2, this one is 1.2 pace"));
    assert(!net_connected(h) && !net_stopped(h));
    raw_hello(&r);
    assert(host_is_ready(h, &r, 2));
    raw_close(h, &r);

    h = host_a_game(2);
    net *j = join_a_game(LOCAL, BUILD " pace");
    assert(pump_until(h, j, joiner_stopped));
    assert(!strcmp(net_stopped(j), "the host has version 1.2, this one is 1.2 pace"));
    assert(!net_connected(j) && !net_connected(h) && !net_stopped(h));
    close_both(h, j);
}

/* The Amiga port's is RODL. */
static void test_the_amiga_port_gets_no_answer(void)
{
    net *h = host_a_game(2);
    raw r = raw_open(0);
    char hello[38] = "\1RODL\4";
    assert(!host_rejects(h, &r, hello, sizeof hello));
    assert(!host_rejects(h, &r, "\1ROD", 4)); /* too short for a magic */
    assert(!net_connected(h));
    raw_close(h, &r);
}

/* A machine that goes quiet, without a BYE, is gone after NET_LEFT_MS. */
static void test_silence_ends_the_session(void)
{
    net *h, *j;
    pair(&h, &j, 2);
    pump_a_while(h, j);
    for (int i = 0; i < 5; i++) /* what the joiner sent is in */
        net_pump(h, Ms), nap();
    net_pump(h, Ms + 4990); /* the joiner isn't pumped any more */
    assert(!net_stopped(h));
    net_pump(h, Ms + 5000);
    assert(net_stopped(h));
    assert(!strcmp(net_stopped(h), "nothing heard from the other player for 5 seconds"));
    close_both(h, j);
}

static void test_a_joiner_without_a_host_gives_up(void)
{
    net *j = join_a_game("127.0.0.1:47778", BUILD);
    net_pump(j, Ms);
    net_pump(j, Ms + 4999);
    assert(!net_stopped(j));
    net_pump(j, Ms + 5000);
    assert(net_stopped(j) && !strcmp(net_stopped(j), "no answer from the host"));
    net_close(j);
}

/* The other one stops at once, not NET_LEFT_MS on. */
static void test_closing_says_goodbye(void)
{
    net *h, *j;
    pair(&h, &j, 2);
    net_close(j);
    for (int i = 0; i < 100 && !net_stopped(h); i++, Ms++)
        net_pump(h, Ms), nap();
    assert(net_stopped(h) && !strcmp(net_stopped(h), "the other player left"));
    net_close(h);
}

static void test_what_cannot_be_opened_says_why(void)
{
    net *h = host_a_game(2);
    assert(!net_host(PORT, 2, EPISODE, BUILD, Err));
    assert(!strcmp(Err, "UDP port 47777 is taken"));
    net_close(h);
    net_close(host_a_game(2)); /* it's free again */
    assert(!net_host(PORT, 31, EPISODE, BUILD, Err));
    assert(!strcmp(Err, "the delay has to be 1 to 30 frames"));
    assert(!net_join("rodland.invalid", BUILD, Err)); /* RFC 6761: never there */
    assert(!strcmp(Err, "no address found for rodland.invalid"));
    assert(!net_join("127.0.0.1:65536", BUILD, Err));
    assert(!strcmp(Err, "the port has to be 1 to 65535"));
    assert(!net_join("[::1", BUILD, Err));
    assert(!strcmp(Err, "no address found for [::1"));
}

/* Half the 95th percentile, in frames of 17.796 ms rounded up, plus 1, from 2 to 30. */
static void test_the_delay_comes_from_the_ping(void)
{
    static const struct {
        uint32_t rtt;
        int delay;
    } Pings[] = {{0, 2},     {8, 2},    {35, 2},  {36, 3},
                 {71, 3},    {72, 4},   {281, 9}, /* 140.5 ms is 7.9 frames */
                 {1032, 30}, {5000, 30}};
    uint32_t rtt[100], median, p95;
    for (int p = 0; p < (int)(sizeof Pings / sizeof *Pings); p++) {
        for (int i = 0; i < 100; i++)
            rtt[i] = Pings[p].rtt;
        assert(net_pick_delay(rtt, 100, &median, &p95) == Pings[p].delay);
        assert(median == Pings[p].rtt && p95 == Pings[p].rtt);
    }
    for (int i = 0; i < 100; i++) /* 0 to 198, out of order */
        rtt[i] = (uint32_t)(i * 37 % 100) * 2;
    assert(net_pick_delay(rtt, 100, &median, &p95) == 7 && median == 100 && p95 == 188);
    assert(net_pick_delay(rtt, 0, &median, &p95) == 3);
}

static void split(const char *address, const char *host, const char *port)
{
    char h[NET_ADDRESS_LEN], p[NET_PORT_LEN];
    assert(net_split_address(address, h, p));
    assert(!strcmp(h, host) && !strcmp(p, port));
}

/* More than one colon outside brackets is a bare IPv6 address, all of it the host. */
static void test_an_address_splits_into_host_and_port(void)
{
    char h[NET_ADDRESS_LEN], p[NET_PORT_LEN];
    split("192.168.1.20:7800", "192.168.1.20", "7800");
    split("[2001:db8::20]:7800", "2001:db8::20", "7800");
    split("[::1]", "::1", "");
    split("2001:db8::20", "2001:db8::20", "");
    split("fe80::1%en0", "fe80::1%en0", "");
    split("rodland.example", "rodland.example", "");
    split("", "", "");
    assert(!net_split_address("[::1", h, p));
    assert(!net_split_address("[::1]7800", h, p));
}

static void test_a_port_is_1_to_65535(void)
{
    assert(net_port("1") == 1 && net_port("7777") == 7777 && net_port("65535") == 65535);
    assert(!net_port("0") && !net_port("65536") && !net_port("") && !net_port("077777"));
    assert(!net_port("12a") && !net_port("-1") && !net_port(" 1") && !net_port("4294967297"));
}

/* What the launch screen says of a field that cannot be right, before anything is opened. Whether
   there is such an address is only known once it is looked up. */
static void test_a_host_or_port_that_cannot_be_right_says_why(void)
{
    static const char *const Good[] = {"rodland.example", "zzz-1.example", "192.168.1.20",  "::1",
                                       "2001:DB8::20",    "fe80::1%en0",   "fe80::1%br-lan"},
                             *const Ports[] = {"", "0", "65536", "077777", "12a"};
    for (size_t i = 0; i < sizeof Good / sizeof *Good; i++)
        assert(!net_check_host(Good[i]));
    assert(!strcmp(net_check_host(""), "the host address is missing"));
    assert(!strcmp(net_check_host("rodland.example:7800"), "not a host name or IP address"));
    assert(!strcmp(net_check_host("rod%land"), "not a host name or IP address"));
    assert(!strcmp(net_check_host("fe80::1-2"), "not an IPv6 address"));
    assert(!strcmp(net_check_host("fe80::1%en_0"), "not an IPv6 address"));
    assert(!strcmp(net_check_host("rod:land:example"), "not an IPv6 address"));
    assert(!net_check_port("1") && !net_check_port("7777") && !net_check_port("65535"));
    for (size_t i = 0; i < sizeof Ports / sizeof *Ports; i++)
        assert(!strcmp(net_check_port(Ports[i]), "the port has to be 1 to 65535"));
}

int main(void)
{
    test_the_delay_comes_from_the_ping();
    test_an_address_splits_into_host_and_port();
    test_a_port_is_1_to_65535();
    test_a_host_or_port_that_cannot_be_right_says_why();
    test_the_joiner_learns_a_set_delay();
    test_the_joiner_learns_the_episode();
    test_an_invalid_ready_connects_nothing();
    test_an_older_netplay_host_turns_this_one_away();
    test_they_connect_over_ipv6();
    test_the_joiner_learns_the_measured_delay();
    test_both_play_the_same_inputs("0");
    test_both_play_the_same_inputs("20"); /* a fifth of each side's packets lost */
    test_a_missing_input_stalls();
    test_the_wire_format();
    test_the_auto_delay_handshake();
    test_duplicate_and_stale_inputs_are_dropped();
    test_64_inputs_a_packet_and_the_rings_wrap();
    test_drop_all_answers_nothing();
    test_input_carries_the_latest_hash();
    test_other_ram_is_a_desync_on_both();
    test_a_desync_reaches_the_other_one_in_the_goodbye();
    test_another_build_is_turned_away_with_the_reason();
    test_the_amiga_port_gets_no_answer();
    test_silence_ends_the_session();
    test_a_joiner_without_a_host_gives_up();
    test_closing_says_goodbye();
    test_what_cannot_be_opened_says_why();
    puts("net: ok");
    return 0;
}
