/* The interrupts, and the wait for the frame. Only IRQ 2's does any work
   (docs/research/frame-scheduling.md). Charges as in game.c; an rte's are in
   the handler's last block. */
#include "game.h"
#include "mem.h"

#define SYSTEM_HELD 0x0F000Cu
#define CREDITS 0x0F0D62u
#define SOUND_REQUEST 0x0F0D64u
#define SERVICE_PENDING 0x0F0D68u
#define COIN_A_PENDING 0x0F0D6Cu
#define COIN_B_PENDING 0x0F0D70u
#define COIN_A_COINS 0x0F0D72u
#define COIN_A_CREDITS 0x0F0D74u
#define COIN_B_COINS 0x0F0D76u
#define COIN_B_CREDITS 0x0F0D78u
#define COINAGE_A_TABLE 0x0038CCu
#define COINAGE_B_TABLE 0x0038ECu
#define RNG 0x0F301Cu

/* $418, line 96 */
void irq1_handler(void)
{
    charge(0x000418, 20);
    irq1_nop();
    charge(0x00041E, 20);
}

/* $390C */
void irq1_nop(void) { charge(0x00390C, 16); }

/* $420, line 240: the flag wait_vblank waits for, then vblank. */
void irq2_handler(void)
{
    charge(0x000420, 40);
    wr16(VBLANK_FLAG, 0xFFFF);
    vblank();
    charge(0x00042E, 20);
}

/* $430, line 16 */
void irq3_handler(void) { charge(0x000430, 20); }

/* $390E: the scroll shadows to the registers, the palette jobs, coins and
   credits, the inputs, the random number and the bookkeeping timers. */
void vblank(void)
{
    static const uint32_t Shadow[9][2] = {
        {0x0F0018, 0x084200}, {0x0F001C, 0x084202}, {0x0F0012, 0x084204},
        {0x0F0020, 0x084208}, {0x0F0024, 0x08420A}, {0x0F0014, 0x08420C},
        {0x0F0028, 0x084008}, {0x0F002C, 0x08400A}, {0x0F0016, 0x08400C},
    };
    charge(0x00390E, 272);
    for (int i = 0; i < 9; i++)
        wr16(Shadow[i][1], rd16(Shadow[i][0]));
    palette_fade_step();
    charge(0x00396E, 20);
    palette_fade_out_step();
    charge(0x003974, 20);
    palette_upload();
    charge(0x00397A, 20);
    palette_blink_step();
    charge(0x003980, 20);
    palette_cycle_step();
    charge(0x003986, 20);
    coinage_read();
    charge(0x00398C, 20);
    coin_switches();
    charge(0x003992, 20);
    credits_update();
    charge(0x003998, 20);
    read_system_inputs();
    charge(0x00399E, 20);
    read_player_inputs();
    charge(0x0039A4, 18);
    rng_step();
    charge(0x0039A8, 48);
    bookkeeping_call(10);
    charge(0x0039B8, 36);
}

/* $71E: clears the flag on entry, so a frame that came before is dropped,
   then waits for IRQ 2 to set it. The service switch freezes the game here. */
void wait_vblank(void)
{
    charge(0x00071E, 20);
    wr16(VBLANK_FLAG, 0);
    for (;;) {
        charge(0x000724, 30);
        if (!(mem[IO_DSW] & 0x80))
            continue;
        charge(0x00072E, -2 + 26);
        if (rd16(VBLANK_FLAG))
            break;
    }
    charge(0x000736, -2 + 16);
}

/* $738: SYSTEM_HELD from SYSTEM once 6 reads in a row agree, active high,
   or 0 if 10 tries don't get there. The original also returns that in the
   carry, which vblank ignores. */
void read_system_inputs(void)
{
    charge(0x000738, 84);
    uint16_t last = rd16(IO_SYSTEM) | 0xFF1C;
    unsigned same = 0;
    for (int tries = 10; tries--;) {
        charge(0x00074C, 30);
        uint16_t now = rd16(IO_SYSTEM) | 0xFF1C;
        if (now == last) {
            charge(0x000758, 2 + 22);
            if (++same >= 6) {
                charge(0x00077C, 36);
                wr16(SYSTEM_HELD, (uint16_t)~last);
                charge(0x000788, 68);
                return;
            }
            charge(0x000762, 2 + 10);
        } else {
            charge(0x000766, 4);
            same = 0;
        }
        charge(0x000768, 14);
        last = now;
    }
    charge(0x00076E, 4 + 46);
    wr16(SYSTEM_HELD, 0);
    charge(0x000788, 68);
}

/* $6A4: each player's held buttons, active high, those pressed since the
   last vblank, and a copy of the held ones for the next: P1 at $F0000, P2 at
   $F0006. */
void read_player_inputs(void)
{
    charge(0x0006A4, 356);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t held = WORK_RAM + 6 * p;
        uint16_t now = (uint16_t)~rd16(IO_P1 + 2 * p) & 0xFF, last = rd16(held);
        wr16(held, now);
        wr16(held + 2, (last ^ now) & now);
        wr16(held + 4, now);
    }
}

/* $3868: free play forces 99 credits every frame. The coinage is latched
   from the DIPs while COIN_A_CREDITS is 0, which is the first IRQ 2. */
void coinage_read(void)
{
    charge(0x003868, 50);
    if (!(rd16(IO_DSW) & 0x700)) {
        charge(0x003878, -2 + 20);
        wr16(CREDITS, 0x99);
    }
    charge(0x003880, 26);
    if (!rd16(COIN_A_CREDITS)) {
        charge(0x003888, -2 + 192);
        uint32_t a = COINAGE_A_TABLE + (mem[IO_DSW] & 7u) * 4;
        uint32_t b = COINAGE_B_TABLE + (mem[IO_DSW] >> 3 & 7u) * 4;
        wr16(COIN_A_COINS, rd16(a));
        wr16(COIN_A_CREDITS, rd16(a + 2));
        wr16(COIN_B_COINS, rd16(b));
        wr16(COIN_B_CREDITS, rd16(b + 2));
    }
    charge(0x0038C6, 36);
}

/* $3714: counts a coin when its switch is let go: SYSTEM bits 5 (service
   coin), 6 and 7, each with a held flag and a pending count, 4 bytes apart
   from $F0D66. Each requests the coin sound. */
void coin_switches(void)
{
    static const uint32_t Blk[3][4] = {{0x003714, 0x003726, 0x003732, 0x00373C},
                                       {0x003750, 0x00375E, 0x00376A, 0x003774},
                                       {0x003788, 0x003796, 0x0037A2, 0x0037AC}};
    for (unsigned k = 0; k < 3; k++) {
        uint32_t held = 0x0F0D66 + 4 * k, count = held + 2;
        charge(Blk[k][0], k ? 36 : 60);
        if (!(rd16(IO_SYSTEM) >> (5 + k) & 1)) {
            charge(Blk[k][1], 2 + 30);
            wr16(held, 1);
            continue;
        }
        charge(Blk[k][2], 26);
        if (rd16(held)) {
            charge(Blk[k][3], 2 + 60);
            wr16(held, 0);
            wr16(SOUND_REQUEST, 0x41F);
            wr16(count, (uint16_t)(rd16(count) + 1));
        }
    }
    charge(0x0037C0, 44);
}

/* abcd with X clear, as Musashi does it: the BCD sum of two bytes. */
static uint8_t abcd(unsigned src, unsigned dst)
{
    unsigned sum = (src & 15) + (dst & 15);
    if (sum > 9)
        sum += 6;
    sum += (src & 0xF0) + (dst & 0xF0);
    if (sum > 0x99)
        sum -= 0xA0;
    return (uint8_t)sum;
}

/* credits_update's coin A or B: one ratio's coins off the pending count and
   its credits on, BCD, while credits are below 99. Blocks from blk. */
static uint16_t coin_credit(uint32_t blk, uint32_t pending, uint16_t coins, uint16_t per,
                            uint16_t credits)
{
    if (coins > rd16(pending))
        return credits;
    charge(blk, 2 + 38);
    wr16(pending, (uint16_t)(rd16(pending) - coins));
    if (credits >= 0x99)
        return credits;
    charge(blk + 14, 2 + 26);
    return (uint16_t)((credits & 0xFF00) | abcd(per, credits));
}

/* $37C6: service coins straight onto CREDITS, then one ratio's worth of each
   coin switch, once the coinage is latched. */
void credits_update(void)
{
    charge(0x0037C6, 86);
    if (!(rd16(COIN_A_COINS) | rd16(COIN_A_CREDITS))) {
        charge(0x003862, 60);
        return;
    }
    charge(0x0037DC, 2 + 50);
    uint16_t credits = rd16(CREDITS);
    if (credits < 0x99) {
        charge(0x0037F0, 2 + 62);
        wr16(CREDITS, (uint16_t)((credits & 0xFF00) | abcd(rd16(SERVICE_PENDING), credits)));
        wr16(SERVICE_PENDING, 0);
    }
    charge(0x003802, 74);
    credits = coin_credit(0x00381E, COIN_A_PENDING, rd16(COIN_A_COINS), rd16(COIN_A_CREDITS),
                          rd16(CREDITS));
    charge(0x003832, 58);
    credits = coin_credit(0x003848, COIN_B_PENDING, rd16(COIN_B_COINS), rd16(COIN_B_CREDITS),
                          credits);
    charge(0x00385C, 16);
    wr16(CREDITS, credits);
    charge(0x003862, 60);
}

/* $39BE */
void rng_step(void)
{
    charge(0x0039BE, 40);
    wr16(RNG, (uint16_t)(rd16(RNG) + 0x156F));
}

/* $130A: runs bookkeeping service n (0-16) through the table at $132A. Only
   the two that boot and vblank call are translated: the rest go to the
   original, without the caller's registers. */
void bookkeeping_call(unsigned service)
{
    charge(0x00130A, 154);
    charge(0x001316, 2 + 40);
    charge(0x001322, 16);
    switch (service) {
    case 0:
        bookkeeping_clear();
        break;
    case 10:
        bookkeeping_tick();
        break;
    default:
        call_original(rd32(0x00132A + 4 * service));
    }
    charge(0x001324, 156);
}

/* $136E, service 0: clears the bookkeeping, $F22C2-$F2FE5. */
void bookkeeping_clear(void)
{
    charge(0x00136E, 28);
    for (uint32_t a = 0x0F22C2;; a += 2) {
        charge(0x00137C, 16);
        if (a >= 0x0F2FE6)
            break;
        charge(0x001382, 2 + 18);
        wr16(a, 0);
    }
    charge(0x001386, 16);
}

/* $1B2C, service 10: ticks the two vblank counters at $F22CE and $F22D2,
   each while its enable word ($F22D6, $F22D8) is set. */
void bookkeeping_tick(void)
{
    for (uint32_t i = 0; i < 2; i++) {
        charge(0x001B2C + 0x10 * i, 26);
        if (rd16(0x0F22D6 + 2 * i)) {
            charge(0x001B36 + 0x10 * i, 2 + 28);
            wr32(0x0F22CE + 4 * i, rd32(0x0F22CE + 4 * i) + 1);
        }
    }
    charge(0x001B4C, 16);
}
