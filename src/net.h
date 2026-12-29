#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Netplay's transport (ADR 0014): two machines in lockstep over UDP. The netplay host is player 1
   and the joiner player 2. At each frame a machine queues its own input for that frame + the
   delay, and goes on once both players' inputs for the frame are in, so both games get the same
   ones. No SDL: the caller passes the clock in.

   Wire format, big-endian, one datagram each:
     HELLO  u8 1, u32 magic, u8 version, char build[]        joiner, every 100 ms
     READY  u8 2, u32 magic, u8 version, u8 delay,           netplay host, once the delay is set,
            u8 episode                                       and to each valid HELLO from then on
     INPUT  u8 3, u32 next, u32 first, u32 hash_frame, u32 hash, u8 n, n x u8 input
     REJECT u8 4, u32 magic, char reason[]                   netplay host, to each HELLO of another
                                                             build; this layout in every version
     BYE    u8 5, u32 frame                                  a few, by a machine that leaves
     PING   u8 6, u32 ms                                     netplay host, every 20 ms for 2 s after
                                                             the first valid HELLO (the probe),
                                                             unless the delay was given
     PONG   u8 7, u32 ms                                     joiner, the PING's ms, at once
   A HELLO with another magic gets no answer: it's not this port's.
   next: the frame the sender needs from us next (all before it are in).
   first..first+n-1: every input of the sender's that the receiver hasn't acked.
   hash: the FNV-1a of the sender's RAM at hash_frame, its latest multiple of NET_HASH_EVERY (0:
   none yet). Two machines with other hashes for the same frame play two different games from
   there: a desync. The one that sees it first says so in its BYE's frame, which is 0 otherwise.
   The receiver keeps only the input for its next frame, so a duplicate, a stale one or one past a
   gap is dropped, and next only grows in order.

   RODLAND_NET_DROP=<percent> drops that share of outgoing packets, for testing.

   ponytail: the two clocks aren't kept in step; one that runs fast just stalls now and then. Add
   a GGPO-style slowdown by frame advantage if that shows.
   ponytail: the netplay host answers from the address its system picks. With several, as IPv6 has,
   that may not be the one the joiner sends to, and then it gets no answer. IPV6_PKTINFO and
   IP_PKTINFO would answer from the same one.
   ponytail: no NAT traversal: over IPv4, forward the port or use a VPN. UDP hole punching needs a
   server to meet at. */

#define NET_PORT 7777
#define NET_ADDRESS_LEN 256 /* an address's host, with its NUL; longer ones are cut */
#define NET_PORT_LEN 8      /* a port's text, likewise */
#define NET_BUILD_LEN 32    /* a build's name, likewise */
#define NET_ERR_LEN 160
#define NET_AUTO_DELAY 0   /* net_host: measure the ping and pick the delay */
#define NET_DELAY 3        /* frames: what it picks if no ping came back */
#define NET_MAX_DELAY 30   /* frames; keeps the unacked inputs under a packet's 64 */
#define NET_FRAME_US 17796 /* 106,778 cycles at 6 MHz */
#define NET_HASH_EVERY 50  /* frames; more than the machines can be apart (NET_MAX_DELAY) */
#define NET_LEFT_MS 5000   /* a machine this long silent is gone */

typedef struct net net;

/* NULL with the reason in err. The netplay host binds port, for IPv6 and IPv4, or IPv4 alone on a
   machine without IPv6. The joiner sends to address: a name or an IPv4 address, "host:port",
   "[ipv6]", "[ipv6]:port", or a bare IPv6 address such as "fe80::1%en0". Looking up a name can
   take seconds. build: the program's name for itself, which has to be the same on both.
   delay: 1 to NET_MAX_DELAY frames, or NET_AUTO_DELAY. episode: 1 or 2, for both machines. */
net *net_host(uint16_t port, int delay, int episode, const char *build, char err[NET_ERR_LEN]);
net *net_join(const char *address, const char *build, char err[NET_ERR_LEN]);
/* Leaves: a few BYEs, so the other machine stops at once, if this one was still in. n may be
   NULL. */
void net_close(net *n);

/* An address as net_join reads it: the host, without brackets, and the port's text, "" if there's
   none. False for a "[" without its "]", or for anything but ":port" after that. */
bool net_split_address(const char *address, char host[NET_ADDRESS_LEN], char port[NET_PORT_LEN]);
/* A port's text as a number, or 0 if it isn't 1 to 65535. */
uint16_t net_port(const char *text);
/* Why a host, as net_split_address gives it, or a port's text can't be right, or NULL. Whether
   there is such a host is only known once net_join looks it up. */
const char *net_check_host(const char *host);
const char *net_check_port(const char *port);

/* Takes in all that has come and sends what's due. ms: a monotonic clock. */
void net_pump(net *n, uint64_t ms);
/* The two have found each other, and the delay is set. */
bool net_connected(const net *n);
/* Why the session ended, or NULL while it hasn't. A netplay host waits for its joiner for as long
   as it takes. Once ended, net_pump does nothing. */
const char *net_stopped(const net *n);
int net_delay(const net *n);
/* The netplay host's, which both play. The joiner has it once they're connected. */
int net_episode(const net *n);
/* The ping's median and 95th percentile, in ms. False if this machine hasn't measured it. */
bool net_ping(const net *n, uint32_t *median, uint32_t *p95);

/* Frames count from 1. Queues this machine's input for frame + the delay: true if that's new,
   false if it was queued already. */
bool net_local(net *n, uint32_t frame, uint8_t input);
/* Both players' inputs for a frame, the netplay host's first. False while the other machine's
   hasn't come. Up to the delay they're 0. */
bool net_inputs(const net *n, uint32_t frame, uint8_t out[2]);
/* This machine's RAM at a frame, a multiple of NET_HASH_EVERY, to compare with the other's. */
void net_hash(net *n, uint32_t frame, const uint8_t *ram, size_t len);

/* The delay for so many round trips, in ms, which it sorts: half the 95th percentile in frames,
   rounded up, plus 1, and from 2 to NET_MAX_DELAY; NET_DELAY if there are none. Also gives the
   median and the 95th percentile. */
int net_pick_delay(uint32_t *rtt_ms, int count, uint32_t *median, uint32_t *p95);

#endif
