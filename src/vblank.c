/* The interrupts, and the wait for the frame. Only IRQ 2's does any work
   (docs/research/frame-scheduling.md). Charges as in game.c; an rte's are in
   the handler's last block. */
#include "game.h"
#include "mem.h"

#define SERVICE_PENDING 0x0F0D68u
#define COIN_A_PENDING 0x0F0D6Cu
#define COIN_B_PENDING 0x0F0D70u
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
    /* Not the tank's, which can't be hit while it fades. The end of a fade clears FADE_FROM. */
    int steps = FastTransition && !rd16(FADE_FROM) ? 2 : 1;
    for (int i = 0; i < steps; i++)
        palette_fade_step();
    charge(0x00396E, 20);
    for (int i = 0; i < steps; i++)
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
    if (FastTransition && Unplayed && Unplayed++ % 2 == 0)
        return;
    charge(0x00071E, 20);
    wr16(VBLANK_FLAG, 0);
    InTick = false; /* only now, or a tick that was held would drop the frame it was held for */
    for (;;) {
        charge(0x000724, 30);
        if (!(mem[IO_DSW] & 0x80))
            continue;
        charge(0x00072E, -2 + 26);
        if (rd16(VBLANK_FLAG))
            break;
    }
    charge(0x000736, -2 + 16);
    InTick = true;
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
uint8_t abcd(unsigned src, unsigned dst)
{
    unsigned sum = (src & 15) + (dst & 15);
    if (sum > 9)
        sum += 6;
    sum += (src & 0xF0) + (dst & 0xF0);
    if (sum > 0x99)
        sum -= 0xA0;
    return (uint8_t)sum;
}

/* One fewer: sbcd, on the low byte alone. */
void credits_take(void)
{
    uint16_t credits = rd16(CREDITS);
    wr16(CREDITS, (credits & 0xFF00) | ((credits - (credits & 15 ? 1 : 7)) & 0xFF));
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
    credits =
        coin_credit(0x003848, COIN_B_PENDING, rd16(COIN_B_COINS), rd16(COIN_B_CREDITS), credits);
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

/* What the bookkeeping has on the games played: a score, the minutes it took and the
   round it ended in, as a long, a long and a word. */
#define GAME_LAST 0x0F22C2u /* the one just over; its time comes in frames */
#define GAME_BEST 0x0F22DAu
#define GAME_WORST 0x0F22E4u
#define GAME_LONGEST 0x0F22EEu /* minutes */
#define ITEMS_1 0x0F22F2u      /* these two and GAMES_TWO are shown, but nothing counts them */
#define ITEMS_2 0x0F22F4u
#define EXTRAS_WON 0x0F22F6u
#define GAMES_CONTINUED 0x0F22F8u
#define GAMES_TWO 0x0F22FAu
#define COINS_USED 0x0F22FCu
#define GAME_LIST 0x0F22FEu /* best first, each in 8 bytes: the minutes in a word */
#define GAME_LIST_COUNT 0x0F2F7Eu
#define GAME_LIST_MAX 400
#define SCORE_COUNTS 0x0F2F86u /* the games by score, 16 words... */
#define TIME_COUNTS 0x0F2FA6u  /* ...by minutes... */
#define ROUND_COUNTS 0x0F2FC4u /* ...and by round, those past 16 with it */
#define PLAY_TIME 0x0F22CEu    /* a long a player, in frames */
#define PLAY_TIME_ON 0x0F22D6u /* a word a player */
#define FRAMES_A_MINUTE 3371u

static int order(uint32_t a, uint32_t b) { return (a > b) - (a < b); }

/* The last game against the one at a: by score, then time, then round, with what's
   after the first compare at blk. tie: it took the rounds to tell. */
static int game_order(uint32_t blk, uint32_t a, bool *tie)
{
    *tie = false;
    int o = order(rd32(GAME_LAST), rd32(a));
    if (o > 0)
        return o;
    charge(blk, 2 + 10);
    if (o)
        return o;
    charge(blk + 0x04, 2 + 52);
    o = order(rd32(GAME_LAST + 4), rd32(a + 4));
    if (o > 0)
        return o;
    charge(blk + 0x14, 2 + 10);
    if (o)
        return o;
    charge(blk + 0x18, 2 + 42);
    *tie = true;
    return order(rd16(GAME_LAST + 8), rd16(a + 8));
}

static void game_keep(uint32_t blk, uint32_t a, unsigned extra)
{
    charge(blk, extra + 100);
    for (uint32_t i = 0; i < 10; i += 2)
        wr16(a + i, rd16(GAME_LAST + i));
}

/* Counts v at counts, by the first of 15 limits it's below or past them all. The
   limits' loop is at blk, and after it comes a block of done_c. */
static void game_count(uint32_t blk, unsigned done_c, uint32_t limits, uint32_t v, uint32_t counts)
{
    unsigned extra = 4;
    uint32_t i = 0;
    for (; i < 15; i++) {
        charge(blk, 24);
        if (v < rd32(limits + 4 * i)) {
            extra = 0;
            break;
        }
        charge(blk + 6, 2 + 14);
    }
    charge(blk + 12, extra + done_c);
    add16(counts + 2 * i, 1);
}

/* $13A6, service 4: a game is over. */
static void bookkeeping_game(void)
{
    bool tie;
    charge(0x0013A6, 416);
    wr32(GAME_LAST + 4, rd32(GAME_LAST + 4) / FRAMES_A_MINUTE);
    if (game_order(0x0013DC, GAME_BEST, &tie) > 0)
        game_keep(0x001404, GAME_BEST, tie ? 2 : 0);

    charge(0x001422, 30);
    bool any = rd32(GAME_WORST);
    for (uint32_t i = 0; i < 2 && !any; i++) { /* only half of the minutes */
        charge(0x00142C + 10 * i, 2 + 26);
        any = rd16(GAME_WORST + 4 + 4 * i);
    }
    tie = false;
    if (any)
        charge(0x001444, 52);
    else
        charge(0x001440, 2 + 10);
    if (!any || game_order(0x001454, GAME_WORST, &tie) < 0)
        game_keep(0x00147C, GAME_WORST, tie ? 2 : 0);

    uint32_t score = rd32(GAME_LAST), minutes = rd32(GAME_LAST + 4);
    uint16_t round = rd16(GAME_LAST + 8);
    charge(0x00149A, 52);
    if (minutes > rd32(GAME_LONGEST)) {
        charge(0x0014AA, 2 + 20);
        wr32(GAME_LONGEST, minutes);
    }
    charge(0x0014B0, 48);
    game_count(0x0014C4, 60, 0x001572, score, SCORE_COUNTS);
    game_count(0x0014E6, 44, 0x0015AE, minutes, TIME_COUNTS);
    uint32_t n = 16;
    for (;; n--) {
        charge(0x001502, 14);
        if (round >= n)
            break;
        charge(0x001508, 2 + 14);
        if (n == 1) /* round 0 counts as 1 */
            break;
        charge(0x00150E, 2 + 18);
    }
    charge(0x001512, 96);
    add16(ROUND_COUNTS + 2 * n, 1);

    uint32_t rest = minutes << 16 | round, at = GAME_LIST, end = GAME_LIST_COUNT;
    for (;; at += 8) {
        charge(0x001534, 16);
        if (at >= end) {
            charge(0x001570, 16);
            return;
        }
        charge(0x00153A, 2 + 24);
        int o = order(score, rd32(at));
        if (o > 0)
            break;
        charge(0x001540, 2 + 10);
        if (!o) {
            charge(0x001544, 2 + 28);
            if (rest >= rd32(at + 4))
                break;
        }
        charge(0x00154C, (o ? 0 : 2) + 14);
    }
    charge(0x001550, 12);
    uint32_t from = end - 8;
    do {
        charge(0x001554, 38);
        from -= 4;
        wr32(from + 8, rd32(from));
    } while (from > at);
    charge(0x00155A, -2 + 54);
    wr32(at, score);
    wr32(at + 4, rest);
    if (rd16(GAME_LIST_COUNT) < GAME_LIST_MAX) {
        charge(0x00156A, 2 + 20);
        add16(GAME_LIST_COUNT, 1);
    }
    charge(0x001570, 16);
}

/* $1388, $139C, $15FE: one more. */
static void bookkeeping_count(uint32_t blk, uint32_t count)
{
    charge(blk, 40);
    add16(count, 1);
}

/* $1B4E and on: a player's time played from 0 again, running, or stopped. */
static void bookkeeping_timer(uint32_t p, unsigned what)
{
    static const uint8_t At[3] = {0, 8, 0x12};
    charge(0x001B4E + 0x1A * p + At[what], what ? 36 : 44);
    if (what)
        wr16(PLAY_TIME_ON + 2 * p, what == 1 ? 0xFFFF : 0);
    else
        wr32(PLAY_TIME + 4 * p, 0);
}

/* The bookkeeping's screen, on scroll 3. Its texts and figures run along the map's columns,
   and the original can have them run along its rows, for a service that nothing calls. Its
   colour, at $F22CC, is always 0. Both are left out. */
#define LIST_TOP 0x0F2F80u  /* the first game shown of the list, from 0 */
#define LIST_HELD 0x0F2F82u /* the inputs as of the last look */
#define TEXT_ALONG_ROWS 0x0F2F84u
#define LIST_PAGE 25
#define NEXT_CHAR 0x40u
enum { HELD_DOWN = 4, HELD_UP = 8, HELD_1 = 0x10, HELD_2 = 0x20 };

/* $1B82: player 1's inputs, active high, once 7 readings in a row agree, or 0 if they don't. */
static uint16_t bookkeeping_inputs(void)
{
    charge(0x001B82, 36);
    uint16_t last = rd16(IO_P1) | 0xF000, held = 0;
    unsigned same = 0;
    int tries = 11;
    for (; tries; tries--) {
        charge(0x001B92, 30);
        uint16_t now = rd16(IO_P1) | 0xF000;
        if (now == last) {
            charge(0x001B9E, 2 + 22);
            if (++same >= 6)
                break;
            charge(0x001BA8, 2 + 10);
        } else {
            charge(0x001BAC, 4);
            same = 0;
        }
        charge(0x001BAE, 14);
        last = now;
    }
    if (tries) {
        charge(0x001BBE, 20);
        held = (uint16_t)~last;
    } else
        charge(0x001BB4, 4 + 30);
    charge(0x001BC4, 16);
    return held;
}

/* $1C8E: the palette's first bank to black, one layer on, and spaces all over it. */
static void text_screen_init(void)
{
    charge(0x001C8E, 24);
    for (uint32_t a = PALETTE_RAM; a < PALETTE_RAM + 0x200; a += 4) {
        charge(0x001C9A, 22);
        wr32(a, 0);
    }
    charge(0x001CA0, 4 + 52);
    wr16(VREG_ACTIVE_LAYERS, 4);
    for (uint32_t a = SCROLL3_RAM; a < SCROLL3_RAM + 0x800; a += 4) {
        charge(0x001CB8, 22);
        wr32(a, 0x00200020);
    }
    charge(0x001CBE, 4 + 36);
    wr16(VREG_SCROLL3 + 4, 0x10);
}

/* $1CE4: the text at src, up to its 0. Returns where the next one is. */
static uint32_t bookkeeping_text(uint32_t src, uint32_t x, uint32_t y)
{
    charge(0x001CE4, 64);
    for (uint32_t at = SCROLL3_RAM + NEXT_CHAR * x + 2 * y;; at += NEXT_CHAR) {
        uint8_t c = mem[src++];
        charge(0x001CF4, 18);
        if (!c)
            break;
        charge(0x001CFA, 2 + 58);
        wr16(at, c);
        charge(0x001D0E, -2 + 22);
    }
    charge(0x001D14, 16);
    return src;
}

/* $1CC8: the texts at src, each after its place, up to an $FF. */
static void bookkeeping_texts(uint32_t src)
{
    for (;;) {
        charge(0x001CC8, 26);
        if (mem[src] == 0xFF)
            break;
        charge(0x001CD2, 2 + 42);
        src = bookkeeping_text(src + 2, mem[src], mem[src + 1]);
        charge(0x001CE0, 10);
    }
    charge(0x001CE2, 16);
}

/* $1C64: v's last four digits. */
static uint16_t bcd4(uint16_t v)
{
    uint16_t bcd = 0;
    charge(0x001C64, 48);
    for (int i = 0; i < 16; i += 4, v /= 10) {
        charge(0x001C6C, 164);
        for (int bit = 0; bit < 4; bit++)
            charge(0x001C78, 26);
        charge(0x001C80, 4 + 14);
        bcd |= (uint16_t)(v % 10 << i);
    }
    charge(0x001C86, 4 + 64);
    return bcd;
}

/* $1BDC: the last n digits at `at`, with blanks for the zeros before them. */
static void bookkeeping_digits(uint32_t at, uint32_t bcd, unsigned n)
{
    charge(0x001BDC, 42);
    for (unsigned i = 0; i < n; i++)
        charge(0x001BEA, 54);
    charge(0x001BFA, 4 + 8);
    bool begun = false;
    for (; n--; at += NEXT_CHAR) {
        unsigned digit = bcd >> 4 * n & 0xF;
        charge(0x001BFE, 34);
        if (n) {
            charge(0x001C08, 2 + 14);
            begun |= digit != 0;
        }
        if (!n || begun) {
            charge(0x001C0E, (n ? 2 : 0) + 20);
            wr16(at, (uint16_t)(0x30 | digit));
        }
        charge(0x001C16, 38);
        charge(0x001C24, 2 + 12);
        charge(0x001C28, 10);
    }
    charge(0x001C2C, 4 + 16);
}

/* $1BC6: a score. */
static void bookkeeping_score(uint32_t at, uint32_t score)
{
    charge(0x001BC6, 14);
    bookkeeping_digits(at, score, 8);
}

/* $1BCC: a round. */
static void bookkeeping_round(uint32_t at, uint16_t v)
{
    charge(0x001BCC, 18);
    uint16_t bcd = bcd4(v);
    charge(0x001BD0, 14);
    bookkeeping_digits(at, bcd, 2);
}

/* $1BD6: a count. */
static void bookkeeping_number(uint32_t at, uint16_t v)
{
    charge(0x001BD6, 18);
    uint16_t bcd = bcd4(v);
    charge(0x001BDA, 4);
    bookkeeping_digits(at, bcd, 3);
}

/* $1862: one of the list's words. */
static void list_number(uint32_t at, uint16_t v)
{
    charge(0x001862, 18);
    uint16_t bcd = bcd4(v);
    charge(0x001866, 14);
    charge(0x00186E, 18);
    bookkeeping_digits(at, bcd, 4);
    charge(0x001872, 16);
}

/* $186C: one of its scores. */
static void list_score(uint32_t at, uint32_t score)
{
    charge(0x00186C, 4);
    charge(0x00186E, 18);
    bookkeeping_digits(at, score, 8);
    charge(0x001872, 16);
}

/* The page of totals: the best and the worst game, the longest one, what's been counted, and
   the games by score, time and round. */
static void bookkeeping_totals(void)
{
    charge(0x001608, 18);
    text_screen_init();
    charge(0x00160C, 66);
    wr16(TEXT_ALONG_ROWS, 0);
    bookkeeping_texts(0x001D16);

    charge(0x001622, 54);
    bookkeeping_score(0x0982C8, rd32(GAME_BEST));
    charge(0x001634, 50);
    bookkeeping_number(0x0985C8, rd16(GAME_BEST + 6));
    charge(0x001644, 46);
    bookkeeping_round(0x098708, rd16(GAME_BEST + 8));
    charge(0x001654, 50);
    bookkeeping_score(0x0982CA, rd32(GAME_WORST));
    charge(0x001664, 50);
    bookkeeping_number(0x0985CA, rd16(GAME_WORST + 6));
    charge(0x001674, 46);
    bookkeeping_round(0x09870A, rd16(GAME_WORST + 8));
    charge(0x001684, 50);
    bookkeeping_number(0x0982CE, rd16(GAME_LONGEST + 2));
    static const struct {
        uint32_t at, count;
    } Counts[6] = {{0x0986CE, ITEMS_1},         {0x0982D0, EXTRAS_WON}, {0x0986D0, ITEMS_2},
                   {0x0982D2, GAMES_CONTINUED}, {0x0986D2, COINS_USED}, {0x0982D4, GAMES_TWO}};
    for (uint32_t i = 0; i < 6; i++) {
        charge(0x001694 + 16 * i, 46);
        bookkeeping_number(Counts[i].at, rd16(Counts[i].count));
    }
    static const struct {
        uint32_t blk, at, counts;
    } Tables[3] = {{0x0016F4, 0x09825A, SCORE_COUNTS},
                   {0x001710, 0x0984DA, TIME_COUNTS},
                   {0x00172C, 0x09871A, ROUND_COUNTS + 2}};
    for (uint32_t t = 0; t < 3; t++) {
        charge(Tables[t].blk, (t ? 4 : 0) + 28);
        for (uint32_t i = 0; i < 16; i++) {
            charge(Tables[t].blk + 14, 26);
            bookkeeping_number(Tables[t].at + 2 * i, rd16(Tables[t].counts + 2 * i));
            charge(Tables[t].blk + 20, 22);
        }
    }
}

/* $177E: a page of the list, each game with its rank. */
static void bookkeeping_list(void)
{
    charge(0x00177E, 18);
    text_screen_init();
    charge(0x001782, 46);
    bookkeeping_texts(0x00223B);
    charge(0x001792, 68);
    uint16_t top = rd16(LIST_TOP);
    unsigned extra = 0;
    for (uint32_t i = 0;; i++) {
        if (i == LIST_PAGE) {
            extra = -2;
            break;
        }
        charge(0x0017AC, 54);
        uint16_t rank = (uint16_t)(top + i + 1);
        if (rank > rd16(GAME_LIST_COUNT))
            break;
        charge(0x0017C0, 2 + 34);
        uint32_t game = GAME_LIST + 8 * (top + i), at = SCROLL3_RAM + 0x88 + 2 * i;
        list_number(at, rank);
        charge(0x0017C8, 58);
        bookkeeping_text(0x002293, 0x10, 4 + i);
        charge(0x0017DE, 82);
        list_score(at + 6 * NEXT_CHAR, rd32(game));
        charge(0x0017F2, 38);
        list_number(at + 18 * NEXT_CHAR, rd16(game + 4));
        charge(0x0017FC, 38);
        list_number(at + 24 * NEXT_CHAR, rd16(game + 6));
        charge(0x001806, 46);
    }
    charge(0x001814, extra + 18);
}

/* $1AE0: down is the next page, and the first one after the last. */
static void list_down(void)
{
    charge(0x001AE0, 66);
    add16(LIST_TOP, LIST_PAGE);
    if (rd16(GAME_LIST_COUNT) <= rd16(LIST_TOP)) {
        charge(0x001AF8, 2 + 20);
        wr16(LIST_TOP, 0);
    }
    charge(0x001AFE, 16);
}

/* $1B00: up is the one before, and the last one before the first. */
static void list_up(void)
{
    uint16_t top = rd16(LIST_TOP), count = rd16(GAME_LIST_COUNT);
    charge(0x001B00, 34);
    wr16(LIST_TOP, (uint16_t)(top - LIST_PAGE));
    if (top < LIST_PAGE) {
        charge(0x001B0C, 2 + 30);
        if (count) {
            charge(0x001B18, 2 + 4);
            count--;
        }
        charge(0x001B1A, 206 + 2 * 3);
        wr16(LIST_TOP, count / LIST_PAGE * LIST_PAGE);
    }
    charge(0x001B2A, 16);
}

/* $176A: the list, till button 1, or button 2 for the totals again, which this returns. */
static bool bookkeeping_browse(void)
{
    charge(0x00176A, 38);
    wr16(LIST_TOP, 0);
    uint16_t held = bookkeeping_inputs() & (HELD_DOWN | HELD_UP | HELD_1 | HELD_2);
    charge(0x001774, 24);
    wr16(LIST_HELD, held);
    bookkeeping_list();
    for (;;) {
        held = bookkeeping_inputs() & (HELD_DOWN | HELD_UP | HELD_1 | HELD_2);
        charge(0x001818, 58);
        uint16_t pressed = held & ~rd16(LIST_HELD);
        wr16(LIST_HELD, held);
        if (!pressed) {
            charge(0x001814, 18);
            continue;
        }
        /* a quirk: with one pressed, it goes by all that are held */
        charge(0x00182E, -2 + 20);
        if (held & HELD_DOWN) {
            charge(0x001836, 2 + 18);
            list_down();
            charge(0x00183A, 10);
            bookkeeping_list();
            continue;
        }
        charge(0x00183E, 20);
        if (held & HELD_UP) {
            charge(0x001846, 2 + 18);
            list_up();
            charge(0x00184A, 10);
            bookkeeping_list();
            continue;
        }
        charge(0x00184E, 20);
        if (held & HELD_1) {
            charge(0x001860, 16);
            return false;
        }
        charge(0x001856, 2 + 20);
        return true;
    }
}

/* $1608, service 8: shows it all till button 1. */
static void bookkeeping_show(void)
{
    do {
        bookkeeping_totals();
        uint16_t held;
        unsigned extra = 4;
        do { /* what's held already doesn't count */
            charge(0x001748, extra + 18);
            extra = 0;
            held = bookkeeping_inputs();
            charge(0x00174C, 18);
        } while (held & (HELD_1 | HELD_2));
        for (charge(0x001752, -2 + 18);; charge(0x001752, 18)) {
            held = bookkeeping_inputs();
            charge(0x001756, 20);
            if (held & HELD_1) {
                charge(0x001768, 16);
                return;
            }
            charge(0x00175E, 2 + 20);
            if (held & HELD_2)
                break;
            charge(0x001766, 2 + 10);
        }
    } while (bookkeeping_browse());
}

/* $130A: runs bookkeeping service n (0-16) through the table at $132A. The game never asks
   for 2, 5, 6 or 9. */
void bookkeeping_call(unsigned service)
{
    charge(0x00130A, 154);
    charge(0x001316, 2 + 40);
    charge(0x001322, 16);
    switch (service) {
    case 0:
        bookkeeping_clear();
        break;
    case 1:
        bookkeeping_count(0x001388, COINS_USED);
        break;
    case 3:
        bookkeeping_count(0x00139C, GAMES_CONTINUED);
        break;
    case 4:
        bookkeeping_game();
        break;
    case 7:
        bookkeeping_count(0x0015FE, EXTRAS_WON);
        break;
    case 8:
        bookkeeping_show();
        break;
    case 10:
        bookkeeping_tick();
        break;
    case 11:
    case 12:
    case 13:
        bookkeeping_timer(0, service - 11);
        break;
    case 14:
    case 15:
    case 16:
        bookkeeping_timer(1, service - 14);
        break;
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

/* $1B2C, service 10: each player's time played, while it's running. */
void bookkeeping_tick(void)
{
    for (uint32_t i = 0; i < 2; i++) {
        charge(0x001B2C + 0x10 * i, 26);
        if (rd16(PLAY_TIME_ON + 2 * i)) {
            charge(0x001B36 + 0x10 * i, 2 + 28);
            add32(PLAY_TIME + 4 * i, 1);
        }
    }
    charge(0x001B4C, 16);
}
