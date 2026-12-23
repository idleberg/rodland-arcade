/* The main program's side of the sound handshake (docs/research/sound-program.md).
   Charges as in game.c. */
#include "game.h"
#include "mem.h"

#define SOUND_ECHO 0x0F301Eu
#define SOUND_MUSIC 0x0F3020u /* the music's code, in group 0 */
#define COIN_SOUND 0x41Fu

/* Sends code and polls for its echo, tries - 1 times at most, blocks from
   blk: the pass's count, then the poll. True if the echo came. */
static bool handshake(uint32_t blk, unsigned poll, unsigned count_c, uint32_t code, unsigned tries)
{
    for (;;) {
        charge(blk, count_c);
        if (!--tries)
            return false;
        charge(blk + poll, 2 + 82);
        wr16(VREG_SOUND_LATCH, rd16(code));
        wr16(SOUND_ECHO, sound_echo());
        if (rd16(SOUND_ECHO) == rd16(code))
            return true;
    }
}

/* Groups 2-4 each have a channel: a word for the code playing, then the ticks
   it's still held. While it's held, only a lower code replaces it. */
typedef struct {
    uint32_t chan;
    uint16_t group;
    /* blocks: the hold's tick, the request's group, what's playing (its group's
       number when nothing is), a new code against it and the jump to take it,
       a new code when nothing is, taking it, and the sending */
    uint32_t tick, match, playing, lower, take_lower, idle, take, send;
    unsigned tries;
} channel;

static const channel Channels[3] = {
    {0x0F3024, 0x200, 0x003A38, 0x003A46, 0x003A52, 0x003A5A, 0x003A60, 0x003A66, 0x003A6C,
     0x003BC8, 300},
    {0x0F3028, 0x300, 0x003AB6, 0x003AC4, 0x003AD0, 0x003AFA, 0x003B00, 0x003B06, 0x003B0C,
     0x003C1A, 300},
    {0x0F302C, 0x400, 0x003B1E, 0x003B2C, 0x003B38, 0x003B40, 0x003B46, 0x003B4C, 0x003B52,
     0x003C6C, 400},
};

/* A channel's code to the sound CPU, or once its hold has run out, its
   group's number, which frees the group, without waiting for the echo. */
static void channel_send(const channel *c)
{
    charge(c->send, 22);
    if (rd16(c->chan + 2)) {
        charge(c->send + 0x08, 2 + 8);
        if (handshake(c->send + 0x0C, 6, 14, c->chan, c->tries))
            charge(c->send + 0x2C, -2 + 10);
    } else {
        charge(c->send + 0x32, 68);
        wr16(VREG_SOUND_LATCH, c->group);
        wr16(c->chan, c->group);
        wr16(c->chan + 2, 0);
        wr16(SOUND_REQUEST, 0x600);
    }
    charge(c->send + 0x4C, 148);
}

/* Group 2 holds two ranges of codes for longer than the rest.
   extra: falling through to its first block. */
static uint16_t group2_hold(uint16_t code, unsigned extra)
{
    charge(0x003A6C, extra + 18);
    if (code >= 0x216) {
        charge(0x003A74, 2 + 18);
        if (code <= 0x21B) {
            charge(0x003A7C, 2 + 34);
            return 0x3C;
        }
    }
    charge(0x003A8A, 18);
    if (code >= 0x21F) {
        charge(0x003A92, 2 + 18);
        if (code <= 0x225) {
            charge(0x003A9A, 2 + 34);
            return 5;
        }
    }
    charge(0x003AA8, 24); /* it runs on into $3AB0's jump */
    return 3;
}

/* Offers the request to a channel. True if the channel had something to
   send, which ends sound_update. */
static bool channel_step(const channel *c, uint16_t group, uint16_t code)
{
    charge(c->tick, 38);
    uint16_t hold = (uint16_t)(rd16(c->chan + 2) - 1);
    wr16(c->chan + 2, hold);
    if (!hold) {
        channel_send(c);
        return true;
    }
    charge(c->match, 2 + 26);
    if (group != c->group)
        return false;
    charge(c->playing, 2 + 22);
    unsigned extra = 0; /* falling through to the block that takes the code */
    if (rd16(c->chan) == c->group) {
        charge(c->idle, 18);
        if (code == rd16(c->chan))
            return false;
        extra = 2;
    } else {
        unsigned fell = 2;
        if (group == 0x300) {
            charge(0x003AD8, 2 + 18);
            if (code == 0x329) {
                charge(0x003AEC, 34);
                hold = 0x14;
                goto take;
            }
            /* against $26 and $27, which no code in group 3 is */
            charge(0x003ADE, -2 + 18);
            charge(0x003AE4, -2 + 18);
            charge(0x003AEA, -2 + 10);
            fell = 0;
        }
        charge(c->lower, fell + 18);
        if ((int16_t)code >= (int16_t)rd16(c->chan))
            return false;
        charge(c->take_lower, 2 + 10);
    }
    if (group == 0x200)
        hold = group2_hold(code, extra);
    else {
        charge(c->take, extra + 34);
        hold = group == 0x300 ? 0xA : 0x1E;
    }
take:
    wr16(c->chan, code);
    wr16(c->chan + 2, hold);
    charge(group == 0x200 ? 0x003AB0 : group == 0x300 ? 0x003B18 : 0x003B60, 10);
    channel_send(c);
    return true;
}

/* $39EC, once a tick: SOUND_REQUEST to the sound CPU. Its high byte is the
   group. Group 0, the music, is sent again every tick. For the others, each
   channel in turn ticks its hold and is offered the request, until one has
   something to send. With SW1 7 off (no demo sounds), only the coin sounds
   while no game is on. */
void sound_update(void)
{
    charge(0x0039EC, 178);
    uint16_t request = rd16(SOUND_REQUEST);
    if (mem[IO_DSW] & 0x40) {
        charge(0x003A02, -2 + 18);
        if (request != COIN_SOUND) {
            charge(0x003A08, -2 + 26);
            if (!rd16(GAME_ACTIVE)) {
                charge(0x003A10, -2 + 12);
                request = 0;
            }
        }
    }
    charge(0x003A16, 34);
    uint16_t group = request & 0xFF00, code = request & 0xFFF;
    if (group) {
        for (int i = 0; i < 3; i++)
            if (channel_step(&Channels[i], group, code))
                return;
        charge(0x003B66, 148);
        return;
    }
    charge(0x003A26, 2 + 26);
    if (code != rd16(SOUND_MUSIC)) {
        charge(0x003A30, 2 + 18);
        wr16(SOUND_MUSIC, code);
    }
    charge(0x003B6C, 8);
    bool echoed = handshake(0x003B70, 8, 18, SOUND_MUSIC, 500);
    charge(0x003B92, (echoed ? -2 : 0) + 22);
    /* three codes are followed by freeing group 3 */
    bool frees = true;
    if (code == 0x07)
        charge(0x003B9A, 2 + 10);
    else {
        charge(0x003BA0, 22);
        if (code == 0x0F)
            charge(0x003BA8, 2 + 10);
        else {
            charge(0x003BAE, 22);
            frees = code == 0x11;
        }
    }
    if (frees) {
        charge(0x003BB6, (code == 0x11 ? 2 : 0) + 38);
        wr16(SOUND_REQUEST, 0x300);
        sound_update();
    }
    charge(0x003BC2, 148);
}
