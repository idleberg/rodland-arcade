/* What episode 2's special rounds have in place of the flowers, so far the first two: a tank, its
   shells, and the bugs that drop in; then the alarms, and the planes they call. Charges as in
   game.c. */
#include "actors.h"
#include "game.h"

/* The tank, 28 words. It comes out of the dark, fires, and goes back into it, each time at the
   next of nine places. The clocks here are 16.16, and the next frame is due at 1. */
#define TANK 0x0F528Eu            /* 0 before its first tick */
#define TANK_LEFT (TANK + 0x02)   /* 1: its player is to its left */
#define TANK_RANGE (TANK + 0x04)  /* how far off they are, 0 to 2 */
#define TANK_SHELLS (TANK + 0x08) /* left to fire */
#define TANK_DOING (TANK + 0x0A)
#define TANK_WAIT (TANK + 0x0C) /* ticks till it comes */
#define GUN_FRAME (TANK + 0x0E)
#define GUN_CLOCK (TANK + 0x10)
#define TRACKS_FRAME (TANK + 0x14)
#define TRACKS_CLOCK (TANK + 0x16)
#define TANK_PLACE (TANK + 0x1A)
#define TANK_X (TANK + 0x1C)
#define MUZZLE_ON (TANK + 0x1E) /* 1: it flashes */
#define MUZZLE_FRAME (TANK + 0x20)
#define MUZZLE_CLOCK (TANK + 0x22)
#define TANK_PLAYER (TANK + 0x26) /* the one it was last after, 0 or 1 */
#define TANK_LIFE (TANK + 0x2A)   /* -1 once it's beaten, and -2 from halfway through the blasts */
#define TANK_LIT (TANK + 0x2C)    /* ticks left in the blow's colours */
#define TANK_COLOURS (TANK + 0x2E)
#define BLAST_STAGE (TANK + 0x30)
#define BLAST_FRAME (TANK + 0x32)
#define BLAST_CLOCK (TANK + 0x34)

enum tank_doing { AWAY, COMES, FIRES, GOES };

#define TANK_TILES 0x0940B4u /* on layer 2: three rows of five, and the tracks */
#define TRACKS_TILES 0x0940BAu

/* Its shells, 3 of $20 bytes. */
#define SHELLS 0x0F52C6u
#define SH_DOING 0x0 /* 0 it isn't there, 1 it flies, 2 it bursts */
#define SH_FRAME 0x2
#define SH_CLOCK 0x4
#define SH_ANGLE 0x8 /* of the curve it falls by */
#define SH_X_PART 0xA
#define SH_Y_PART 0xE

/* The bugs, 5 of $20 bytes, which come in waves, one after the other. */
#define WAVE 0x0F5326u
#define WAVE_WAIT 0x0F5328u /* ticks till it comes, or -1 while it's there */
#define WAVE_IN 0x0F532Au   /* how many have dropped in */
#define WAVE_NEXT 0x0F532Cu /* ticks till the next one does */
#define BUGS 0x0F532Eu
#define BUG_COUNT 5u
#define B_DOING 0x0
#define B_FRAME 0x2
#define B_CLOCK 0x4
#define B_PART 0x8   /* what a tick moves it, 16.16; the fraction stays */
#define B_X 0xC      /* where it drops in the next time */
#define B_ANGLE 0xE  /* of its bounce, or how long it still lies there */
#define B_SPEED 0x10 /* 16.16 a tick */

enum bug_doing { NOT_IN, FALLS, BOUNCES, WALKS, LIES };

#define GROUND 0xD0

static uint32_t bug(uint32_t i) { return BUGS + 0x20 * i; }

/* The original's loop at blk over n words. */
static void clear_words(uint32_t blk, uint32_t a, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        charge(blk, 22);
        wr16(a + 2 * i, 0);
    }
}

/* A clock moves on: true when the next frame is due. */
static bool clock_due(uint32_t clock, uint32_t pace)
{
    add32(clock, pace);
    if (!rd16(clock))
        return false;
    wr16(clock, 0);
    return true;
}

static void sprite_off(uint32_t s)
{
    wr16(s + FLAGS, 0);
    wr16(s + X, 0x180);
    wr16(s + Y, 0x180);
    wr16(s + TILE, 0);
}

/* 100 points for player p, in one of the original's copies of the code for them. */
static void hundred(uint32_t entry, uint32_t p)
{
    charge(entry, 58);
    if (rd16(GAME_ACTIVE)) {
        charge(entry + 0x0E, 2 + 76);
        score_add(entry + 0x12, P1_SCORE + 4 * p, 0x100);
    }
}

/* Rows of five tiles, in the tank's colours as they are. */
static void tank_draw(uint32_t blk, uint32_t to, uint32_t rows, uint32_t tiles)
{
    for (uint32_t r = 0; r < rows; r++) {
        charge(blk, 24);
        for (uint32_t c = 0; c < 5; c++, tiles += 2) {
            charge(blk + 0x08, 54);
            wr16(to + 2 * r + 0x20 * c, rd16(tiles) | rd16(TANK_COLOURS));
        }
        charge(blk + 0x1A, 4 + 46);
    }
}

static void tank_start(void)
{
    charge(0x01813C, 2 + 24);
    clear_words(0x018144, TANK, 28);
    charge(0x01814A, 4 + 20);
    clear_words(0x018154, SHELLS, 48);
    charge(0x01815A, 4 + 100);
    for (uint32_t w = WAVE; w < BUGS; w += 2)
        wr16(w, 0);
    clear_words(0x01817C, BUGS, 80);
    charge(0x018182, 4 + 52);
    wr16(WAVE_WAIT, 0x3C);
    for (uint32_t i = 0; i < BUG_COUNT; i++) {
        charge(0x01819A, 42);
        wr16(bug(i) + B_X, rd16(0x0190A4 + 2 * i));
    }
    charge(0x0181A8, 4 + 130);
    wr32(GUN_CLOCK, 0x10000);
    wr32(TRACKS_CLOCK, 0x10000);
    wr16(TANK, 1);
    wr16(TANK_DOING, GOES);
    wr16(TANK_COLOURS, 0xF000);
    uint16_t limit = boss_limit();
    charge(0x0181D0, 90);
    wr16(TANK_LIFE, limit);
    wr16(SPECIAL_HIT, 0xFFFF);
    queue_palette(1, 0x047BBA);
}

/* What's left once it has blown up. The original clears only the first shell and the first bug.
   For the sprites it adds the long at $10 to go on to the next one, where it means $10: so only
   the first of the blasts' seven is cleared, and six places that aren't theirs. */
static void tank_gone(void)
{
    charge(0x018652, 20);
    clear_words(0x01865C, TANK, 28);
    charge(0x018662, 4 + 20);
    clear_words(0x01866C, SHELLS, 16);
    charge(0x018672, 4 + 100);
    for (uint32_t w = WAVE; w < BUGS; w += 2)
        wr16(w, 0);
    clear_words(0x018694, BUGS, 16);
    charge(0x01869A, 4 + 20);
    for (uint32_t i = 0; i < 7; i++) {
        uint32_t s = ENEMY_SPRITES + i * rd32(0x000010);
        charge(0x0186A4, 92);
        wr16(s + FLAGS, 0);
        wr16(s + X, 0x180); /* twice: its y is left */
        wr16(s + TILE, 0);
    }
    charge(0x0186C0, 4 + 20);
    wr16(SPECIAL_OVER, 1);
}

/* $185AE: once it's beaten, up to seven blasts at a time go off over it. */
static void tank_blasts(void)
{
    charge(0x0185AE, 126);
    if (clock_due(BLAST_CLOCK, 0x6666)) {
        uint32_t stage = 0x0194AC + 4u * rd16(BLAST_STAGE);
        charge(0x0185C2, 2 + 78);
        if (rd16(stage) == 0xFFFF)
            tank_gone();
        else {
            uint32_t blast = rd32(stage);
            bool end = false;
            charge(0x0185DA, -2 + 34);
            for (uint32_t i = 0; i < 7; i++, blast += 8) {
                uint32_t s = ENEMY_SPRITES + 16 * i;
                uint16_t tile = rd16(rd32(blast + 4) + 2u * rd16(BLAST_FRAME));
                charge(0x0185E6, 100);
                end = tile & 0x8000;
                if (end)
                    break;
                charge(0x018604, -2 + 106);
                wr16(s + FLAGS, 6);
                wr16(s + X, rd16(TANK_X) + rd16(blast));
                wr16(s + Y, 0xC0 + rd16(blast + 2));
                wr16(s + TILE, tile);
            }
            if (!end) {
                charge(0x01862A, -2 + 26);
                add16(BLAST_FRAME, 1);
            } else {
                charge(0x018632, 58);
                wr16(BLAST_FRAME, 0);
                add16(BLAST_STAGE, 1);
                if (rd16(BLAST_STAGE) == 5) {
                    charge(0x018642, -2 + 16);
                    wr16(TANK_LIFE, 0xFFFE);
                }
                charge(0x018648, 30);
                wr16(SOUND_REQUEST, 0x22F);
            }
        }
    }
    charge(0x0186C8, 92);
}

/* A blow, with $100 or $200 for whose: true if it was the last one. */
static bool tank_struck(uint16_t hit)
{
    uint16_t by = hit & 0xF00;
    charge(0x0183EE, 2 + 30);
    if (by == 0x100) {
        hundred(0x018404, 0);
        charge(0x018472, 46);
    } else {
        charge(0x0183FA, -2 + 18);
        if (by == 0x200) {
            hundred(0x018478, 1);
            charge(0x0184E6, 36);
        } else
            charge(0x018400, -2 + 10);
    }
    charge(0x0184EA, 34);
    add16(TANK_LIFE, (uint16_t)-(hit & 0xF));
    if ((int16_t)rd16(TANK_LIFE) > 0) {
        charge(0x018528, 36);
        wr16(SOUND_REQUEST, 0x342);
        wr16(TANK_LIT, 0x1E);
        return false;
    }
    charge(0x0184F6, 2 + 30); /* a nop for each player who's on */
    if (rd16(PLAYERS_ON) & 1)
        charge(0x018500, -2 + 4);
    charge(0x018502, 30);
    if (rd16(PLAYERS_ON) & 2)
        charge(0x01850C, -2 + 4);
    return true;
}

/* It blinks after a blow, and can't be struck again meanwhile. */
static void tank_blinks(void)
{
    charge(0x01853C, -2 + 42);
    wr16(TANK_COLOURS, 0xF000);
    add16(TANK_LIT, 0xFFFF);
    if ((int16_t)rd16(TANK_LIT) <= 0) {
        charge(0x018548, -2 + 46);
        wr16(TANK_LIT, 0);
        if (rd16(SPECIAL_HIT) != 0xFFFF) {
            charge(0x018556, -2 + 30);
            wr16(SPECIAL_HIT, 0);
        }
    } else {
        charge(0x01855E, 26);
        if (rd16(TANK_LIT) & 2) {
            charge(0x018566, -2 + 16);
            wr16(TANK_COLOURS, 0xE000);
        }
    }
    charge(0x01856C, 36);
    for (uint32_t r = 0; r < 4; r++) {
        charge(0x01857C, 24);
        for (uint32_t c = 0; c < 5; c++) {
            uint32_t to = TANK_TILES + 2 * r + 0x20 * c;
            charge(0x018584, 62);
            wr16(to, (rd16(to) & 0xFFF) | rd16(TANK_COLOURS));
        }
        charge(0x01859A, 4 + 46);
    }
}

/* $183BE: a blow, or the time is up. */
static void tank_hit(void)
{
    charge(0x0183BE, 22);
    if (rd16(TANK_LIFE) & 0x8000) {
        tank_blasts();
        return;
    }
    charge(0x0183C6, 2 + 86);
    bool beaten = false;
    if ((int16_t)rd16(TANK_LIT) <= 0) {
        charge(0x0183D2, 2 + 26);
        beaten = !rd16(SPECIAL_TIME);
        if (!beaten) {
            uint16_t hit = rd16(SPECIAL_HIT);
            charge(0x0183DC, 2 + 26);
            if (hit)
                charge(0x0183E6, 2 + 18);
            if (hit && hit != 0xFFFF)
                beaten = tank_struck(hit);
        }
    }
    unsigned extra = 0;
    if (beaten) {
        charge(0x01850E, 66);
        wr16(TANK_LIFE, 0xFFFF);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(SOUND_REQUEST, 0x22F);
    } else {
        charge(0x018536, 22);
        if (rd16(TANK_LIT)) {
            tank_blinks();
            extra = 4;
        }
    }
    charge(0x0185A8, extra + 84);
}

/* $187E6: the next shell leaves the gun, whose end is by how high it points. */
static void gun_fires(void)
{
    charge(0x0187E6, 22);
    if (!(rd16(TANK_LIFE) & 0x8000)) {
        uint32_t n = rd16(TANK_SHELLS) - 1u;
        uint32_t shell = SHELLS + 0x20 * n, s = PART_SPRITES + 16 * n;
        uint16_t range = rd16(TANK_RANGE), dx = 0x10, x = rd16(TANK_X);
        bool left = rd16(TANK_LEFT);
        charge(0x0187EE, 2 + 150);
        wr16(MUZZLE_ON, 1);
        wr16(MUZZLE_FRAME, 0);
        wr32(MUZZLE_CLOCK, 0x10000);
        if (range == 1) {
            charge(0x018814, -2 + 18);
            dx = 0x18;
        } else {
            charge(0x01881A, 26);
            if (range == 2) {
                charge(0x018822, -2 + 8);
                dx = 0x20;
            }
        }
        charge(0x018826, 22);
        if (left)
            charge(0x01882C, -2 + 4);
        x += left ? -dx : dx;
        charge(0x01882E, 298);
        wr16(ENEMY_SPRITES + FLAGS, 6);
        wr16(ENEMY_SPRITES + X, x);
        wr16(ENEMY_SPRITES + Y, 0xA8);
        wr16(SOUND_REQUEST, 0x230);
        wr16(shell + SH_DOING, 1);
        wr16(SHELLS + SH_FRAME, 0); /* the first one's, whichever this is */
        wr32(shell + SH_CLOCK, 0x10000);
        wr16(shell + SH_ANGLE, 0xE8);
        wr32(shell + SH_X_PART, 0);
        wr32(shell + SH_Y_PART, 0);
        if (left) {
            charge(0x01888A, -2 + 8);
            x -= 0x10;
        }
        charge(0x01888E, 166);
        wr16(s + TYPE, 0x8061);
        wr16(s + FLAGS, 6);
        wr16(s + X, x);
        wr16(s + Y, 0x9C);
    }
    charge(0x0188B8, 16);
}

/* The gun's next frame. Each list is the pointers to them, but for 0 where it fires, -1 to do
   that again with shells left, and -2 to stay. */
static void gun_frame(void)
{
    uint32_t frames = 0x0192C0; /* blown up */
    bool moved = true;
    charge(0x0186E8, 2 + 42);
    if (rd16(TANK_LIFE) == 0xFFFE) {
        charge(0x0186F4, -2 + 38);
        wr16(GUN_FRAME, 0);
    } else {
        frames = rd32(rd32(0x0190AE + 4u * rd16(TANK_LEFT)) + 4u * rd16(TANK_RANGE));
        uint32_t frame = rd32(frames + 4u * rd16(GUN_FRAME));
        charge(0x018702, 142);
        if (!frame) {
            charge(0x018728, -2 + 18);
            gun_fires();
            charge(0x01872C, 26);
            add16(GUN_FRAME, 1);
        } else if (charge(0x018732, 36), frame == 0xFFFFFFFF) {
            charge(0x01873C, -2 + 26);
            add16(TANK_SHELLS, 0xFFFF);
            if ((int16_t)rd16(TANK_SHELLS) > 0) {
                charge(0x018742, -2 + 26);
                add16(GUN_FRAME, (uint16_t)-6);
            } else {
                charge(0x018748, 42);
                add16(GUN_FRAME, 1);
                wr16(TANK_SHELLS, 0);
            }
        } else if (charge(0x018752, 36), frame == 0xFFFFFFFE) {
            charge(0x01875C, -2 + 16);
            add16(GUN_FRAME, 0xFFFF);
        } else
            moved = false;
    }
    if (moved)
        charge(0x018760, 22);
    charge(0x018766, 54);
    tank_draw(0x01877A, TANK_TILES, 3, rd32(frames + 4u * rd16(GUN_FRAME)));
    charge(0x0187A2, 4 + 22);
    if ((int16_t)rd16(TANK_LIFE) > 0) {
        charge(0x0187A8, -2 + 42);
        if (rd16(GUN_FRAME) == 0xD + rd16(TANK_RANGE)) { /* it has fired: back into the dark */
            charge(0x0187B6, -2 + 108);
            wr16(FADE_PASSES, 0xF);
            wr16(FADE_OUT, 1);
            wr16(FADE_BLOCK, 2);
            wr16(FADE_FROM, 2);
            wr16(SPECIAL_HIT, 0xFFFF);
        }
    }
    charge(0x0187E0, 16);
    add16(GUN_FRAME, 1);
}

/* $186CE */
static void gun_step(void)
{
    charge(0x0186CE, 26);
    if ((int16_t)rd16(TANK_DOING) > COMES) {
        charge(0x0186D8, 2 + 54);
        if (clock_due(GUN_CLOCK, 0xF5C))
            gun_frame();
    }
    charge(0x0187E4, 16);
}

/* $188BA: the flash where a shell has left the gun. */
static void muzzle_step(void)
{
    charge(0x0188BA, 22);
    if (rd16(MUZZLE_ON)) {
        charge(0x0188C2, 2 + 54);
        if (clock_due(MUZZLE_CLOCK, 0x6666)) {
            uint16_t tile = rd16(0x018908 + 2u * rd16(MUZZLE_FRAME));
            charge(0x0188D2, 2 + 84);
            if (!(tile & 0x8000)) {
                charge(0x0188EE, -2 + 48);
                wr16(ENEMY_SPRITES + TILE, tile);
                add16(MUZZLE_FRAME, 1);
            } else {
                charge(0x0188FA, 56);
                wr16(MUZZLE_ON, 0);
                wr16(MUZZLE_FRAME, 0);
                wr32(MUZZLE_CLOCK, 0);
            }
        }
    }
    charge(0x018906, 16);
}

/* A shell's next tile. False once it has burst, and is gone. */
static bool shell_tile(uint32_t a, uint32_t s)
{
    bool flies = rd16(a + SH_DOING) == 1;
    uint32_t tiles = flies ? 0x018A9A : 0x018AA0;
    charge(0x01893E, 2 + 50);
    if (!flies)
        charge(0x01894E, -2 + 12);
    charge(0x018954, 44);
    if (rd16(tiles + 2u * rd16(a + SH_FRAME)) & 0x8000) {
        charge(0x018960, -2 + 22);
        if (!flies) {
            charge(0x018978, 234);
            for (uint32_t w = 0; w < 0x12; w += 2)
                wr16(a + w, 0);
            wr32(s + TYPE, 0); /* and HIT */
            wr32(s + BOXES, 0);
            sprite_off(s);
            return false;
        }
        charge(0x018966, -2 + 20);
        wr16(a + SH_FRAME, 0);
    }
    charge(0x01896C, 48);
    wr16(s + TILE, rd16(tiles + 2u * rd16(a + SH_FRAME)));
    add16(a + SH_FRAME, 1);
    return true;
}

/* It goes ahead, each of the three as fast as its place and the gun's range have it, and up and
   down on a sine, till it's on the ground. */
static void shell_flies(uint32_t a, uint32_t s, uint32_t left)
{
    charge(0x0189B4, 2 + 112);
    add32(a + SH_X_PART, rd32(0x018A6E + 4 * (4u * rd16(TANK_RANGE) + left)));
    uint16_t dx = rd16(a + SH_X_PART);
    if (dx) {
        charge(0x0189D4, 2 + 38);
        wr16(a + SH_X_PART, 0);
        if (rd16(TANK_LEFT)) {
            charge(0x0189DE, -2 + 4);
            dx = (uint16_t)-dx;
        }
        charge(0x0189E0, 16);
        add16(s + X, dx);
    }
    charge(0x0189E4, 90);
    uint32_t dy = sine(0x018A00, rd16(a + SH_ANGLE)) << 1;
    charge(0x018A10, 140);
    add32(a + SH_Y_PART, dy);
    add16(a + SH_ANGLE, 1);
    if (rd16(a + SH_Y_PART)) {
        charge(0x018A2E, 2 + 58);
        add16(s + Y, rd16(a + SH_Y_PART));
        wr16(a + SH_Y_PART, 0);
        if ((int16_t)rd16(s + Y) >= GROUND) {
            charge(0x018A3E, -2 + 108);
            wr16(s + Y, GROUND);
            wr16(a + SH_DOING, 2);
            wr16(a + SH_FRAME, 0);
            wr16(a + SH_ANGLE, 0);
            wr32(a + SH_X_PART, 0);
            wr32(a + SH_Y_PART, 0);
        }
    }
}

/* $18914 */
static void shells_step(void)
{
    charge(0x018914, 88);
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t a = SHELLS + 0x20 * i, s = PART_SPRITES + 16 * i;
        charge(0x018928, 18);
        if (rd16(a + SH_DOING)) {
            charge(0x01892E, 2 + 54);
            if (!clock_due(a + SH_CLOCK, 0x1999) || shell_tile(a, s)) {
                charge(0x0189AC, 22);
                if (rd16(a + SH_DOING) != 2)
                    shell_flies(a, s, 2 - i);
            }
        }
        charge(0x018A58, 42);
    }
    charge(0x018A68, 4 + 76);
}

/* $18AB8: the tracks roll while it comes and goes. */
static void tracks_step(void)
{
    charge(0x018AB8, 54);
    if (clock_due(TRACKS_CLOCK, 0x3333)) {
        uint32_t frames = rd32(0x0190B6 + 4u * rd16(TANK_DOING));
        charge(0x018AC6, -2 + 126);
        if (rd32(frames + 4u * rd16(TRACKS_FRAME)) == 0xFFFFFFFF) {
            charge(0x018AEA, -2 + 20);
            wr16(TRACKS_FRAME, 0);
        }
        charge(0x018AF0, 54);
        tank_draw(0x018B04, TRACKS_TILES, 1, rd32(frames + 4u * rd16(TRACKS_FRAME)));
        charge(0x018B2C, 4 + 16);
        add16(TRACKS_FRAME, 1);
    }
    charge(0x018B30, 16);
}

/* $18CB8: a bug's next tile. The original's others, for one that leaves something, are left out
   here and below: nothing ever makes a bug one of those. */
static void bug_tile(uint32_t a, uint32_t s)
{
    charge(0x018CB8, 58);
    if ((int16_t)rd16(a + B_DOING) > 0) {
        charge(0x018CC0, -2 + 54);
        if (clock_due(a + B_CLOCK, 0x2666)) {
            uint32_t tiles = rd32(0x018FF4 + 4u * rd16(a + B_DOING));
            charge(0x018CCE, -2 + 58);
            charge(0x018CEC, 80);
            if ((int16_t)rd16(tiles + 2u * rd16(a + B_FRAME)) <= 0) {
                charge(0x018D00, -2 + 20);
                wr16(a + B_FRAME, 0);
            }
            charge(0x018D06, 74);
            wr16(s + TILE, rd16(tiles + 2u * rd16(a + B_FRAME)));
            wr16(s + FLAGS, (rd16(s + FLAGS) & 0xFFF0) | 4);
            add16(a + B_FRAME, 1);
        }
    }
    charge(0x018D1A, 60);
}

/* From the start of the next thing it does. */
static void bug_does(uint32_t a, enum bug_doing doing)
{
    wr16(a + B_DOING, (uint16_t)doing);
    wr32(a + B_PART, 0);
    wr32(a + B_CLOCK, 0);
    wr16(a + B_FRAME, 0);
}

/* It's over, and lies there for a while. Nothing touches it any more. */
static void bug_ends(uint32_t a, uint32_t s, uint32_t was)
{
    bug_does(a, LIES);
    wr16(a + B_ANGLE, 0x14);
    wr16(s + TYPE, 0);
    wr16(was + HIT, 0);
}

/* $18E66: something has touched it, a rod for points. */
static void bug_touched(uint32_t a, uint32_t s, uint32_t was)
{
    uint16_t by = rd16(was + HIT);
    charge(0x018E66, 26);
    if (by != 0x8021)
        charge(0x018E6E, -2 + 26);
    if (by == 0x8021 || by == 0x8041) {
        uint32_t p = by == 0x8041, entry = p ? 0x018F00 : 0x018E7C;
        hundred(entry, p);
        charge(entry + 0x6E, 58);
    } else
        charge(0x018E78, 2 + 10);
    charge(0x018F80, 120);
    bug_ends(a, s, was);
}

/* $18D48: down to the ground. */
static void bug_falls(uint32_t a, uint32_t s)
{
    charge(0x018D50, 2 + 62);
    add32(a + B_PART, rd32(a + B_SPEED));
    uint16_t dy = rd16(a + B_PART);
    if (!dy)
        return;
    charge(0x018D5E, -2 + 58);
    wr16(a + B_PART, 0);
    add16(s + Y, dy);
    if ((int16_t)rd16(s + Y) >= GROUND) {
        charge(0x018D6E, -2 + 76);
        bug_does(a, BOUNCES);
    }
}

/* $18D80: off it once, and then on towards the player the tank is after. */
static void bug_bounces(uint32_t a, uint32_t s)
{
    charge(0x018D88, 2 + 86); /* and the turn's other half, which it never comes to */
    charge(0x018DAA, 126);
    add32(a + B_PART, 0u - (cosine(rd16(a + B_ANGLE)) << 1));
    if (rd16(a + B_PART)) {
        charge(0x018DC2, -2 + 32);
        add16(s + Y, rd16(a + B_PART));
        wr16(a + B_PART, 0);
    }
    charge(0x018DCA, 46);
    add16(a + B_ANGLE, 8);
    if ((int16_t)rd16(a + B_ANGLE) >= 0x80) {
        uint32_t p = rd16(TANK_PLAYER) != 0;
        charge(0x018DD8, -2 + 118);
        wr16(a + B_ANGLE, 0);
        bug_does(a, WALKS);
        charge(p ? 0x018DFC : 0x018DF4, p ? 16 : -2 + 26);
        charge(0x018E02, 22);
        if ((int16_t)rd16(player(p) + X) > (int16_t)rd16(s + X)) {
            charge(0x018E08, -2 + 54);
            wr32(a + B_SPEED, 0xCCCC);
            wr16(s + FLAGS, rd16(s + FLAGS) | FACING);
        } else {
            charge(0x018E18, 24);
            wr32(a + B_SPEED, 0xFFFF3334);
        }
    }
}

/* $18E22: off the side of the screen. */
static void bug_walks(uint32_t a, uint32_t s, uint32_t was)
{
    charge(0x018E28, -2 + 62);
    add32(a + B_PART, rd32(a + B_SPEED));
    uint16_t dx = rd16(a + B_PART);
    if (!dx)
        return;
    charge(0x018E38, 2 + 58);
    wr16(a + B_PART, 0);
    add16(s + X, dx);
    bool right = rd16(s + FLAGS) & FACING;
    int16_t x = (int16_t)rd16(s + X);
    charge(right ? 0x018E54 : 0x018E48, (right ? 0 : -2) + 26);
    if (right ? x < 0x100 : x > -0x10)
        return;
    if (!right)
        charge(0x018E52, 2 + 10);
    charge(0x018E5E, (right ? 2 : 0) + 26);
    charge(0x018F80, 120);
    bug_ends(a, s, was);
}

/* $18F9E */
static void bug_lies(uint32_t a, uint32_t s)
{
    charge(0x018F9E, 26);
    add16(a + B_ANGLE, 0xFFFF);
    if (!rd16(a + B_ANGLE)) {
        charge(0x018FA4, -2 + 22);
        charge(0x018FCA, 156);
        wr16(a + B_DOING, 0xFFFF);
        sprite_off(s);
        wr32(a + B_PART, 0);
        wr32(a + B_CLOCK, 0);
        wr16(a + B_FRAME, 0);
    }
    charge(0x018FF2, 16);
}

/* $18D20: what it's doing, as its sprite of the last tick was at was. */
static void bug_step(uint32_t a, uint32_t s, uint32_t was)
{
    uint16_t doing = rd16(a + B_DOING);
    charge(0x018D20, 18);
    if ((int16_t)doing > 0) {
        static const uint32_t Entry[] = {0, 0x018D48, 0x018D80, 0x018E22};
        static const uint32_t Rts[] = {0, 0x018D7E, 0x018E20, 0x018F9C};
        charge(0x018D24, -2 + 56);
        if (doing == LIES)
            bug_lies(a, s);
        else {
            charge(Entry[doing], 22);
            if (rd16(was + HIT)) {
                bug_touched(a, s, was);
                charge(0x018F9C, 16);
            } else {
                if (doing == FALLS)
                    bug_falls(a, s);
                else if (doing == BOUNCES)
                    bug_bounces(a, s);
                else
                    bug_walks(a, s, was);
                charge(Rts[doing], 16);
            }
        }
    }
    charge(0x018D32, 16);
}

/* A wave starts: every bug over the top of the screen, further along than the last time. */
static void wave_start(void)
{
    charge(0x018B6C, 2 + 52);
    add16(WAVE_WAIT, 0xFFFF);
    for (uint32_t i = 0; i < BUG_COUNT; i++) {
        uint32_t a = bug(i), s = PART_SPRITES + 0x30 + 16 * i;
        charge(0x018B7A, 124);
        wr16(s + TYPE, 0x8061);
        wr16(s + X, rd16(a + B_X));
        wr16(a + B_X, (rd16(a + B_X) + 0x10) & 0xFF);
        wr16(s + Y, 0xFFF0);
        wr32(a + B_SPEED, 0xCCCC);
        if (!(i & 1)) {
            charge(0x018BA6, -2 + 24);
            wr32(a + B_SPEED, 0x16666);
        }
        charge(0x018BAE, 42);
    }
    charge(0x018BBE, 4 + 28);
}

/* The one after it, once every bug is gone. After the last, the fourth comes again. */
static void wave_next(void)
{
    charge(0x018C68, 4 + 20);
    for (uint32_t i = 0; i < BUG_COUNT; i++) {
        charge(0x018C72, 38);
        wr16(bug(i) + B_DOING, NOT_IN);
    }
    charge(0x018C7E, 4 + 80);
    add16(WAVE, 1);
    wr16(WAVE_IN, 0);
    wr16(WAVE_NEXT, 0);
    for (;;) {
        charge(0x018C96, 64);
        wr16(WAVE_WAIT, rd16(0x019042 + 8u * rd16(WAVE)));
        if ((int16_t)rd16(WAVE_WAIT) > 0)
            break;
        charge(0x018CA8, -2 + 30);
        wr16(WAVE, 3);
    }
}

/* $18B32 */
static void bugs_step(void)
{
    charge(0x018B32, 138);
    if (!(rd16(WAVE_WAIT) & 0x8000)) {
        charge(0x018B58, 2 + 10);
        if (rd16(WAVE_WAIT)) {
            charge(0x018B5A, -2 + 30);
            add16(WAVE_WAIT, 0xFFFF);
            charge(0x018CB2, 84);
            return;
        }
        charge(0x018B64, 22);
        if (rd16(TANK_LIFE) & 0x8000) {
            charge(0x018CB2, 84);
            return;
        }
        wave_start();
    }
    charge(0x018BC2, 30);
    if ((int16_t)rd16(WAVE_IN) < (int16_t)BUG_COUNT) {
        charge(0x018BCC, -2 + 30);
        add16(WAVE_NEXT, 0xFFFF);
        if ((int16_t)rd16(WAVE_NEXT) <= 0) {
            uint32_t order = rd32(0x019046 + 8u * rd16(WAVE));
            charge(0x018BD4, -2 + 162);
            wr16(bug(rd16(order + 2u * rd16(WAVE_IN)) - 1u) + B_DOING, FALLS);
            wr16(WAVE_NEXT, 0x1E);
            add16(WAVE_IN, 1);
        }
    }
    charge(0x018C04, 32);
    for (uint32_t i = 0; i < BUG_COUNT; i++) {
        uint32_t a = bug(i), s = PART_SPRITES + 0x30 + 16 * i;
        uint32_t was = PART_SPRITES_WERE + 0x30 + 16 * i;
        charge(0x018C0C, 22);
        if (rd16(TANK_LIFE) & 0x8000) { /* the tank is beaten, and so are they */
            charge(0x018C12, -2 + 22);
            if (rd16(a + B_DOING) != LIES) {
                charge(0x018C18, -2 + 120);
                bug_ends(a, s, was);
            }
        }
        charge(0x018C34, 18);
        bug_tile(a, s);
        charge(0x018C38, 18);
        bug_step(a, s, was);
        charge(0x018C3C, 58);
    }
    charge(0x018C52, 4 + 36);
    bool gone = true;
    for (uint32_t i = 0; i < BUG_COUNT && gone; i++) {
        charge(0x018C5A, 18);
        gone = rd16(bug(i) + B_DOING) & 0x8000;
        if (gone)
            charge(0x018C5E, -2 + 26);
    }
    if (gone)
        wave_next();
    charge(0x018CB2, 84);
}

/* $18352: it points at the player there is, or at each in turn. */
static void tank_aims(void)
{
    uint16_t on = rd16(PLAYERS_ON);
    uint32_t p = on == 1 ? 0 : on == 2 ? 1 : !rd16(TANK_PLAYER);
    unsigned extra = 0;
    charge(0x018352, 30);
    if (on != 1) {
        charge(0x01835C, -2 + 30);
        if (on != 2) {
            charge(0x018366, -2 + 22);
            extra = p ? 0 : (unsigned)-2;
        }
    }
    charge(p ? 0x018378 : 0x01836C, p ? 32 : extra + 42);
    wr16(TANK_PLAYER, (uint16_t)p);
    int16_t off = (int16_t)(rd16(player(p) + X) - rd16(TANK_X));
    charge(0x018384, 38);
    wr16(TANK_LEFT, off < 0);
    if (off < 0) {
        charge(0x01838E, -2 + 20);
        off = (int16_t)-off;
    }
    charge(0x018396, 18);
    uint16_t range = 0;
    if (off > 0x50) {
        charge(0x0183A4, 18);
        range = off > 0x80 ? 2 : 1;
    }
    static const uint32_t Set[] = {0x01839C, 0x0183AA, 0x0183B2};
    charge(Set[range], range == 2 ? 16 : -2 + 26);
    wr16(TANK_RANGE, range);
    charge(0x0183B8, 32);
    add16(TANK_PLACE, 1);
}

/* From the start of the next thing it does. */
static void tank_does(enum tank_doing doing)
{
    wr16(TANK_DOING, (uint16_t)doing);
    wr16(TRACKS_FRAME, 0);
    wr32(TRACKS_CLOCK, 0x10000);
    if (doing != GOES) {
        wr16(GUN_FRAME, 0);
        wr32(GUN_CLOCK, 0);
    }
}

/* It's time to come: at the next place, out of the dark. */
static void tank_comes(void)
{
    uint32_t at = 0x0190C6 + 8u * rd16(TANK_PLACE);
    charge(0x0182E4, 2 + 228);
    wr16(FADE_PASSES, 0xF);
    wr32(FADE_TO, 0x01DEE6);
    wr32(FADE_TO + 4, 0x01DCE6);
    wr16(FADE_ON, 1);
    wr16(FADE_BLOCK, 8);
    wr16(FADE_FROM, 8);
    wr16(SPECIAL_HIT, 0xFFFF);
    if (rd16(at) == 0xFFFF) {
        charge(0x018336, -2 + 20);
        wr16(TANK_PLACE, 0);
        at = 0x0190C6;
    }
    charge(0x01833C, 70);
    wr16(BOSS_X, rd16(at));
    wr16(TANK_X, rd16(at + 2));
    wr16(TANK_SHELLS, rd16(at + 4));
}

/* $18126 */
void tank_step(void)
{
    charge(0x018126, 30);
    if (!rd16(TANK)) {
        charge(0x018132, 2 + 26);
        if (!rd16(SPECIAL_OVER))
            tank_start();
        charge(0x018350, 16);
        return;
    }
    charge(0x0181F2, 18);
    tank_hit();
    charge(0x0181F6, 18);
    gun_step();
    charge(0x0181FA, 18);
    muzzle_step();
    charge(0x0181FE, 18);
    shells_step();
    charge(0x018202, 18);
    tracks_step();
    charge(0x018206, 18);
    bugs_step();

    uint16_t doing = rd16(TANK_DOING);
    charge(0x01820A, 26);
    if (rd16(FADE_ON)) {
        charge(0x018212, -2 + 26);
        if ((int16_t)doing < COMES) {
            charge(0x01821C, 2 + 106);
            tank_does(COMES);
        }
    } else if (charge(0x01823A, 26), rd16(FADE_OUT)) {
        charge(0x018242, -2 + 26);
        if (doing != GOES) {
            charge(0x01824C, 2 + 66);
            tank_does(GOES);
        }
    } else if (charge(0x018262, 26), doing == COMES) {
        charge(0x01826A, -2 + 26);
        charge(0x018274, 2 + 130);
        tank_does(FIRES);
        wr16(TANK_WAIT, 0);
        tank_aims();
        charge(0x018296, 30);
        wr16(SPECIAL_HIT, 0);
    } else if (charge(0x0182A2, 26), doing == GOES) {
        charge(0x0182AA, -2 + 22);
        charge(0x0182B2, 2 + 122);
        tank_does(AWAY);
        wr16(TANK_WAIT, 0x78);
    } else {
        charge(0x0182D4, 22);
        if (rd16(TANK_WAIT)) {
            charge(0x0182DC, 2 + 26);
            add16(TANK_WAIT, 0xFFFF);
            if (!rd16(TANK_WAIT))
                tank_comes();
        }
    }
    charge(0x018350, 16);
}

/* The second round's: eight alarms on the walls, four a side, which are the first of the round's
   objects. They go off in turn, and each calls in a plane, which is one of the last two. A rod
   takes 1 off an alarm's life, and a plane it brings down takes 3 off the life of the alarm that
   called it. The round is over once all eight are wrecked. */
#define ALARMS_ON 0x0F5CBCu
#define ALARM_COUNT 8u
#define ALARM_LIFE 0x0F5CD4u   /* a word an alarm */
#define ALARM_WAIT 0x0F5D3Au   /* ticks till the next one goes off */
#define ALARM_TURN 0x0F5D4Au   /* how far they are along their order, of 32 */
#define ALARMS_OUT 0x0F5D16u   /* 1: the time was up, which wrecks them all */
#define ALARM_CLOCK 0x0F5C78u  /* ticks, for the blow's colours to blink by */
#define PLANE_LIST 0x0F5D18u   /* which of four says where each alarm's plane comes from */
#define PLANE_ANGLES 0x0F5EBEu /* 16.16, for the waves of each of the two */
#define PLANE_ANGLE 0x0F5E78u
#define PLANE_HEIGHT 0x0F5EBAu /* 16.16 */
#define ROD_HIT 0x0F5942u      /* 1: a rod has touched this one */

/* What they do, by O_STEP. For an alarm, O_N is the ticks left in the blow's colours, O_TICKS how
   long it still rings, and O_WHO is WRECK at the end. For a plane, O_N is its alarm, O_TICKS the
   blows it has had, once it has counted up to 0 from the wait before it comes, and O_WHO, after a
   blow, the ticks till the next one counts. */
#define ALARM_QUIET 0x05E310u
#define ALARM_RINGS 0x05E3E8u
#define ALARM_STOPS 0x05E536u
#define ALARM_WRECKED 0x05E69Eu
#define PLANE_RIGHT 0x05EED8u
#define PLANE_LEFT 0x05ED12u
#define PLANE_UP 0x05EB88u
#define PLANE_DOWN 0x05ECCAu
#define PLANE_CRASHES 0x05EFB2u
#define WRECK 0x88

#define FIRST_PLANE 18u

static bool on_left(uint32_t a) { return a < object(4); }

static void object_does(uint32_t a, uint32_t step)
{
    wr32(a + O_STEP, step);
    start_over(a);
}

static void alarms_start(void)
{
    charge(0x05E116, 2 + 20);
    objects_hide_1();
    charge(0x05E11C, 20);
    objects_hide_2();
    charge(0x05E122, 20);
    uint16_t limit = boss_limit();
    charge(0x05E128, 288);
    for (uint32_t i = 0; i < ALARM_COUNT; i++)
        wr16(ALARM_LIFE + 2 * i, limit);
    wr16(ALARM_WAIT, 0x3C);
    wr16(ALARM_TURN, 0);
    wr32(PLANE_ANGLES, 0);
    wr32(PLANE_ANGLES + 4, 0);
    wr16(0x0F5CD0, 0); /* nothing in this round reads it */
    wr16(ALARMS_OUT, 0);
    wr16(PLANE_LIST, 0);
    for (uint32_t i = 0; i < ALARM_COUNT; i++) {
        uint32_t a = object(i);
        bool left = on_left(a);
        charge(0x05E196, 60);
        wr16(a, 0xFFFF);
        wr32(a + O_STEP, ALARM_QUIET);
        charge(left ? 0x05E1AC : 0x05E1B8, left ? 2 + 34 : 24);
        wr32(a + O_X, left ? 0x100000 : 0xF00000);
        charge(0x05E1C0, 48);
        wr16(a + O_Y, rd16(0x05E1CE + 2 * i));
        charge(0x05E1DE, 16);
        if (i < ALARM_COUNT - 1)
            charge(0x05E1E4, 2 + 30);
    }
    charge(0x05E1EE, 20);
    add16(ALARMS_ON, 1);
}

/* A plane over a player, or below one: the first for every other alarm and the second for the
   rest, unless only the other is there. The original looks at each in turn till it finds one, and
   it always does: a player with a life left has a tile, and the round stops when both are out. */
static void plane_at_player(uint32_t blk, uint32_t a, uint32_t alarm)
{
    bool first = !(alarm & 1);
    uint32_t p = first ? !rd16(PLAYER_SPRITES + TILE) : rd16(PLAYER_SPRITES + 16 + TILE) != 0;
    if (first)
        charge(blk, 2 + 34);
    if (!first || p)
        charge(blk + 0x1C, 34);
    if (!first && !p)
        charge(blk, 34);
    charge(p ? blk + 0x28 : blk + 0x0E, p ? -2 + 36 : 2 + 48);
    wr16(a + O_X, (uint16_t)(rd16(PLAYER_SPRITES + 16 * p + X) + (p ? 0 : 0x10)));
}

/* A plane for that alarm, from one of the four sides. */
static void plane_comes(uint32_t a, uint32_t alarm)
{
    static const struct {
        uint32_t blk, step, dx, dy;
    } From[4] = {{0x05EA16, PLANE_RIGHT, 0x10000, 0},
                 {0x05EA64, PLANE_LEFT, 0xFFFF0000, 0},
                 {0x05EAA2, PLANE_UP, 0, 0xFFFF0000},
                 {0x05EB14, PLANE_DOWN, 0, 0x10000}};
    charge(0x05E992, 104);
    uint32_t from = rd16(0x05E9B4 + 16u * rd16(PLANE_LIST) + 2 * alarm), blk = From[from].blk;
    charge(0x05E9F4, 56);
    charge(blk, 56);
    wr16(a, 0xFFFF);
    wr32(a + O_STEP, From[from].step);
    object_clear(a);
    charge(blk + 0x12, from < 2 ? 146 : 130);
    wr32(a + O_DX, From[from].dx);
    wr32(a + O_DY, From[from].dy);
    wr16(a + O_N, (uint16_t)alarm);
    if (from < 2) {
        wr32(a + O_X, from ? 0x1100000 : 0xFFE00000);
        wr16(a + O_Y, rd16(0x05EA54 + 2 * alarm));
    } else {
        wr32(a + O_Y, from == 2 ? 0x1080000 : 0x180000);
        wr16(a + O_TICKS, (uint16_t)-0x30);
        plane_at_player(blk + 0x42, a, alarm);
    }
    charge(0x05EA02, 10);
    charge(0x05EB86, 16);
}

/* $5E74A: the next alarm goes off, unless it's wrecked, and calls a plane if one of the two isn't
   out. */
static void alarm_next(void)
{
    charge(0x05E74A, 26);
    if (rd16(ALARM_WAIT)) {
        charge(0x05E754, 2 + 36);
        add16(ALARM_WAIT, 0xFFFF);
        return;
    }
    charge(0x05E75C, 18);
    charge(0x05E7B6, 50);
    add16(ALARM_TURN, 1);
    if ((int16_t)rd16(ALARM_TURN) >= 32) {
        charge(0x05E7C8, 2 + 20);
        wr16(ALARM_TURN, 0);
    }
    charge(0x05E7CE, 16);
    charge(0x05E760, 60);
    uint32_t turn = rd16(ALARM_TURN), alarm = rd16(0x05E776 + 2 * turn) - 1u, a = object(alarm);
    charge(0x05E7D0, 64);
    charge(alarm ? 0x05E808 + 12 * alarm : 0x05E80A, alarm ? 40 : 36);
    charge(0x05E7E2, 14);
    if (!rd16(ALARM_LIFE + 2 * alarm)) {
        charge(0x05E7E8, 2 + 16);
        return;
    }
    charge(0x05E868, 72);
    wr16(ALARM_WAIT, rd16(0x05E882 + 2 * turn));
    charge(0x05E8C2, 64);
    charge(alarm ? 0x05E910 + 8 * alarm : 0x05E8F8, alarm ? 22 : 12);
    charge(0x05E8FE, 96);
    wr32(a + O_STEP, ALARM_RINGS);
    wr16(a + O_CLOCK, 0);
    wr16(a + O_FRAME, 0);
    wr16(a + O_TICKS, rd16(ALARM_WAIT));
    charge(0x05E8D4, 10);

    charge(0x05E950, 8);
    for (uint32_t i = FIRST_PLANE;; i++) {
        charge(0x05E954, 58);
        if (!rd16(object(i))) {
            charge(0x05E970, 26);
            if (!rd16(PLANE_LIST)) { /* and again the next time, if it's the first */
                charge(0x05E97A, 2 + 34);
                uint16_t list = game_random(4);
                charge(0x05E986, 32);
                wr16(PLANE_LIST, list);
            }
            plane_comes(object(i), alarm);
            return;
        }
        charge(0x05E966, 2 + 22);
        if (i == OBJECT_COUNT - 1)
            break;
    }
    charge(0x05E96E, -2 + 16);
}

/* $5E218: whether they're all wrecked, or the time is up, which wrecks them. The original looks
   for each player here, and then does the same either way. */
static void alarms_left(void)
{
    charge(0x05E218, 26);
    if (!rd16(SPECIAL_TIME)) {
        charge(0x05E222, 2 + 18);
        charge(0x05E286, 26);
        if (!rd16(ALARMS_OUT)) {
            charge(0x05E290, 2 + 18);
            for (uint32_t i = 0; i < ALARM_COUNT; i++) {
                charge(0x05E298, 34);
                if (rd32(object(i) + O_STEP) != ALARM_WRECKED) {
                    charge(0x05E2A4, 2 + 88);
                    object_does(object(i), ALARM_WRECKED);
                }
                charge(0x05E2C4, 38);
            }
            charge(0x05E2D2, -2 + 156);
            for (uint32_t i = 0; i < ALARM_COUNT; i++)
                wr16(ALARM_LIFE + 2 * i, 0);
            add16(ALARMS_OUT, 1);
        }
        charge(0x05E30C, 16);
    }
    charge(0x05E226, 26);
    if (!rd16(SPECIAL_OVER)) {
        uint16_t all = WRECK;
        charge(0x05E230, 2 + 24);
        for (uint32_t i = 0; i < ALARM_COUNT; i++) {
            charge(0x05E23C, 50);
            all &= rd16(object(i) + O_WHO);
        }
        charge(0x05E24E, -2 + 18);
        if (all == WRECK) {
            unsigned extra = 0;
            charge(0x05E256, 2 + 26);
            if (!rd16(ALARMS_OUT)) {
                charge(0x05E260, 2 + 34);
                charge(0x05E26E, (rd16(PLAYER_SPRITES + TILE) ? 2 : 0) + 34);
                extra = rd16(PLAYER_SPRITES + 16 + TILE) ? 2 : 0;
            }
            charge(0x05E27C, extra + 20);
            wr16(SPECIAL_OVER, 1);
        }
    }
    charge(0x05E284, 16);
}

/* $5E108 */
void alarms_step(void)
{
    charge(0x05E108, 122);
    if (!rd16(ALARMS_ON))
        alarms_start();
    charge(0x05E1F4, 18);
    alarm_next();
    charge(0x05E1F8, 18);
    charge(0x05E30E, 16);
    charge(0x05E1FC, 18);
    alarms_left();
    charge(0x05E200, 176);
    add16(ALARM_CLOCK, 1);
    add16(0x0F5C7A, 1); /* these two only count */
    add16(0x0F5C8E, 1);
}

/* O_WHO for whose rod's type hit is. */
static void rod_whose(uint32_t test, uint32_t first, uint32_t second, uint32_t a, uint16_t hit)
{
    uint16_t by = hit & 0xF0;
    if (by != 0x20)
        charge(test, 2 + 18);
    charge(by == 0x40 ? second : first, by == 0x40 ? 16 : by == 0x20 ? 26 : 2 + 26);
    wr16(a + O_WHO, by == 0x40 ? 0x20 : 0x10);
}

/* $5F084: ROD_HIT for an alarm, but not in the blow's colours. Only the last sprite of a rod
   before its end counts, the second player's first. The original's check that it's there at all
   is left out. */
static void alarm_touched(uint32_t a)
{
    static const struct {
        uint32_t blk, hit;
    } Rod[2] = {{0x05F0AC, 0x05F17E}, {0x05F084, 0x05F124}};
    for (uint32_t p = 2; p--;) {
        uint32_t rod = ROD_SPRITES + 0x40 * p + 0x20, blk = Rod[p].blk;
        bool right = rd16(rod + FLAGS) & FACING;
        charge(blk, p ? 134 : 38);
        charge(right ? 0x05F0BC - 0x24 * p : 0x05F0C8 - 0x24 * p, right ? 2 + 34 : 24);
        wr32(rod + BOXES, right ? 0x02080C : 0x020816);
    }
    charge(0x05F0D0, 42);
    wr16(ROD_HIT, 0);
    if (!rd16(a + O_N)) {
        charge(0x05F0E0, 2 + 18);
        charge(0x05F0EA, 22);
        if (rd16(a) != 0xFFFF) {
            uint32_t was = SPRITES_WERE + (uint32_t)(int16_t)((rd16(a) - 1) << 4);
            charge(0x05F0F2, 2 + 114);
            for (uint32_t p = 2; p--;) {
                sprites_collide(was, ROD_SPRITES + 0x40 * p + 0x20);
                charge(p ? 0x05F116 : 0x05F172, 38);
                uint16_t hit = rd16(was + HIT);
                if (hit) {
                    uint32_t blk = Rod[p].hit;
                    charge(blk, (p ? 2 : -2) + 58);
                    wr16(ROD_HIT, 1);
                    rod_whose(blk + 0x18, blk + 0x20, blk + 0x2A, a, hit);
                    charge(blk + 0x30, p ? 16 : 26);
                    wr16(was + HIT, 0);
                    break;
                }
                if (p)
                    charge(0x05F15E, 64);
            }
        }
    }
    charge(0x05F158, 116);
}

/* $5E668: 1 off its life. True if that was the last. */
static bool alarm_struck(uint32_t a)
{
    uint32_t life = ALARM_LIFE + (a - OBJECTS) / 0x10;
    bool last = false;
    charge(0x05E668, 168);
    if (rd16(life)) {
        charge(0x05E688, 2 + 32);
        add16(life, 0xFFFF);
        last = !rd16(life);
        if (last)
            charge(0x05E694, 2 + 8);
    }
    charge(0x05E698, 116);
    return last;
}

/* An alarm that's quiet, rings or stops. */
static uint32_t alarm_step(uint32_t step, uint32_t a, uint32_t s)
{
    bool left = on_left(a);
    uint32_t hit;
    charge(step, 38);
    add16(OBJECTS_DRAWN, 1);
    alarm_touched(a);
    charge(step + 0x0A, 118);
    look(s, 0x020916, 8);
    place(a, s);
    if (rd16(a + O_N)) {
        charge(step + 0x32, 2 + 34);
        if (rd16(ALARM_CLOCK) & 1) {
            charge(step + 0x40, 2 + 32);
            wr16(s + FLAGS, 9);
            add16(a + O_N, 0xFFFF);
        }
    }
    if (step == ALARM_QUIET) {
        hit = 0x05E38A;
        charge(0x05E35A, 24);
        charge(left ? 0x05E364 : 0x05E36E, left ? 2 + 26 : 16);
        wr16(s + TILE, left ? 0xC41 : 0xC55);
        charge(0x05E374, 62);
        s = drawn(a, s, 0);
    } else if (step == ALARM_RINGS) {
        hit = 0x05E4D8;
        charge(0x05E432, 62);
        add16(a + O_TICKS, 0xFFFF);
        if (animate_on(0x05E446, a, 8, 4)) {
            charge(0x05E45A, 2 + 16);
            wr16(a + O_FRAME, 2);
        }
        charge(0x05E460, 24);
        charge(left ? 0x05E46A : 0x05E488, (left ? 2 : 0) + 64);
        wr16(s + TILE, frame_tile(left ? 0x05E480 : 0x05E49E, a));
        charge(0x05E4A6, 58);
        s = drawn(a, s, 0);
        if (!rd16(a + O_TICKS)) {
            charge(0x05E4BA, 2 + 72);
            wr32(a + O_STEP, ALARM_STOPS);
            wr16(a + O_CLOCK, 0);
            wr16(a + O_FRAME, 0);
        }
        charge(0x05E4CE, 26);
    } else {
        hit = 0x05E60A;
        charge(0x05E580, 62);
        add16(a + O_TICKS, 1);
        if (animate_on(0x05E594, a, 8, 4)) {
            charge(0x05E5A8, 2 + 16);
            wr16(a + O_FRAME, 3);
        }
        charge(0x05E5AE, 24);
        charge(left ? 0x05E5B8 : 0x05E5D6, (left ? 2 : 0) + 64);
        wr16(s + TILE, frame_tile(left ? 0x05E5CE : 0x05E5EC, a));
        charge(0x05E5F4, 62);
        s = drawn(a, s, 0);
    }
    if (rd16(ROD_HIT)) {
        charge(hit, 2 + 20);
        charge(0x04D882, 22);
        object_points(a, 0x100);
        charge(hit + 0x06, 18);
        bool last = alarm_struck(a);
        charge(hit + 0x0A, 14);
        if (!last) {
            charge(hit + 0x10, 2 + 52);
            wr16(SOUND_REQUEST, 0x342);
            wr16(a + O_N, 8);
            return s;
        }
        charge(hit + 0x20, 146);
        wr16(SOUND_REQUEST, 0x230);
        object_does(a, ALARM_WRECKED);
    }
    charge(hit + 0x5C, 16);
    return s;
}

/* $5E69E: it blows up, and the wreck stays. */
static uint32_t alarm_wrecked_step(uint32_t a, uint32_t s)
{
    bool left = on_left(a);
    charge(0x05E69E, 138);
    add16(OBJECTS_DRAWN, 1);
    place(a, s);
    wr16(s + FLAGS, 8);
    add16(a + O_TICKS, 1);
    if (animate_on(0x05E6CA, a, 8, 7)) {
        charge(0x05E6DE, 2 + 32);
        wr16(a + O_FRAME, 6);
        wr16(a + O_WHO, WRECK);
    }
    charge(0x05E6EA, 24);
    charge(left ? 0x05E6F4 : 0x05E718, (left ? 2 : 0) + 64);
    wr16(s + TILE, frame_tile(left ? 0x05E70A : 0x05E72E, a));
    charge(0x05E73C, 52);
    return drawn(a, s, 0);
}

/* $5F1B4: the same for a plane, by what the collisions found, but not for a while after a blow.
   The first blow is always put down to player 1. A slip of the original's: each slot has a sprite
   here, but the planes are drawn at the first ones free, so the second slot's can't be hit while
   it's the only one. */
static void plane_touched(uint32_t a)
{
    charge(0x05F1B4, 138);
    wr16(ROD_HIT, 0);
    if (rd16(a + O_WHO)) {
        charge(0x05F1C8, 2 + 26);
        add16(a + O_WHO, 0xFFFF);
    } else if (charge(0x05F1D0, 18), charge(0x05F1DA, 22), rd16(a) != 0xFFFF) {
        bool second = a != object(FIRST_PLANE);
        uint32_t was = PLANE_SPRITES + (second ? 16 : 0);
        charge(0x05F1E2, 2 + 24);
        charge(second ? 0x05F1F6 : 0x05F1EC, second ? 12 : 2 + 22);
        charge(0x05F1FC, 22);
        if (rd16(was + HIT)) {
            charge(0x05F204, 2 + 46);
            wr16(ROD_HIT, 1);
            if (!rd16(a + O_TICKS)) {
                charge(0x05F216, 2 + 26);
                wr16(a + O_WHO, 0x10);
            } else {
                charge(0x05F220, 38);
                rod_whose(0x05F230, 0x05F238, 0x05F242, a, rd16(was + HIT));
            }
            charge(0x05F248, 16);
            wr16(was + HIT, 0);
        }
    }
    charge(0x05F24C, 116);
}

/* $5EF20: a plane comes down, and so may the alarm that called it. */
static void plane_downed(uint32_t a)
{
    uint32_t alarm = rd16(a + O_N), life = ALARM_LIFE + 2 * alarm, b = object(alarm);
    charge(0x05EF20, 242);
    wr16(b + O_N, 8);
    add16(life, (uint16_t)-3);
    if ((int16_t)rd16(life) <= 0) {
        charge(0x05EF54, 2 + 46);
        wr16(life, 0);
        if (rd32(b + O_STEP) != ALARM_WRECKED) {
            charge(0x05EF64, 2 + 108);
            wr16(SOUND_REQUEST, 0x230);
            object_does(b, ALARM_WRECKED);
        }
    }
    charge(0x05EF8C, 116);
}

/* A plane goes straight up or down once its wait is over, or across in waves. The second blow
   brings it down. */
static void plane_step(uint32_t step, uint32_t a)
{
    bool across = step == PLANE_RIGHT || step == PLANE_LEFT;
    uint32_t s = rd32(PLANE_NEXT), end = across ? 0x05EE4A : 0x05EC3C;
    uint16_t way = step == PLANE_RIGHT ? 0x40 : step == PLANE_DOWN ? 0x80 : 0;
    charge(step, 154);
    add16(OBJECTS_DRAWN, 1);
    plane_touched(a);
    charge(step + 0x14, 82);
    look(s, 0x020916, way | 0xA);
    if (rd16(a + O_TICKS) == 1) { /* it blinks after the first */
        charge(step + 0x32, 2 + 30);
        if (rd16(a + O_WHO) & 1) {
            charge(step + 0x3E, 2 + 16);
            wr16(s + FLAGS, way | 4);
        }
    }
    if (way)
        charge(step + 0x44, 10);
    charge(across ? 0x05ED56 : 0x05EBCC, across ? 84 : 86);
    add32(a + O_X, rd32(a + O_DX));
    wr16(s + X, rd16(a + O_X));
    if (across) {
        bool second = a != object(FIRST_PLANE);
        uint32_t angle = PLANE_ANGLES + (second ? 4 : 0);
        charge(second ? 0x05ED88 : 0x05ED6E, second ? 68 : 2 + 78);
        add32(angle, 0x18000);
        wr16(PLANE_ANGLE, rd16(angle));
        charge(0x05ED9E, 102);
        uint32_t off = sine(0x05EDC0, rd16(PLANE_ANGLE));
        charge(0x05EDD0, 94);
        charge(0x05EDE6, (off & 0xF0000000 ? 2 : 0) + 28);
        off = swing_times(off, 24);
        charge(0x05EDF0, 136);
        wr32(PLANE_HEIGHT, ((uint32_t)rd16(a + O_Y) << 16) - off);
        wr16(s + Y, rd16(PLANE_HEIGHT));
        animate(0x05EE1E, a, 4, 2);
        charge(0x05EE38, 62);
        wr16(s + TILE, frame_tile(0x05EE7C, a));
    } else {
        if (rd16(a + O_TICKS) & 0x8000) {
            charge(0x05EBE4, 2 + 26);
            add16(a + O_TICKS, 1);
        } else {
            charge(0x05EBEC, 40);
            add32(a + O_Y, rd32(a + O_DY));
        }
        charge(0x05EBF4, 66);
        wr16(s + Y, rd16(a + O_Y));
        animate(0x05EC0A, a, 4, 2);
        charge(0x05EC24, 82);
        wr16(s + TILE, frame_tile(0x05EC6E, a));
        wr16(a, rd16(OBJECTS_DRAWN));
    }
    touch_sides(a);
    charge(end, 26);
    if (rd16(TOUCHED)) {
        charge(end + 0x0A, 2 + 96);
        wr16(a, 0);
        start_over(a);
        add16(PLANES_GONE, 1);
    } else {
        charge(end + 0x36, 82);
        add32(PLANE_NEXT, 16);
        wr16(a, rd16(OBJECTS_DRAWN));
        if (rd16(ROD_HIT)) {
            charge(end + 0x4E, -2 + 42);
            add16(a + O_TICKS, 1);
            if (rd16(a + O_TICKS) == 2) {
                charge(end + 0x5A, -2 + 20);
                charge(0x04D882, 22);
                object_points(a, 0x100);
                charge(end + 0x60, 38);
                wr16(SOUND_REQUEST, 0x230);
                plane_downed(a);
                charge(end + 0x6C, 98);
                object_does(a, PLANE_CRASHES);
            }
        }
    }
    charge(end + 0x2C, 116);
}

/* $5EFB2: the blast it goes in. What the original has for one that leaves a fruit is left out:
   O_WHO never says so. */
static void plane_crash_step(uint32_t a)
{
    uint32_t s = rd32(PLANE_NEXT);
    charge(0x05EFB2, 298);
    add16(OBJECTS_DRAWN, 1);
    look(s, 0, 0xA);
    place(a, s);
    if (animate_on(0x05EFFA, a, 8, 3)) {
        charge(0x05F00E, 2 + 38);
        charge(0x05F01E, 2 + 20);
        object_leave(a, s);
        charge(0x05F024, 50);
        add16(PLANES_GONE, 1);
        wr16(SPECIAL_HIT, 0);
    } else {
        charge(0x05F05C, 42);
        wr16(s + TILE, frame_tile(0x05F07E, a));
        charge(0x05F068, 56);
        add32(PLANE_NEXT, 16);
        wr16(a, rd16(OBJECTS_DRAWN));
    }
    charge(0x05F078, 116);
}

/* The second round's objects: false if what this one's doing isn't one of these. *s is where its
   sprite goes, and then the next one's, but the planes have their own. */
bool alarm_object_step(uint32_t step, uint32_t a, uint32_t *s)
{
    switch (step) {
    case ALARM_QUIET:
    case ALARM_RINGS:
    case ALARM_STOPS:
        *s = alarm_step(step, a, *s);
        return true;
    case ALARM_WRECKED:
        *s = alarm_wrecked_step(a, *s);
        return true;
    case PLANE_RIGHT:
    case PLANE_LEFT:
    case PLANE_UP:
    case PLANE_DOWN:
        plane_step(step, a);
        return true;
    case PLANE_CRASHES:
        plane_crash_step(a);
        return true;
    default:
        return false;
    }
}
