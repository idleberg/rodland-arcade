/* Boot: reset, the power-on test, and main up to attract_loop's first wait.
   Charges as in game.c. */
#include "game.h"
#include "mem.h"

#define EPISODE_SELECT 0x0F3048u
#define DIFFICULTY 0x0F3010u
#define HISCORE_TABLE 0x0F60FCu

/* $400, the reset vector's: the power-on test, which runs with interrupts
   masked as reset leaves them, so its move to SR changes nothing. */
void reset(void)
{
    charge(0x000400, 12);
    power_on_test();
}

/* The power-on test's fill: v0, v0, v1, v2 as longs from a until it passes
   last, in the 64-cycle block at blk. Returns where it stopped. */
static uint32_t fill_longs(uint32_t blk, uint32_t a, uint32_t last, uint32_t v0, uint32_t v1,
                           uint32_t v2)
{
    do {
        charge(blk, 64);
        wr32(a, v0);
        wr32(a + 4, v0);
        wr32(a + 8, v1);
        wr32(a + 12, v2);
        a += 16;
    } while (a < last);
    return a;
}

/* A RAM test's two passes, each a pair of blocks from blk: every word of
   [a, last) still reads 0 while the pattern goes in, from d0 up by 3, then
   reads back as the pattern. A failure doesn't come back. */
static void ram_check(uint32_t blk, uint32_t a, uint32_t last, uint16_t d0, unsigned test)
{
    uint32_t p = a;
    for (uint16_t v = d0;; v += 3) {
        charge(blk, 18);
        if (rd16(p))
            ram_error(test, p, 0, 0x40);
        charge(blk + 6, 2 + 32);
        wr16(p, v);
        if ((p += 2) >= last)
            break;
    }
    charge(blk + 14, -2 + 16); /* lea, moveq */
    for (uint16_t v = d0;; v += 3) {
        charge(blk + 22, 18);
        uint16_t w = rd16(a);
        a += 2;
        if (w != v)
            ram_error(test, a, 0, 0x40);
        charge(blk + 28, 2 + 24);
        if (a >= last)
            break;
    }
}

/* $215E2: tests palette, scroll, OBJ and work RAM, clears them, fills the
   sprite table, then drops to user mode. Its screen layout flag (D6) is
   always 0, so ram_error gets position 0 and stride $40. */
void power_on_test(void)
{
    charge(0x0215E2, 54);
    charge(0x0215FA, 60);
    wr16(0x08400C, rd16(0x08400C) | 0x10);
    fill_longs(0x021614, PALETTE_RAM, 0x0887FF, 0, 0, 0);
    charge(0x021620, -2 + 16);
    ram_check(0x021628, PALETTE_RAM, 0x0887FF, 3, 0);

    charge(0x02164A, -2 + 32);
    fill_longs(0x02165A, SCROLL1_RAM, 0x09BFFF, 0, 0, 0);
    charge(0x021666, -2 + 148);
    static const uint32_t Scroll[3] = {0x084200, 0x084208, 0x084008}; /* x, y, flags each */
    for (int i = 0; i < 3; i++) {
        wr32(Scroll[i], 0);
        wr16(Scroll[i] + 4, 0);
    }
    ram_check(0x02168C, SCROLL1_RAM, 0x09BFFF, 0, 1);

    charge(0x0216AE, -2 + 32);
    fill_longs(0x0216BE, OBJ_RAM, 0x08FFFF, 0, 0, 0);
    charge(0x0216CA, -2 + 16);
    ram_check(0x0216D2, OBJ_RAM, 0x08FFFF, 0, 2);
    charge(0x0216F4, -2 + 28);
    fill_longs(0x021702, OBJ_RAM, 0x08FFFF, 0, 0, 0);

    charge(0x02170E, -2 + 32);
    fill_longs(0x02171E, WORK_RAM, 0x0FFFFF, 0, 0, 0);
    charge(0x02172A, -2 + 28);
    ram_check(0x021738, WORK_RAM, 0x0FFFFF, 3, 3);
    charge(0x02175A, -2 + 10);

    charge(0x021766, 28);
    fill_longs(0x021774, WORK_RAM, 0x0FFFFF, 0, 0, 0);
    charge(0x021780, -2 + 52);
    fill_longs(0x02179A, SPRITE_TABLE, 0x0F87FF, 0, 0x180, 0x1800000);
    charge(0x0217A6, -2 + 24);
    fill_longs(0x0217B2, PALETTE_RAM, 0x0887FF, 0, 0, 0);
    charge(0x0217BE, -2 + 24);
    fill_longs(0x0217CA, SCROLL1_RAM, 0x09BFFF, 0, 0, 0);
    charge(0x0217D6, -2 + 12);
    enter_user_mode();
}

/* ram_error's text: bytes from s, each to a screen word stride apart, up to
   and including the 0 that ends it. Returns where the next would go. */
static uint32_t ram_error_print(uint32_t blk, uint32_t s, uint32_t a, unsigned stride)
{
    unsigned c;
    do {
        charge(blk, 46);
        c = mem[s++];
        wr16(a, (uint16_t)c);
        a += (uint32_t)(int16_t)stride;
    } while (c);
    return a;
}

/* $21502: a RAM test failed. Clears scrolls 1 and 2, fills 3 with spaces,
   loads a palette, prints which test failed (0-3: palette, scroll, OBJ, work
   RAM) and the address after the bad word, in hex, and hangs. pos (D5) picks
   each message's screen offset, stride (D6) steps between characters. */
void ram_error(unsigned test, uint32_t addr, unsigned pos, unsigned stride)
{
    charge(0x021502, 28);
    fill_longs(0x021510, SCROLL1_RAM, 0x097FFF, 0, 0, 0);
    charge(0x02151C, -2 + 36);
    fill_longs(0x02152E, 0x098000, 0x09BFFF, 0x20202020, 0x20202020, 0x20202020);
    charge(0x02153A, -2 + 28);
    for (uint32_t i = 0; i < 0x40; i += 2) {
        charge(0x021548, 22);
        wr16(0x088400 + i, rd16(0x0209CC + i));
    }
    charge(0x02154E, 4 + 90);
    uint32_t s = rd32(0x020D3A + (test & 7) * 4);
    uint32_t a = 0x098000 + (uint32_t)(int16_t)rd16(s + (uint32_t)(int16_t)pos);
    a = ram_error_print(0x02156E, s + 4, a, stride);
    charge(0x02157C, -2 + 54);
    a = 0x098000 + (uint32_t)(int16_t)rd16(0x020DAE + (uint32_t)(int16_t)pos);
    a = ram_error_print(0x021592, 0x020DAE + 4, a, stride);
    charge(0x0215A0, -2 + 16);
    for (int i = 0; i < 8; i++) {
        charge(0x0215A8, 80);
        addr = addr << 4 | addr >> 28;
        wr16(a, (uint16_t)(0x1000 | mem[0x020A4C + (addr & 15)]));
        a += (uint32_t)(int16_t)stride;
    }
    for (unsigned extra = 4;; extra = 0)
        charge(0x0215C2, extra + 26);
}

/* $406: user mode, with the user stack just below the sprite table. */
void enter_user_mode(void)
{
    charge(0x000406, 44);
    user_mode(0x0F8000);
    game_main();
}

/* The original's D0-D7 and A0-A6 where main hands over: the power-on test's
   leftovers, enter_user_mode's A0 or main's A0, A1 and A5. */
static const uint32_t AtService[15] = {0, 0x180, 0x1800000, 0, 0x40, 0, 0x40, 3,
                                       0x0F8000, 0x09BFFF, 0x0FFFFF, 0, 0, 0, 0};
static const uint32_t AtAttract[15] = {0, 0x180, 0x1800000, 0, 0x40, 0, 0x40, 3,
                                       0x084000, 0x084400, 0x0FFFFF, 0, 0, WORK_RAM, 0};

/* $22FA, main: the boot settings, the video and the tables, then
   attract_loop's first wait for the frame, after which the original goes on
   in attract_loop. With the service switch on, the original goes on from
   its test instead, into test mode. */
void game_main(void)
{
    charge(0x0022FA, 100);
    wr16(0x0F0D5E, 0);
    wr16(0x0F0D7A, 1);
    wr16(0x0F3012, 0);
    wr16(0x0F3014, 0);
    wr16(0x0F3016, 0);
    if (!(mem[IO_DSW] & 0x80)) {
        jump_original(0x002322, AtService);
        return;
    }
    charge(0x002322, 30);
    charge(0x002330, 68);
    wr16(EPISODE, 1);
    if (!(rd16(IO_DSW) & 0x10)) {
        charge(0x00234A, -2 + 20);
        wr16(EPISODE, 2);
    }
    charge(0x002352, 108);
    wr16(EPISODE_SELECT, rd16(EPISODE));
    /* neg.w where not.w was meant: with SW2 1-5 all on, the carry reaches it */
    wr16(DIFFICULTY, (uint16_t)((0u - rd16(IO_DSW)) & 0x60) >> 5);
    palette_load_banks();
    charge(0x002376, 20);
    sprites_init();
    charge(0x00237C, 20);
    clear_scroll1();
    charge(0x002382, 20);
    clear_scroll2();
    charge(0x002388, 20);
    clear_scroll3();
    charge(0x00238E, 52);
    fill_words(VREG_ACTIVE_LAYERS, 0x084400, 0);
    charge(0x0023A4, 90);
    wr16(VREG_ACTIVE_LAYERS, 0xF);
    wr16(0x08400C, 0x10);
    wr16(VREG_SCREEN_FLAG, 0);
    if (!(mem[IO_DSW + 1] & 0x80)) {
        charge(0x0023C6, -2 + 20);
        wr16(FLIP_SCREEN, 1);
    }
    charge(0x0023CE, 44);
    bookkeeping_call(0);
    charge(0x0023DC, 40);
    hiscore_init();
    charge(0x0023E6, 20);
    sound_reset();
    charge(0x0023EC, 20);
    wait_vblank();
    jump_original(0x0023F2, AtAttract);
}

/* $1EDC0: the high-score table's 25 entries, each the same 22-byte record.
   $F0D7A, which main sets, picks the second of two in ROM. */
void hiscore_init(void)
{
    charge(0x01EDC0, 90);
    uint32_t rec = 0x01F804;
    if (rd16(0x0F0D7A)) {
        charge(0x01EDDE, 2 + 12);
        rec = 0x01F81A;
    }
    for (uint32_t a = HISCORE_TABLE; a < HISCORE_TABLE + 25 * 22; a += 22) {
        charge(0x01EDE4, 142);
        for (uint32_t i = 0; i < 22; i++)
            mem[a + i] = mem[rec + i];
    }
    charge(0x01EDFE, 4 + 52);
}

/* $3CBE: no music or sound on any channel, and the sound CPU pulsed through
   reset, the screen flags otherwise as FLIP_SCREEN has them. */
void sound_reset(void)
{
    charge(0x003CBE, 208);
    wr32(0x0F3020, 0);
    wr32(0x0F3024, 0x02000000);
    wr32(0x0F3028, 0x03000000);
    wr32(0x0F302C, 0x04000000);
    uint16_t flags = rd16(FLIP_SCREEN) | 0x10;
    wr16(VREG_SCREEN_FLAG, flags);
    wr16(VREG_SCREEN_FLAG, flags & 0xFFEF);
}
