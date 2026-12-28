/* What episode 2's special rounds have in place of the flowers: a tank, its shells, and the bugs
   that drop in; the alarms, and the planes they call; two robots with their globes; a brain with
   two arms of beads; and the orbs of the last one, which comes after episode 1's ending too.
   Charges as in game.c. */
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

/* The same for one that's gone for good. */
static void sprite_gone(uint32_t s)
{
    wr32(s + TYPE, 0); /* and HIT */
    wr32(s + BOXES, 0);
    sprite_off(s);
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

/* The first n of the blasts' sprites, once they're over. To go on to the next one the original
   adds the long at $10, where it means $10: so only the first is cleared, and n - 1 places that
   aren't theirs. */
static void blasts_clear(uint32_t blk, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = ENEMY_SPRITES + i * rd32(0x000010);
        charge(blk, 92);
        wr16(s + FLAGS, 0);
        wr16(s + X, 0x180); /* twice: its y is left */
        wr16(s + TILE, 0);
    }
}

/* What's left once it has blown up. The original clears only the first shell and the first bug. */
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
    blasts_clear(0x0186A4, 7);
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
            sprite_gone(s);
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

/* The third round's: two robots, one the other's mirror, which share the blows they've had. They
   come in, circle, and throw a globe at a player they're in line with. Once they're level, each on
   its side, they join in the middle, part a little, fire eight globes at once, and go back to
   where they were. */
#define ROBOTS 0x0F53CEu /* 2 of $30 bytes */
#define ROBOT_SIZE 0x30u
#define R_SIDE 0x2 /* 0: the left one, 1: the right one */
#define R_DOING 0x4
#define R_FRAME 0x6
#define R_CLOCK 0x8  /* 16.16, as all of its clocks are */
#define R_ANGLE 0xC  /* of its circle, 16.16 */
#define R_WAIT 0x12  /* ticks till it circles on */
#define R_PART 0x14  /* what a tick moves it, 16.16, X and then Y; the fraction stays */
#define R_FROM 0x1C  /* where it was before they joined, likewise */
#define R_TO_X 0x20  /* only kept */
#define R_TO_Y 0x22  /* how far it goes from the other one */
#define R_STAGE 0x24 /* of its blasts */
#define R_BLAST_FRAME 0x26
#define R_BLAST_CLOCK 0x28
#define ROBOT_BLOWS 0x0F542Eu /* -1 once they're beaten */
#define ROBOTS_LIT 0x0F5430u  /* ticks till the next blow counts */

enum robot_doing { COMES_IN, CIRCLES, THROWS, JOINS, DRAWS_APART, FIRE_ALL, CLOSES, GOES_BACK };

#define MIDDLE_X 0x90
#define MIDDLE_Y 0x80
static const uint16_t Middle[2] = {MIDDLE_X, MIDDLE_Y};

/* The globes, 16 of $22 bytes. */
#define GLOBES 0x0F5432u
#define GLOBE_COUNT 16u
#define GLOBE_SIZE 0x22u
#define G_DOING 0x0 /* 0 it isn't there, 1 to 8 the way it goes, or 9 it stays */
#define G_WAY 0x2   /* 1 to 8: right, and on round by way of up */
#define G_FROM 0x4  /* where it started: only kept */
#define G_PART 0x8  /* as R_PART */
#define G_LOOK 0x10 /* 0 thrown, 1 one of the eight, or 2 to 5 at random, once they're beaten */
#define G_STAGE 0x12
#define G_CLOCK 0x14
#define G_FRAME 0x18

enum globe_stage { SWELLS, FLIES, BURSTS };

static uint32_t robot(uint32_t i) { return ROBOTS + ROBOT_SIZE * i; }
static uint32_t globe(uint32_t i) { return GLOBES + GLOBE_SIZE * i; }
static bool robots_beaten(void) { return rd16(ROBOT_BLOWS) & 0x8000; }

/* Whole pixels to move by this tick. */
static uint16_t part_moves(uint32_t part, uint32_t speed)
{
    add32(part, speed);
    uint16_t d = rd16(part);
    if (d)
        wr16(part, 0);
    return d;
}

static void globe_set(uint32_t a, uint32_t s, uint16_t look, uint16_t way, uint16_t x, uint16_t y)
{
    wr16(a + G_LOOK, look);
    wr16(a + G_STAGE, SWELLS);
    wr16(a + G_DOING, 9);
    wr16(a + G_WAY, way);
    wr16(a + G_FROM, x);
    wr16(a + G_FROM + 2, y);
    wr16(s + FLAGS, 0xD);
    wr16(s + X, x);
    wr16(s + Y, y);
}

/* $1A3B6: a globe that way, into the first free slot. Once they're beaten it does no harm. */
static void globe_new(uint16_t way, uint16_t x, uint16_t y)
{
    bool beaten = robots_beaten();
    uint32_t test = beaten ? 0x01A488 : 0x01A3D8, next = beaten ? 0x01A4C6 : 0x01A40E;
    unsigned extra = 4;
    charge(0x01A3B6, 74);
    if (!beaten)
        charge(0x01A3C4, 2 + 14);
    charge(beaten ? 0x01A478 : 0x01A3C8, beaten ? 32 : -2 + 32);
    for (uint32_t i = 0; i < GLOBE_COUNT; i++) {
        uint32_t a = globe(i), s = PART_SPRITES + 16 * i;
        charge(test, 18);
        if (!rd16(a)) {
            uint16_t look = 0;
            if (beaten) {
                charge(0x01A48C, -2 + 32);
                look = game_random(4) + 2;
                charge(0x01A498, 134);
            } else {
                charge(0x01A3DC, -2 + 142);
                wr16(s + TYPE, 0x8061);
            }
            globe_set(a, s, look, way, x, y);
            extra = 0;
            break;
        }
        charge(next, 42);
    }
    if (extra && !beaten) {
        charge(0x01A41E, 4 + 10);
        extra = 0;
    }
    charge(0x01A4D6, extra + 68);
}

/* The same for the eight at once, into the first eight slots, whatever is there. */
static void globes_burst(void)
{
    charge(0x01A3B6, 74);
    charge(0x01A3C4, 2 + 14);
    charge(0x01A422, 40);
    for (uint32_t i = 0; i < 8; i++) {
        uint32_t s = PART_SPRITES + 16 * i;
        charge(0x01A436, 178);
        wr16(s + TYPE, 0x8061);
        globe_set(globe(i), s, 1, (uint16_t)(i + 1), 0x78, 0x60);
    }
    charge(0x01A476, 4 + 10);
    charge(0x01A4D6, 68);
}

/* Where a globe goes in a tick, faster once they're beaten: up or down, then along. */
static void globe_moves(uint32_t a, uint32_t s)
{
    static const int8_t Way[10][2] = {{0, 0},  {1, 0},  {1, -1}, {0, -1}, {-1, -1},
                                      {-1, 0}, {-1, 1}, {0, 1},  {1, 1},  {0, 0}};
    bool beaten = robots_beaten();
    uint32_t doing = rd16(a + G_DOING), later = beaten ? 0xD2 : 0; /* laid out alike */
    uint32_t blk = rd32((beaten ? 0x01A6FC : 0x01A62A) + 4 * doing);
    bool slants = Way[doing][0] && Way[doing][1];
    uint32_t speed = slants ? (beaten ? 0x18000 : 0x10000) : beaten ? 0x21999 : 0x16666;
    uint16_t d[2] = {0, 0};
    for (uint32_t axis = 2; axis--;) {
        if (!Way[doing][axis])
            continue;
        charge(blk, 30);
        charge(later + (axis ? 0x01A6EC : 0x01A6DC), 46);
        d[axis] = part_moves(a + G_PART + 4 * axis, Way[doing][axis] < 0 ? 0u - speed : speed);
        charge(later + (axis ? 0x01A6F6 : 0x01A6E6), -2 + 16); /* it always moves by some */
        charge(later + (axis ? 0x01A6FA : 0x01A6EA), 16);
        blk += 0x0A;
    }
    charge(blk, 16);
    charge(0x01A516, 74);
    add16(s + X, d[0]);
    add16(s + Y, d[1]);
}

static bool globe_out(uint32_t s)
{
    int16_t x = (int16_t)rd16(s + X), y = (int16_t)rd16(s + Y);
    if (x >= 0x100)
        return true;
    charge(0x01A52C, -2 + 18);
    if (x <= -0x10)
        return true;
    charge(0x01A532, -2 + 18);
    if (y <= -0x10)
        return true;
    charge(0x01A538, -2 + 18);
    if (y >= 0xD4)
        return true;
    charge(0x01A53E, -2 + 10);
    return false;
}

/* Its next tile. Each list ends with -1 where it flies next, -2 to start again, or -3 once it's
   gone. */
static void globe_tile(uint32_t a, uint32_t s)
{
    for (;;) {
        uint32_t looks = rd32(0x01A7CE + 4u * rd16(a + G_LOOK));
        uint16_t tile = rd16(rd32(looks + 4u * rd16(a + G_STAGE)) + 2u * rd16(a + G_FRAME));
        charge(0x01A572, 140);
        if (tile == 0xFFFF) {
            charge(0x01A59A, -2 + 58);
            wr16(a + G_FRAME, 0);
            wr16(a + G_DOING, rd16(a + G_WAY));
            wr16(a + G_STAGE, FLIES);
            continue;
        }
        charge(0x01A5AA, 28);
        if (tile == 0xFFFE) {
            charge(0x01A5B2, -2 + 26);
            wr16(a + G_FRAME, 0);
            continue;
        }
        charge(0x01A5B8, 28);
        if (tile == 0xFFFD) {
            charge(0x01A5C0, -2 + 24);
            for (uint32_t i = 0; i < GLOBE_SIZE / 2; i++)
                charge(0x01A5C8, 22);
            wr16(a + G_DOING, 0); /* each time: the original means to go on to the rest */
            charge(0x01A5CE, 4 + 138);
            sprite_gone(s);
            return;
        }
        charge(0x01A5EE, 120);
        wr16(s + TILE, tile & 0xFFF);
        wr16(s + FLAGS, (rd16(s + FLAGS) & 0xFF0F) | (tile & 0xF000) >> 8);
        add16(a + G_FRAME, 1);
        return;
    }
}

/* $1A4DC */
static void globes_step(void)
{
    charge(0x01A4DC, 88);
    for (uint32_t i = 0; i < GLOBE_COUNT; i++) {
        uint32_t a = globe(i), s = PART_SPRITES + 16 * i;
        charge(0x01A4F0, 38);
        if (robots_beaten())
            charge(0x01A4FE, -2 + 12);
        charge(0x01A504, 18);
        if (rd16(a)) {
            charge(0x01A50A, 2 + 52);
            globe_moves(a, s);
            if (globe_out(s)) {
                charge(0x01A540, 26);
                if (rd16(a + G_STAGE) != BURSTS) {
                    charge(0x01A548, -2 + 68);
                    wr16(a + G_DOING, 9);
                    wr16(a + G_FRAME, 0);
                    wr32(a + G_CLOCK, 0x10000);
                    wr16(a + G_STAGE, BURSTS);
                }
            }
            charge(0x01A55E, 54);
            if (clock_due(a + G_CLOCK, 0x9999)) {
                charge(0x01A56E, 2 + 16);
                globe_tile(a, s);
            }
        }
        charge(0x01A614, 42);
    }
    charge(0x01A624, 4 + 76);
}

/* A robot along one axis at that speed, but not past `to`: true where it gets there. From blk on,
   the original's code for it is laid out alike, but for a place that's fixed, which it doesn't
   have to load. more is what else it does once it's there, and extra falling through to it. */
static bool robot_slides(uint32_t blk, unsigned extra, uint32_t a, uint32_t s, uint32_t axis,
                         uint32_t speed, uint16_t to, bool fixed, unsigned more)
{
    uint32_t at = s + X + 2 * axis;
    charge(blk, extra + 54);
    uint16_t d = part_moves(a + R_PART + 4 * axis, speed);
    if (!d)
        return false;
    charge(blk + 0x0E, -2 + (fixed ? 58 : 66));
    add16(at, d);
    int16_t is = (int16_t)rd16(at);
    if (speed & 0x80000000 ? is > (int16_t)to : is < (int16_t)to)
        return false;
    charge(blk + (fixed ? 0x1E : 0x20), -2 + (fixed ? 16 : 12) + more);
    wr16(at, to);
    return true;
}

#define SPEED 0xCCCCu

/* Along both to a place, sideways only the way it's on: true once it's there. blk is as there,
   and then test is where the original goes on to the height. */
static bool robot_goes(uint32_t blk, uint32_t test, uint32_t a, uint32_t s, bool right,
                       const uint16_t to[2], bool fixed)
{
    uint32_t on = right ? SPEED : 0u - SPEED, wide = fixed ? 0 : 2;
    bool clears = fixed && right; /* only there does it lose the fraction too */
    if (robot_slides(blk, 0, a, s, 0, on, to[0], fixed, clears ? 24 : 0) && clears)
        wr32(a + R_PART, 0);
    charge(test, fixed ? 26 : 34);
    int16_t y = (int16_t)rd16(s + Y), to_y = (int16_t)to[1];
    if (right ? y > to_y : y < to_y)
        robot_slides(test + 0x2E + wide, 0, a, s, 1, 0u - on, to[1], fixed, 0);
    else
        robot_slides(test + 0x08 + wide, (unsigned)-2, a, s, 1, on, to[1], fixed, 10);
    charge(test + 0x52 + wide, fixed ? 26 : 34);
    if (rd16(s + X) != to[0])
        return false;
    charge(test + 0x5A + 2 * wide, -2 + (fixed ? 26 : 34));
    return rd16(s + Y) == to[1];
}

/* $19D5A: it throws a globe at a player it's level with, or over or under, and at least $40
   away. */
static void robot_aims(uint32_t a, uint32_t s)
{
    const int16_t at[2] = {(int16_t)(rd16(s + X) - 0x10), (int16_t)(rd16(s + Y) - 0x10)};
    uint16_t way = 0;
    charge(0x019D5A, 210);
    for (uint32_t p = 0; p < 2 && !way; p++) {
        if (p)
            charge(0x019DCA, 22);
        if (!rd16(player(p) + TILE))
            continue;
        for (uint32_t axis = 0; axis < 2 && !way; axis++) { /* in line that way */
            uint32_t blk = 0x019D8A + 0x46 * p + 0x20 * axis;
            int16_t in = (int16_t)rd16(player(p) + X + 2 * axis);
            int16_t to = (int16_t)rd16(player(p) + Y - 2 * axis), from = at[!axis];
            int16_t off = (int16_t)(from - to);
            charge(blk, (axis ? 0 : -2) + 14);
            if (at[axis] != in)
                continue;
            charge(blk + 0x04, -2 + 18);
            if (from < to) {
                charge(blk + 0x0A, -2 + 4);
                off = (int16_t)-off;
            }
            charge(blk + 0x0C, 18);
            if (off < 0x40)
                continue;
            charge(blk + 0x12, -2 + 22);
            way = axis ? 5 : 3;
            if (from < to) {
                charge(blk + 0x1A, -2 + 18);
                way = axis ? 1 : 7;
            }
        }
    }
    if (way) {
        charge(0x019E12, 26);
        charge(0x019E1A, -2 + 50);
        globe_new(way, (uint16_t)(at[0] - 8), (uint16_t)(at[1] - 8));
        charge(0x019E2E, 32);
        wr16(a + R_DOING, THROWS);
        wr16(a + R_WAIT, 0x3C);
    } else
        charge(0x019E10, 10);
    charge(0x019E3A, 108);
}

/* A fifth as much again. */
static uint32_t fifth_more(uint32_t d)
{
    int32_t v = (int32_t)d;
    return d + (uint32_t)(v >> 3) + (uint32_t)(v >> 4) + (uint32_t)(v >> 6);
}

/* $19C08, $19CC0: they go round opposite ways, the left one on a wider circle, and faster. */
static void robot_circles(uint32_t a, uint32_t s, bool left)
{
    uint32_t blk = left ? 0x019C08 : 0x019CC0, i = rd16(a + R_ANGLE) & 0xFF;
    charge(blk, 86);
    if (i >= 0x80) {
        charge(blk + 0x1A, -2 + 16);
        i = 0x100 - i;
    }
    uint32_t d = cosine(i);
    charge(blk + 0x22, left ? 180 : 110);
    uint16_t dx = part_moves(a + R_PART, left ? 0u - fifth_more(d) : d);
    blk = left ? 0x019C4E : 0x019CF6;
    if (dx)
        charge(blk, -2 + 32);
    add16(s + X, dx);
    charge(blk + 0x08, 90);
    d = sine(blk + 0x24, rd16(a + R_ANGLE));
    charge(blk + 0x34, left ? 174 : 110);
    uint16_t dy = part_moves(a + R_PART + 4, left ? fifth_more(d) : d);
    blk = left ? 0x019CA4 : 0x019D3E;
    if (dy)
        charge(blk, -2 + 32);
    add16(s + Y, dy);
    charge(blk + 0x08, 70);
    add32(a + R_ANGLE, left ? 0x9999 : 0x8000);
    wr16(a + R_ANGLE, rd16(a + R_ANGLE) & 0xFF);
    robot_aims(a, s);
    charge(blk + 0x1A, 16);
}

/* $19B3A */
static void robot_step(uint32_t a, uint32_t s)
{
    uint16_t doing = rd16(a + R_DOING);
    bool left = !rd16(a + R_SIDE);
    uint32_t blk = rd32((left ? 0x019B68 : 0x019B88) + 4u * doing);
    charge(0x019B3A, 26);
    if (robots_beaten()) {
        charge(0x019B5E, 16);
        return;
    }
    charge(0x019B42, -2 + 108);
    switch (doing) {
    case COMES_IN:
        if (robot_slides(blk, 0, a, s, 1, 0x6666, 0x38, true, 40)) {
            wr16(a + R_DOING, CIRCLES);
            wr32(a + R_PART + 4, 0);
        }
        charge(blk + 0x2E, 16);
        break;
    case CIRCLES:
        robot_circles(a, s, left);
        break;
    case THROWS:
        charge(blk, 22);
        charge(blk + (rd16(a + R_WAIT) ? 0x0E : 0x06), rd16(a + R_WAIT) ? 16 : -2 + 26);
        if (rd16(a + R_WAIT))
            add16(a + R_WAIT, 0xFFFF);
        else
            wr16(a + R_DOING, CIRCLES);
        charge(blk + 0x12, 16);
        break;
    case JOINS: {
        uint32_t test = blk + (left ? 0x28 : 0x24);
        if (robot_goes(blk, test, a, s, left, Middle, true)) {
            charge(test + 0x62, -2 + 100);
            wr16(a + R_TO_X, MIDDLE_X);
            wr16(a + R_TO_Y, left ? MIDDLE_Y - 0x20 : MIDDLE_Y + 0x20);
            wr32(a + R_PART, 0);
            wr32(a + R_PART + 4, 0);
        }
        charge(test + 0x7C, 16);
        break;
    }
    case DRAWS_APART:
        if (robot_slides(blk, 0, a, s, 1, left ? 0u - SPEED : SPEED, rd16(a + R_TO_Y), false, 24))
            wr32(a + R_PART + 4, 0);
        charge(blk + 0x28, 16);
        break;
    case FIRE_ALL:
        charge(blk, 48);
        wr16(a + R_TO_Y, (uint16_t)(rd16(s + Y) + (left ? 0x20 : -0x20)));
        break;
    case CLOSES:
        if (robot_slides(blk, 0, a, s, 1, left ? SPEED : 0u - SPEED, rd16(a + R_TO_Y), false, 40)) {
            wr32(a + R_PART + 4, 0);
            add16(a + R_DOING, 1);
        }
        charge(blk + 0x2C, 16);
        break;
    default: { /* GOES_BACK */
        const uint16_t from[2] = {rd16(a + R_FROM), rd16(a + R_FROM + 2)};
        uint32_t test = blk + 0x24;
        if (robot_goes(blk, test, a, s, !left, from, false)) {
            charge(test + 0x68, -2 + (left ? 80 : 64));
            wr32(a + R_PART, 0);
            wr32(a + R_PART + 4, 0);
            wr16(a + R_DOING, CIRCLES);
            if (left)
                wr16(a + R_WAIT, 0x3C);
        }
        charge(test + (left ? 0x7C : 0x76), 16);
    }
    }
    charge(0x019B5E, 16);
}

/* $1A1BA: its next tile. Each list goes on with -1 and which one comes next, -2 where it's done
   with that, or -3 and which one, where it fires. */
static void robot_tile(uint32_t a, uint32_t s)
{
    uint32_t list = rd32(0x01A26A + 4u * rd16(a + R_SIDE)) + 8u * rd16(a + R_DOING);
    uint32_t tiles = rd32(list);
    charge(0x01A1BA, 158);
    if (clock_due(a + R_CLOCK, rd32(list + 4))) {
        uint16_t frame = rd16(a + R_FRAME), tile = rd16(tiles + 2u * frame);
        charge(0x01A1E4, 2 + 60);
        if (tile & 0x8000) {
            charge(0x01A1F4, -2 + 28);
            if (tile != 0xFFFF) {
                charge(0x01A1FC, -2 + 28);
                if (tile == 0xFFFE) {
                    charge(0x01A230, 42);
                    wr16(a + R_FRAME, 0);
                    add16(a + R_DOING, 1);
                    charge(0x01A268, 16);
                    return;
                }
                charge(0x01A204, -2 + 28);
                charge(0x01A20E, 26);
                if (!robots_beaten()) {
                    charge(0x01A216, -2 + 74);
                    globes_burst();
                    charge(0x01A22A, 46);
                }
            }
            charge(0x01A23A, 42);
            frame = rd16(tiles + 2u * frame + 2);
            wr16(a + R_FRAME, frame);
            tile = rd16(tiles + 2u * frame);
        }
        charge(0x01A246, 38);
        if (rd16(ROBOTS_LIT) & 1)
            charge(0x01A254, -2 + 8);
        charge(0x01A258, 54);
        wr16(s + FLAGS, rd16(ROBOTS_LIT) & 1 ? 0xC : 0xB); /* the blow's colours, or its own */
        wr16(s + TILE, tile);
        add16(a + R_FRAME, 1);
    }
    charge(0x01A268, 16);
}

/* It has blown up: that robot and its blasts are gone. */
static void robot_gone(uint32_t a, uint32_t s)
{
    charge(0x01A998, 8);
    clear_words(0x01A99C, a, ROBOT_SIZE / 2);
    charge(0x01A9A2, 4 + 128);
    wr32(s + TYPE, 0); /* and HIT */
    wr32(s + BOXES, 0);
    wr16(s + FLAGS, 0);
    wr16(s + X, 0x180); /* twice: its y is left */
    wr16(s + TILE, 0);
    blasts_clear(0x01A9C6, 5);
}

/* The end of a stage of its blasts: at some, globes come out of it. */
static void robot_stage(uint32_t a, uint32_t s)
{
    charge(0x01A934, 194);
    wr16(a + R_BLAST_FRAME, 0);
    add16(a + R_STAGE, 1);
    wr16(SOUND_REQUEST, 0x22F);
    uint32_t ways = rd32(0x01ABD6 + 4u * rd16(a + R_STAGE));
    unsigned extra = 0;
    if ((int32_t)ways > 0) {
        uint16_t n = rd16(ways);
        charge(0x01A95A, -2 + 76);
        charge(0x01A972, -2 + 4);
        for (uint16_t i = 0; i < n; i++) {
            charge(0x01A974, 34);
            globe_new(rd16(ways + 2 + 2u * i), (uint16_t)(rd16(s + X) - 0x18),
                      (uint16_t)(rd16(s + Y) - 0x18));
            charge(0x01A97E, 10);
        }
        extra = 4;
    }
    charge(0x01A982, extra + 110);
    if (rd16(a + R_STAGE) == 9) {
        charge(0x01A98E, -2 + 30);
        wr16(SPECIAL_OVER, 1);
    }
}

/* $1A8A2: once they're beaten, five blasts at a time go off over each. */
static void robot_blasts(uint32_t a, uint32_t s)
{
    unsigned extra = 0;
    charge(0x01A8A2, 134);
    if (clock_due(a + R_BLAST_CLOCK, 0x6666)) {
        uint32_t stage = 0x01A9E8 + 4u * rd16(a + R_STAGE);
        charge(0x01A8B6, 2 + 78);
        if (rd16(stage) == 0xFFFF) {
            robot_gone(a, s);
            extra = 4;
        } else {
            uint32_t blast = rd32(stage), b = ENEMY_SPRITES;
            uint32_t i = 0;
            charge(0x01A8D0, 2 + 52);
            if (rd16(a + R_SIDE)) {
                charge(0x01A8E0, -2 + 16);
                b += 0x50;
            }
            charge(0x01A8E6, 4);
            for (; i < 5; i++, blast += 8, b += 16) {
                uint16_t tile = rd16(rd32(blast + 4) + 2u * rd16(a + R_BLAST_FRAME));
                charge(0x01A8E8, 104);
                if (tile & 0x8000)
                    break;
                charge(0x01A906, -2 + 106);
                wr16(b + FLAGS, 6);
                wr16(b + X, rd16(s + X) + rd16(blast));
                wr16(b + Y, rd16(s + Y) + rd16(blast + 2));
                wr16(b + TILE, tile);
            }
            if (i < 5)
                robot_stage(a, s);
            else {
                charge(0x01A92C, -2 + 26);
                add16(a + R_BLAST_FRAME, 1);
            }
        }
    }
    charge(0x01A9E2, extra + 100);
}

/* Both on to that, from the start of its list. */
static void robots_do(uint16_t doing)
{
    for (uint32_t i = 0; i < 2; i++) {
        wr16(robot(i) + R_DOING, doing);
        wr16(robot(i) + R_FRAME, 0);
        wr32(robot(i) + R_CLOCK, 0);
    }
}

/* What they do together, by what the left one is up to. */
static void robots_together(void)
{
    uint32_t ls = PLANE_SPRITES, rs = PLANE_SPRITES + 16;
    uint16_t doing = rd16(ROBOTS + R_DOING);
    charge(0x01986E, 68);
    if (doing == CIRCLES) { /* they join once they're level, each on its side */
        int16_t x = (int16_t)rd16(ls + X), other = (int16_t)rd16(rs + X);
        bool level = rd16(ls + Y) == rd16(rs + Y);
        charge(0x019A70, 34);
        if (level)
            charge(0x019A7C, 2 + 26);
        if (level && x <= MIDDLE_X) {
            charge(0x019A86, 2 + 26);
            if (other >= MIDDLE_X) {
                charge(0x019A90, 2 + 34);
                charge(0x019A9C, 2 + 112);
                for (uint32_t i = 0; i < 2; i++) {
                    wr16(robot(i) + R_DOING, JOINS);
                    wr32(robot(i) + R_FROM, rd32(PLANE_SPRITES + 16 * i + X));
                }
            }
        }
        charge(0x019AC0, 16);
    } else if (doing == JOINS) { /* they draw apart once both are in the middle */
        uint32_t n = 0;
        for (; n < 4; n++) {
            charge(0x019AC2 + 0x0A * n, (n ? 2 : 0) + 26);
            if (rd16(PLANE_SPRITES + 16 * (n / 2) + X + 2 * (n & 1)) != Middle[n & 1])
                break;
        }
        if (n == 4) {
            charge(0x019AEA, 2 + 112);
            robots_do(DRAWS_APART);
        }
        charge(0x019B06, 16);
    } else if (doing == DRAWS_APART) { /* and fire once both are where they part to */
        uint32_t i = 0;
        for (; i < 2; i++) {
            charge(0x019B08 + 0x0A * i, (i ? -2 : 0) + 34);
            if (rd16(PLANE_SPRITES + 16 * i + Y) != rd16(robot(i) + R_TO_Y))
                break;
        }
        if (i == 2) {
            charge(0x019B1C, -2 + 112);
            robots_do(FIRE_ALL);
        }
        charge(0x019B38, 16);
    } else
        charge(0x019A6E, 16);
}

/* A blow by player p: true if it was the last one. The original's are at entry, one for each. */
static bool robots_struck(uint32_t p)
{
    uint32_t entry = p ? 0x019944 : 0x0198D0;
    hundred(entry, p);
    charge(entry + 0x6E, p ? 36 : 46);
    charge(0x0199B6, 110);
    wr16(PLANE_SPRITES + HIT, 0);
    wr16(PLANE_SPRITES + 16 + HIT, 0);
    add16(ROBOT_BLOWS, 1);
    wr16(ROBOTS_LIT, 0x3C);
    wr16(SOUND_REQUEST, 0x342);
    uint16_t limit = boss_limit();
    charge(0x0199D8, 26);
    if ((int16_t)limit > (int16_t)rd16(ROBOT_BLOWS))
        return false;
    charge(0x0199E2, 2 + 30); /* a nop for each player who's on */
    if (rd16(PLAYERS_ON) & 1)
        charge(0x0199EC, -2 + 4);
    charge(0x0199EE, 30);
    if (rd16(PLAYERS_ON) & 2)
        charge(0x0199F8, -2 + 4);
    return true;
}

/* The next blow, by what the collisions found on either, or the time is up. */
static void robots_hit(void)
{
    static const struct {
        uint32_t blk, at;
        uint16_t hit;
    } By[4] = {{0x0198AA, PLANE_SPRITES + HIT, 0x8021},
               {0x0198B2, PLANE_SPRITES + HIT, 0x8041},
               {0x0198BC, PLANE_SPRITES + 16 + HIT, 0x8021},
               {0x0198C4, PLANE_SPRITES + 16 + HIT, 0x8041}};
    bool beaten = !rd16(SPECIAL_TIME);
    charge(0x019896, 2 + 26);
    if (!beaten) {
        charge(0x0198A0, 2 + 26);
        if (!rd16(ROBOTS_LIT)) {
            uint32_t n = 0;
            for (; n < 4; n++) {
                charge(By[n].blk, (n == 0 || n == 2 ? 2 : -2) + 26);
                if (rd16(By[n].at) == By[n].hit)
                    break;
            }
            if (n == 4) {
                charge(0x0198CC, -2 + 10);
                return;
            }
            beaten = robots_struck(n & 1);
        }
    }
    if (beaten) {
        charge(0x0199FA, 68);
        wr16(ROBOT_BLOWS, 0xFFFF);
        wr16(PLANE_SPRITES + TYPE, 0);
        wr16(PLANE_SPRITES + 16 + TYPE, 0);
        clear_words(0x019A12, GLOBES, GLOBE_COUNT * GLOBE_SIZE / 2);
        charge(0x019A18, 4 + 20);
        for (uint32_t i = 0; i < GLOBE_COUNT; i++) {
            uint32_t s = PART_SPRITES + 16 * i;
            charge(0x019A22, 134);
            sprite_gone(s);
        }
    }
    charge(0x019A46, (beaten ? 4 : 0) + 20);
    add16(ROBOTS_LIT, 0xFFFF);
}

static void robots_start(void)
{
    charge(0x0197B4, 2 + 60);
    wr16(ROBOT_BLOWS, 0);
    wr16(ROBOTS_LIT, 0);
    clear_words(0x0197CA, ROBOTS, ROBOT_SIZE);
    charge(0x0197D0, 4 + 204);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t s = PLANE_SPRITES + 16 * i;
        wr16(robot(i), 1);
        wr16(robot(i) + R_SIDE, (uint16_t)i);
        wr16(s + TYPE, 0x8061);
        wr16(s + X, i ? 0xA8 : 0x78);
        wr16(s + Y, 0);
        wr16(s + TILE, i ? 0xD81 : 0xD71);
    }
    clear_words(0x01981E, GLOBES, GLOBE_COUNT * GLOBE_SIZE / 2);
}

/* $19796. Both robots come and go in the same tick, so what the original has for only one of them
   is left out. */
void robots_step(void)
{
    unsigned extra = 0;
    charge(0x019796, 32);
    charge(0x0197A6, 18);
    if (!rd16(ROBOTS)) {
        charge(0x0197AA, -2 + 26);
        if (rd16(SPECIAL_OVER)) {
            charge(0x019A4C, 16);
            return;
        }
        robots_start();
        extra = 4;
    }
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t a = robot(i), s = PLANE_SPRITES + 16 * i;
        if (i)
            charge(0x0197A6, 18);
        charge(0x019824, extra + 18);
        robot_step(a, s);
        charge(0x019828, 18);
        robot_tile(a, s);
        charge(0x01982C, 26);
        if (robots_beaten()) {
            charge(0x019834, -2 + 18);
            robot_blasts(a, s);
        }
        charge(0x019838, 42);
        extra = 0;
    }
    charge(0x019848, 4 + 18);
    globes_step();
    charge(0x01984C, 46);
    if (rd16(ROBOTS + R_DOING)) {
        charge(0x019860, 2 + 22);
        if (rd16(ROBOTS + R_WAIT)) {
            charge(0x019866, -2 + 26);
            add16(ROBOTS + R_WAIT, 0xFFFF);
        } else
            robots_together();
    }
    charge(0x019880, 50);
    if (!robots_beaten())
        robots_hit();
    charge(0x019A4C, 16);
}

/* The fourth round's: a brain under a glass dome, on layer 2, which floats along half circles on
   two arms of ten beads each, the last one a claw. The arms are the round's 20 objects: by twos
   from the dome out, the left one's first. They swing up and down, and now and then draw in, come
   off, and fly down and up again a few times. Or they come down once, stay that long for three
   swings, and only then fly up. A blow to a bead makes its arm draw in for a while. Once the brain
   is beaten, it comes back to the middle, its beads blow up, and then the dome does. */
#define BEAD_COUNT 20u /* 10 an arm */
#define LAST_BEAD (BEAD_COUNT - 1)
#define BRAIN_BLOWS 0x0F5CCEu
#define BRAIN_STRUCK 0x0F5F48u /* 1 for $10 ticks, while no other blow counts */
#define BRAIN_LAST_LEG 0xDu    /* and it stays on this one once it's beaten */
#define SWING_WIDE 0x0F5E6Eu   /* how big its circles are */
#define SWING_HIGH 0x0F5E70u
#define SWING_ON 0x0F5E6Cu   /* 0 for a swing's first tick, then -1 */
#define SWING_HALF 0x0F5E76u /* only kept */

/* For each n, 0 to 9 from the dome out, a long for each arm: the right one's, and the left's. */
#define BEAD_ANGLES 0x0F5E7Au /* 16.16: straight down at $C0, the left one's up to $120 */
#define BEAD_REACH 0x0F5F00u  /* 16.16, for each n from 1: how big a circle it goes on */
/* And a word for each arm: -1 once it's been down with the brain beaten, and swings less far. */
#define BEAD_TIRED 0x0F5D66u
#define BEADS_BACK 0x0F5ECCu /* a word for each n: not 0 while they swing back down */
#define BEAD_ANGLE 0x0F5E78u /* these three: the bead's that has its turn */
#define BEAD_WIDE 0x0F5E72u
#define BEAD_HIGH 0x0F5E74u
#define BEAD_N 0x0F5F5Cu
#define BEADS_CLOCK 0x0F5EE4u  /* what the next nine go by */
#define BEADS_ON 0x0F5EE6u     /* a word for each n from 1: 1 once it's out */
#define FIRST_SHOWN 0x0F5F4Au  /* 1: the first two are drawn from now on */
#define OTHERS_SHOWN 0x0F5F4Cu /* and those from the fourth on */
#define ARM_DOES 0x0F5EE0u     /* the right one, then the left: */
#define ARMS_LIT 0x0F5D56u     /* a blow's ticks, up to $50 */

enum arm_doing { REACHES, DRAWS_IN, COMES_OFF };

#define ARMS_WAIT 0x0F5F4Eu     /* ticks till they come off the next time */
#define ARMS_OFF 0x0F5D3Au      /* 1 from when they're to come off till they're back */
#define ARMS_LEVEL 0x0F5D42u    /* 1 once the first two are down, and all draw in */
#define ARMS_FLY 0x0F5F50u      /* 1 once they're off */
#define ARMS_HOME 0x0F5F52u     /* 1 once they've come up for the last time */
#define ARMS_WAY 0x0F5CD2u      /* 1 down, 2 up */
#define ARMS_FLIGHTS 0x0F5D4Cu  /* still to go */
#define ARMS_LONG 0x0F5C72u     /* 1 if they stay down, then counts the swings from 2 */
#define FLIGHT_ON 0x0F5D3Cu     /* 0 at the start of one */
#define FLIGHT_SPREAD 0x0F5C90u /* 0 to 7: how far they fly apart */
#define FLIGHT_X 0x0F5F76u      /* where they started: the claws' X, and their Y */
#define FLIGHT_X_2 0x0F5F78u
#define FLIGHT_Y 0x0F5F7Au
#define FLIGHT_YS 0x0F5F7Cu /* a long for each n, 16.16 */
#define FLIGHT_XS 0x0F5FA4u /* the same for each arm */

/* What a bead does: its routine in the original. */
#define BEAD_SWINGS 0x05AD68u
#define BEAD_FLIES 0x05D692u
#define BEAD_BLOWS_UP 0x05E02Au

#define BRAIN_FACE (SCROLL2_RAM + 0xC8) /* 3 by 3 tiles */
#define BRAIN_LIMIT 0x3840              /* ticks, and then its time is up */

static uint32_t arm_does(bool right) { return ARM_DOES + (right ? 0 : 2); }

/* $59B44 and $5D664: that's what all of them do now. */
static void beads_do(uint32_t entry, uint32_t step)
{
    charge(entry, 16);
    for (uint32_t i = 0; i < BEAD_COUNT; i++) {
        if (!(i & 1))
            charge(entry + 0x08, 102);
        wr32(object(i) + O_STEP, step);
    }
    charge(entry + 0x2C, -2 + 16);
}

/* One of its faces. The original has a routine for each, with its tiles after it. */
static void brain_looks(uint32_t entry)
{
    bool first = entry == 0x05A64C; /* this one shares those at the start */
    charge(entry, first ? 134 : 138);
    brain_tiles(first ? 0x059AFC : entry + 0x1A);
    charge(entry + (first ? 0x12 : 0x14), 116);
}

static void brain_keeps_place(void)
{
    wr16(BOSS_LEG_Y, rd16(BOSS_Y));
    wr16(BOSS_LEG_X, rd16(BOSS_X));
}

static void brain_next_leg(void)
{
    add16(BOSS_LEG, 1);
    wr16(BOSS_STAYS, 0);
}

static void brain_start(void)
{
    static const uint32_t Clear[] = {BOSS_STAYS, BOSS_ACTS, SPECIAL_SHARE, BOSS_MOVED,
                                     0x0F5CD4,   ARMS_OFF,  ARMS_LEVEL,    ARMS_WAY,
                                     ARMS_WAIT,  FLIGHT_ON, ARMS_LIT};
    charge(0x0599BA, 2 + 20);
    objects_hide_1();
    charge(0x0599C0, 20);
    objects_hide_2();
    charge(0x0599C6, 38);
    wr16(BOSS_FRAME, 2);
    brain_looks(0x059AE2);
    charge(0x0599D2, 22);
    charge(0x059B0E, 16);
    for (uint32_t i = 0; i < BEAD_COUNT; i++) {
        if (!(i & 1))
            charge(0x059B16, 126);
        wr16(object(i), 0xFFFF);
        wr32(object(i) + O_STEP, BEAD_SWINGS);
    }
    charge(0x059B42, -2 + 16);
    charge(0x0599D8, 392);
    wr16(BOSS_Y, 0x100);
    wr16(BOSS_X, 0);
    brain_keeps_place();
    wr32(0x0F5FF4, 0x600000); /* these two are only kept */
    wr32(0x0F5FF8, 0x1200000);
    for (uint32_t i = 0; i < sizeof Clear / sizeof *Clear; i++)
        wr16(Clear[i], 0);
    add16(BOSS_ON, 1);
}

static void brain_beaten(void)
{
    wr16(SPECIAL_HIT, 0xFFFF);
    wr16(0x0F5D4A, 0x30); /* only kept */
}

/* $59B72: a blow to the brain itself. */
static void brain_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT);
    charge(0x059B72, 122);
    if (hit) {
        charge(0x059B80, 2 + 30);
        if (hit == 0xFFFF) {
            charge(0x059B8C, 2 + 10);
            charge(0x059C08, 116);
            return;
        }
        charge(0x059B90, 26);
        if (!rd16(BRAIN_STRUCK)) {
            charge(0x059B9A, 2 + 116);
            wr16(BLOW, hit);
            wr16(BLOW_LANDED, 1);
            add16(BRAIN_BLOWS, hit & 0xFF);
            uint16_t limit = boss_limit();
            charge(0x059BC4, 26);
            if ((int16_t)limit <= (int16_t)rd16(BRAIN_BLOWS)) {
                charge(0x059BEE, 50);
                brain_beaten();
                charge(0x059C08, 116);
                return;
            }
            charge(0x059BCE, 2 + 80);
            wr16(BRAIN_STRUCK, 1);
            wr16(BOSS_MOVED, 0);
            wr16(SOUND_REQUEST, 0x342);
            blow_points(0x050310, hit, 0x100);
            charge(0x059BEA, 10);
        }
    }
    charge(0x059C02, 20);
    wr16(SPECIAL_HIT, 0);
    charge(0x059C08, 116);
}

/* $5D63A: one time in five they stay down. */
static void arms_draw_lots(void)
{
    charge(0x05D63A, 48);
    wr16(ARMS_LONG, 0);
    uint16_t lot = game_random(5);
    charge(0x05D64A, 18);
    if (lot == 3) {
        charge(0x05D652, 2 + 40);
        wr16(ARMS_FLIGHTS, 1);
        wr16(ARMS_LONG, 1);
    }
    charge(0x05D662, 16);
}

/* $5D528: whether the arms are to come off. It counts only while the brain is high up. */
static void arms_due(void)
{
    static const struct {
        uint16_t at;
        uint32_t blk;
        uint8_t flights;
    } Due[7] = {{0x200, 0x05D5BA, 3}, {0x400, 0x05D5BA, 3}, {0x500, 0x05D5D8, 4},
                {0x600, 0x05D5D8, 4}, {0x700, 0x05D5F6, 5}, {0x800, 0x05D5D8, 4},
                {0xA00, 0x05D614, 6}};
    charge(0x05D528, 30);
    if (rd16(SPECIAL_HIT) == 0xFFFF) {
        charge(0x05D638, 16);
        return;
    }
    charge(0x05D534, 2 + 42);
    if ((rd16(BOSS_Y) & 0xFF) < 0xF0) {
        charge(0x05D546, 2 + 16);
        return;
    }
    charge(0x05D548, 30);
    bool there = (int16_t)rd16(BOSS_LEG) >= 2;
    if (there)
        charge(0x05D554, 2 + 26);
    if (!there || rd16(ARMS_OFF)) {
        charge(0x05D638, 16);
        return;
    }
    charge(0x05D55E, 2 + 50);
    add16(ARMS_WAIT, 1);
    int16_t wait = (int16_t)rd16(ARMS_WAIT);
    uint32_t i = 0;
    while (i < 7 && (i < 6 ? wait != Due[i].at : wait < Due[i].at)) {
        charge(i < 6 ? 0x05D570 + 0x0C * i : 0x05D5B8, 2 + (i < 6 ? 30 : 16));
        i++;
    }
    if (i == 7)
        return;
    charge(Due[i].blk, i == 6 ? 98 : 78);
    wr16(ARMS_OFF, 1);
    wr16(ARMS_WAY, 1);
    wr16(ARMS_FLIGHTS, Due[i].flights);
    if (i == 6)
        wr16(ARMS_WAIT, 0);
    arms_draw_lots();
    charge(Due[i].blk + (i == 6 ? 0x22 : 0x1C), 16);
}

/* $5A30C: a tick along the circle. It's done on the tick after it gets there. */
static void brain_swings(void)
{
    uint16_t at = rd16(SWING_AT) & 0xFF;
    charge(0x05A30C, 118);
    wr16(SWING_DONE, 0);
    if (at >= 0x80)
        charge(0x05A334, -2 + 16);
    for (uint32_t axis = 0; axis < 2; axis++) { /* along, then up and down */
        uint32_t blk = axis ? 0x05A3BC : 0x05A33C;
        uint32_t d = axis ? sine(0x05A3AC, at) : cosine(at < 0x80 ? at : 0x100u - at);
        uint16_t size = rd16(axis ? SWING_HIGH : SWING_WIDE);
        bool minus = d & 0xF0000000;
        charge(blk, 94);
        charge(blk + (minus ? 0x16 : 0x2A), minus ? 2 + 42 : 36);
        d = swing_times(d, size);
        if (minus)
            charge(blk + 0x24, 16);
        charge(axis ? 0x05A3F2 : 0x05A372, axis ? 96 : 172);
        wr32(axis ? BOSS_Y : BOSS_X, ((uint32_t)rd16(axis ? SWING_Y : SWING_X) << 16) - d);
    }
    if (rd16(SWING_ON)) {
        charge(0x05A414, 2 + 50);
        if (at == rd16(SWING_TO)) {
            charge(0x05A428, 2 + 36);
            wr16(SWING_DONE, 1);
            return;
        }
    }
    bool back = rd16(SWING_BACKWARD);
    uint32_t blk = back ? 0x05A46E : 0x05A44A, speed = rd32(SWING_SPEED);
    charge(0x05A432, 66);
    wr16(SWING_ON, 0xFFFF);
    charge(blk, (back ? 0 : 2) + 70);
    add32(SWING_AT, back ? 0u - speed : speed);
    if ((rd16(SWING_AT) & 0xFF) == (back ? 0 : 0xFF)) { /* it skips the last of a circle */
        charge(blk + 0x18, 2 + 28);
        wr32(SWING_AT, back ? 0xFF0000 : 0);
    }
    charge(blk + 0x22, 16);
}

/* $59E8E and the six like it: a leg that's a swing, from where the last one ended. */
static void brain_leg(uint32_t entry)
{
    static const struct leg {
        uint32_t entry;
        uint8_t from, to;
        int8_t x, y;
        uint8_t back;
        uint8_t half; /* the angle that SWING_HALF goes by, or 0 if it stays */
        bool past;    /* it's 1 from there on, not up to there */
    } Leg[] = {{0x059E8E, 0xC0, 0x80, 0, -0x20, 1, 0, false},
               {0x059F14, 0, 0x80, 0x18, 0, 0, 0x40, true},
               {0x059FB4, 0, 0x80, 0x18, 0, 1, 0xC0, true},
               {0x05A054, 0x80, 0xFF, -0x18, 0, 1, 0x40, false},
               {0x05A0F4, 0x80, 0, -0x18, 0, 0, 0xC0, false},
               {0x05A194, 0, 0x80, 0x18, 0, 1, 0xC0, true},
               {0x05A234, 0, 0xC0, 0x18, 0, 1, 0, false}};
    const struct leg *l = Leg;
    while (l->entry != entry)
        l++;
    charge(entry, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(entry + 0x0A, 2 + (l->half ? 304 : 324));
        brain_keeps_place();
        if (!l->half)
            wr16(SWING_HALF, l != Leg);
        wr16(SWING_AT, l->from);
        wr16(SWING_TO, l->to);
        wr16(SWING_X, (uint16_t)(rd16(BOSS_LEG_X) + l->x));
        wr16(SWING_Y, (uint16_t)(rd16(BOSS_LEG_Y) + l->y));
        wr16(SWING_WIDE, 0x18);
        wr16(SWING_HIGH, 0x20);
        wr16(SWING_BACKWARD, l->back);
        wr32(SWING_SPEED, 0x10000);
        wr16(BOSS_STAYS, 1);
        wr16(SWING_ON, 0);
    }
    if (l->half) {
        bool half = ((rd16(SWING_AT) & 0xFF) >= l->half) == l->past;
        charge(entry + 0x7A, 62);
        if (half)
            charge(entry + 0x94, 2 + 20);
        wr16(SWING_HALF, half);
    }
    charge(entry + (l->half ? 0x9C : 0x82), 10);

    charge(0x05A492, 18);
    brain_swings();
    charge(0x05A496, 26);
    if (rd16(SWING_DONE)) {
        charge(0x05A4A0, 2 + 70);
        brain_next_leg();
        if (rd16(BOSS_LEG) == BRAIN_LAST_LEG) { /* round again, from the top */
            charge(0x05A4B8, 2 + 106);
            wr16(BOSS_LEG, 2);
            wr32(BOSS_Y, 0);
            wr32(BOSS_X, 0);
            if (rd16(SPECIAL_HIT) == 0xFFFF) {
                charge(0x05A4E0, 2 + 60);
                wr16(BOSS_LEG, BRAIN_LAST_LEG);
                wr16(BOSS_STAYS, 0);
                wr16(SOUND_REQUEST, 0xFF);
            }
        }
    }
    charge(0x05A4F6, 16);
}

/* $5D45E: the arms are to come off, and the brain waits: once the first two beads are down, all
   of them draw in. */
static void arms_gather(void)
{
    charge(0x05D45E, 26);
    if (!rd16(ARMS_LEVEL)) {
        charge(0x05D468, 2 + 50);
        if ((rd16(BEAD_ANGLES) | rd16(BEAD_ANGLES + 4)) == 0xC0) {
            charge(0x05D47C, 2 + 100);
            wr16(arm_does(true), COMES_OFF);
            wr16(arm_does(false), COMES_OFF);
            wr16(ARMS_HOME, 0);
            wr16(ARMS_FLY, 0);
            add16(ARMS_LEVEL, 1);
        }
    }
    charge(0x05D49E, 16);
}

/* $59CB0: where the brain goes. */
static void brain_move(void)
{
    charge(0x059CB0, 26);
    if (rd16(ARMS_OFF)) {
        charge(0x059CBA, 2 + 18);
        arms_gather();
        charge(0x059CBE, 16);
        return;
    }
    uint32_t leg = rd16(BOSS_LEG);
    charge(0x059CC0, 64);
    if (leg == 0) {
        charge(0x059D0C, 26);
        if (!rd16(BOSS_STAYS)) {
            charge(0x059D16, 2 + 124);
            wr32(BOSS_Y, 0);
            wr16(BOSS_X, 0);
        }
        charge(0x059D44, 112);
        brain_keeps_place();
        brain_next_leg();
    } else if (leg == 1) { /* it waits, and then its arms start to come out */
        charge(0x059D66, 26);
        if (!rd16(BOSS_STAYS)) {
            charge(0x059D70, 2 + 96);
            wr16(SWING_HALF, 0);
            wr16(BOSS_STAYS, 1);
        }
        charge(0x059D94, 106);
        brain_keeps_place();
        add16(BOSS_STAYS, 1); /* its ticks, on this leg */
        if ((int16_t)rd16(BOSS_STAYS) >= 0x50) {
            charge(0x059DBA, 2 + 692);
            for (uint32_t i = 0; i < BEAD_COUNT; i++)
                wr32(BEAD_ANGLES + 4 * i, 0xC00000);
            for (uint32_t n = 0; n < 10; n++)
                wr16(BEADS_CLOCK + 2 * n, 0);
            wr16(arm_does(true), REACHES);
            wr16(arm_does(false), REACHES);
            brain_next_leg();
        }
        charge(0x059E8C, 16);
    } else if (leg < BRAIN_LAST_LEG)
        brain_leg(rd32(0x059CD4 + 4 * leg));
    else { /* beaten, it stays, and once the arms are down they blow up */
        charge(0x05A2BA, 26);
        if (rd16(BOSS_STAYS)) {
            charge(0x05A30A, 16);
            return;
        }
        charge(0x05A2C4, 2 + 30);
        if (rd16(BOSS_BEATEN) != 1) {
            charge(0x05A2D0, 2 + 16);
            return;
        }
        charge(0x05A2D2, 68);
        add16(BOSS_BEATEN, 1);
        for (uint32_t i = 0; i < BEAD_COUNT; i++) {
            if (i)
                charge(0x05A2F4, 2 + 26);
            charge(0x05A2E8, 32);
            wr16(PART_SPRITES + 16 * i + FLAGS, 7);
        }
        charge(0x05A2FC, 64);
        wr16(BOSS_STAYS, 1);
    }
}

/* $5AD00: its face in the blow's colours, or back in its own if PART_LIT is 2. */
static void brain_flashes(void)
{
    uint16_t lit = rd16(PART_LIT);
    charge(0x05AD00, 122);
    if (!lit) {
        charge(0x05AD0E, 2 + 10);
        charge(0x05AD62, 116);
        return;
    }
    charge(0x05AD12, 20);
    for (uint32_t i = 0; i < 9; i++) {
        uint32_t at = BRAIN_FACE + 0x20 * (i / 3) + 2 * (i % 3);
        charge(0x05AD1C, 46);
        charge(lit == 1 ? 0x05AD36 : 0x05AD2E, (lit == 1 ? 0 : 2) + 18);
        wr16(at, (rd16(at) & 0xFFF) | (lit == 1 ? 0x2000 : 0x1000));
        charge(0x05AD46, 34);
        if (i % 3 == 2)
            charge(0x05AD54, 2 + 20);
        charge(0x05AD5C, 18);
    }
    charge(0x05AD62, -2 + 116);
}

/* A line of light goes out from it to both sides, or goes away again: the k'th two tiles, but the
   last on the right only. */
static void brain_line(uint32_t entry, uint32_t k, uint16_t tile)
{
    charge(entry + (k ? 0x1E + 0x12 * (k - 1) : 0), !k ? 120 : k < 6 ? 130 : 236);
    if (k < 6) {
        charge(entry + 0x10, 140);
        wr16(SCROLL2_RAM + 0xAA - 0x20 * k, tile);
    }
    wr16(SCROLL2_RAM + 0x12A + 0x20 * k, tile);
}

/* The dome is gone, and the brain fades by the k'th of six pictures. */
static void brain_fades(uint32_t k)
{
    uint32_t entry = k ? 0x05ABE4 + 0x28 * (k - 1) : 0x05ABB4;
    charge(entry, 176);
    draw_map16_2(0x01CEE6 + 0x200 * k, SCROLL2_RAM, 0xC00);
    charge(entry + 0x1C, k ? 132 : 152);
    if (!k)
        wr16(SOUND_REQUEST, 0x22F);
}

static void brain_next_stage(void)
{
    add16(BOSS_BEATEN, 1);
    wr16(BOSS_CLOCK, 0);
}

/* How it ends, from stage 3 on, by its clock. */
static void brain_ends(uint16_t stage, uint16_t clock)
{
    static const struct {
        uint32_t test; /* the original's first one of the clock */
        uint8_t n, at[7], until;
        uint32_t look[4]; /* its faces then, if that's what changes */
    } Stage[10] = {
        [3] = {0x05A6BC, 4, {1, 0x10, 0x20, 0x30}, 0x38, {0x05A706, 0x05A732, 0x05A75E, 0x05A78A}},
        [5] = {0x05A814, 4, {1, 8, 0x10, 0x18}, 0x19, {0x05A78A, 0x05A85E, 0x05A88A, 0x05A9EE}},
        [6] = {0x05A8B6, 7, {1, 2, 4, 6, 8, 0xA, 0xC}, 0x58, {0}},
        [7] = {0x05A9B0, 3, {1, 8, 0x10}, 0x11, {0x05A9EE, 0x05AA1A, 0x05A78A}},
        [8] = {0x05AA46, 7, {1, 2, 4, 6, 8, 0xA, 0xC}, 0x30, {0}},
        [9] = {0x05AB40, 6, {1, 8, 0x10, 0x18, 0x20, 0x28}, 0x80, {0}}};
    if (stage == 10) { /* the round is over once the picture has faded out */
        charge(0x05ACAC, 30);
        if (clock == 1) {
            charge(0x05ACC4, 50);
            wr16(FADE_ON, 0);
            if (rd16(BOSS_TICKS) != BRAIN_LIMIT) { /* it looks for the players, to no end */
                charge(0x05ACD8, 2 + 34);
                charge(0x05ACE6, (rd16(PLAYER_SPRITES + TILE) ? 2 : 0) + 34);
                charge(0x05ACF4, (rd16(PLAYER_SPRITES + 16 + TILE) ? 2 : 0) + 16);
            } else
                charge(0x05ACF4, 16);
            return;
        }
        charge(0x05ACB8, 2 + 26);
        if (rd16(FADE_ON)) {
            charge(0x05ACC2, 2 + 16);
            return;
        }
        charge(0x05ACF6, 36);
        wr16(SPECIAL_OVER, 1);
        return;
    }
    if (stage == 4) { /* two faces in turn */
        charge(0x05A7B6, 42);
        if (!(clock & 7)) {
            brain_looks(0x05A78A);
            return;
        }
        charge(0x05A7C6, -2 + 18);
        if ((clock & 7) == 4) {
            brain_looks(0x05A7E8);
            return;
        }
        charge(0x05A7CE, 2 + 30);
        if ((int16_t)clock >= 0x20) {
            charge(0x05A7DA, 2 + 40);
            brain_next_stage();
        }
        charge(0x05A7E6, 16);
        return;
    }
    uint32_t test = Stage[stage].test;
    for (uint32_t k = 0; k < Stage[stage].n; k++, test += 0x0C) {
        charge(test, (k ? 2 : 0) + 30);
        if (clock != Stage[stage].at[k])
            continue;
        if (stage == 9)
            brain_fades(k);
        else if (stage == 6)
            brain_line(0x05A924, k, 0x1FE8);
        else if (stage == 8)
            brain_line(0x05AAB4, k, 0);
        else
            brain_looks(Stage[stage].look[k]);
        return;
    }
    charge(test, 2 + 30);
    if ((int16_t)clock >= Stage[stage].until) {
        charge(test + 0x0C, 2 + (stage == 9 ? 88 : 40));
        brain_next_stage();
        if (stage == 9)
            queue_palette(0, 0x0477BA);
    }
    charge(test + (stage == 9 ? 0x2A : 0x18), 16);
}

/* $5A4F8: its face, by turns, and in the blow's colours for a while after one. Once it's beaten,
   it blinks in time with the left claw till the beads blow up. */
static void brain_face(void)
{
    static const struct {
        uint8_t at;
        uint32_t look;
    } Turn[4] = {{1, 0x05A64C}, {8, 0x05A664}, {0x10, 0x05A690}, {0x18, 0x05A664}};
    uint16_t stage = rd16(BOSS_BEATEN);
    charge(0x05A4F8, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(0x05A502, 2 + 60);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_MOVED, 0);
        wr16(BOSS_ACTS, 1);
    }
    for (uint32_t n = 10; n >= 2; n--) {
        charge(0x05A516 + 0x0C * (10 - n), (n < 10 ? 2 : 0) + 30);
        if (stage == n)
            break;
    }
    uint16_t clock = rd16(BOSS_CLOCK);
    if (stage > 2) {
        brain_ends(stage, clock);
        return;
    }
    if (stage == 2) {
        charge(0x05A582, 2 + 30);
        wr16(PART_LIT, 2);
    } else {
        for (uint32_t i = 0; i < 4; i++) {
            charge(0x05A58E + 0x0C * i, (i ? 2 : 0) + 30);
            if (clock == Turn[i].at) {
                brain_looks(Turn[i].look);
                return;
            }
        }
        charge(0x05A5BE, 2 + 30);
        if ((int16_t)clock >= 0x20) {
            charge(0x05A5CA, 2 + 20);
            wr16(BOSS_CLOCK, 0);
        }
        charge(0x05A5D0, 50);
        wr16(PART_LIT, 0);
        if (rd16(SPECIAL_HIT) == 0xFFFF) {
            charge(0x05A5E4, 2 + 30);
            charge(0x05A632, 42);
            if (!(rd16(BEAD_ANGLES + 4 * LAST_BEAD) & 2)) {
                charge(0x05A642, -2 + 30);
                wr16(PART_LIT, 1);
            }
        } else {
            charge(0x05A5F0, 26);
            if (!rd16(BRAIN_STRUCK)) {
                charge(0x05A630, 16);
                return;
            }
            charge(0x05A5FA, 2 + 42);
            if (!(rd16(BOSS_MOVED) & 2)) {
                charge(0x05A60C, 2 + 20);
                wr16(PART_LIT, 1);
            }
        }
    }
    charge(0x05A614, 18);
    brain_flashes();
    charge(0x05A618, 30);
    if ((int16_t)rd16(BOSS_MOVED) >= 0x10) {
        charge(0x05A624, 2 + 40);
        wr16(PART_LIT, 0);
        wr16(BRAIN_STRUCK, 0);
    }
    charge(0x05A630, 16);
}

/* $599AC */
void brain_step(void)
{
    charge(0x0599AC, 122);
    if (!rd16(BOSS_ON))
        brain_start();
    charge(0x059A58, 18);
    brain_hit();
    charge(0x059A5C, 18);
    arms_due();
    charge(0x059A60, 18);
    brain_move();
    charge(0x059A64, 26); /* nothing sets it in this round */
    charge(0x059A6E, (rd16(SPAWN_DUE) ? 2 : 0) + 18);
    brain_face();
    charge(0x059A72, 130);
    add16(BOSS_RESTED, 1);
    add16(BOSS_MOVED, 1);
    add16(BOSS_CLOCK, 1);
    add16(SHAPE_CLOCK, 1);
    add16(FORM_CLOCK, 1);
    if ((int16_t)rd16(BOSS_TICKS) >= BRAIN_LIMIT) {
        charge(0x059A9C, 2 + 50);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(SPECIAL_TIME, 0);
    } else {
        charge(0x059AB0, 30);
        if (rd16(SPECIAL_HIT) != 0xFFFF) {
            charge(0x059ABC, 2 + 20);
            add16(BOSS_TICKS, 1);
        }
    }
    charge(0x059AC2, 50);
    add16(SPECIAL_SHARE, 1);
    if ((int16_t)rd16(SPECIAL_SHARE) >= 4) {
        charge(0x059AD4, 2 + 20);
        wr16(SPECIAL_SHARE, 0);
    }
    charge(0x059ADC, 116);
}

/* $59C0E: ROD_HIT for a bead, by what its sprite of the last tick touched, but not for a while
   after a blow. The original's check that it's there at all is left out. */
static void bead_touched(uint32_t a)
{
    charge(0x059C0E, 146);
    wr16(ROD_HIT, 0);
    if (rd16(SPECIAL_HIT) != 0xFFFF) {
        charge(0x059C26, 2 + 26);
        if (!rd16(BRAIN_STRUCK)) {
            charge(0x059C30, 2 + 18);
            charge(0x059C3A, 22);
            if (rd16(a) != 0xFFFF) { /* their sprites go from the last one down */
                uint32_t was = PART_SPRITES_WERE + 0x130 - (uint16_t)((rd16(a) - 1) << 4);
                uint16_t hit = rd16(was + HIT);
                charge(0x059C42, 2 + 66);
                charge(0x059C58, 22);
                if (hit) {
                    charge(0x059C60, 2 + 78);
                    wr16(SOUND_REQUEST, 0x32E);
                    wr16(ROD_HIT, 1);
                    rod_whose(0x059C80, 0x059C88, 0x059C92, a, hit);
                    charge(0x059C98, 56);
                    wr16(BRAIN_STRUCK, 1);
                    wr16(BOSS_MOVED, 0);
                    wr16(was + HIT, 0);
                }
            }
        }
    }
    charge(0x059CAA, 116);
}

/* What a bead's turn starts with: returns its sprite. */
static uint32_t bead_start(uint32_t blk, unsigned c, uint32_t a)
{
    uint32_t s = rd32(SPECIAL_NEXT);
    charge(blk, c);
    add16(SPECIAL_DRAWN, 1);
    bead_touched(a);
    return s;
}

static void bead_drawn(uint32_t a)
{
    wr16(a, rd16(SPECIAL_DRAWN));
    add32(SPECIAL_NEXT, 0u - 16);
}

/* $5D95C: which bead it is. */
static uint32_t bead_index(uint32_t a)
{
    uint32_t i = 0;
    charge(0x05D95C, 48);
    for (; object(i) != a; i++) {
        charge(0x05D968, 16);
        charge(0x05D96E, 2 + 30);
    }
    charge(0x05D968, 16);
    charge(0x05D978, 68);
    wr16(BEAD_N, (uint16_t)i);
    return i;
}

/* The end of what follows, $5AF66 and $5D8DC: whether that was the light's last tick. */
static bool light_over(uint32_t blk)
{
    charge(blk, 30);
    if ((int16_t)rd16(ARMS_LIT) < 0x50)
        return false;
    charge(blk + 0x0C, 2 + 20);
    wr16(ARMS_LIT, 0);
    charge(blk + 0x12, 16);
    return true;
}

/* From blk, laid out alike in $5AF34 and in $5D7EE: a bead blinks for a while after a blow, by
   that bit of the clock. */
static void bead_blinks(uint32_t blk, uint32_t s, uint16_t bit)
{
    bool lit = false;
    charge(blk, 26);
    if (rd16(ARMS_LIT)) {
        lit = rd16(BOSS_CLOCK) & bit;
        charge(blk + 0x0A, 2 + 62);
        add16(ARMS_LIT, 1);
        charge(blk + (lit ? 0x22 : 0x2C), lit ? 2 + 26 : 16);
        if (light_over(blk + 0x32))
            lit = false;
    } else
        charge(blk + 0x44, 16);
    wr16(s + FLAGS, lit ? 6 : 7);
}

/* From $5AE5E and $5AECE, for the right arm and the left: its colours. An arm that's struck blinks
   in time with its claw, and so do both once the brain is beaten. */
static void bead_colours(uint32_t i, uint32_t s)
{
    bool right = i & 1, blinks = rd16(SPECIAL_HIT) == 0xFFFF;
    uint32_t blk = right ? 0x05AE5E : 0x05AECE;
    charge(blk, (right ? 2 : 0) + 26);
    if (rd16(ARMS_LONG)) {
        charge(blk + 0x0A, 2 + 18);
        bead_blinks(0x05AF34, s, 2);
        charge(0x05AF7E, 16);
        charge(blk + 0x0E, 10);
        return;
    }
    charge(blk + 0x12, 30);
    if (blinks)
        charge(blk + 0x1E, 2 + 30); /* a test for the stages when the beads are gone */
    else {
        charge(blk + 0x2A, 30);
        blinks = rd16(arm_does(right)) == DRAWS_IN;
        if (blinks) {
            charge(blk + 0x36, 2 + 38);
            add16(ARMS_LIT, 1);
            light_over(0x05AF66);
            charge(0x05AF7E, 16);
        }
    }
    bool lit = false;
    if (blinks) {
        charge(blk + 0x40, 42);
        lit = !(rd16(BEAD_ANGLES + (right ? 0 : 4) + 8 * 9) & 2);
    }
    if (lit) {
        charge(blk + 0x52, 2 + (right ? 40 : 26));
        if (right)
            charge(0x05AEC0, (i == LAST_BEAD ? 2 : 0) + 10);
    } else
        charge(right ? 0x05AEC4 : 0x05AF2A, 26);
    wr16(s + FLAGS, lit ? 6 : 7);
}

/* From $5AF80: its tile, or none while it isn't out. */
static void bead_tile(uint32_t i, uint32_t s)
{
    uint32_t n = i / 2;
    for (uint32_t k = 0; k <= n; k++)
        charge(0x05AF80 + 0x0A * k, (k ? 2 : 0) + 24);
    if (i == LAST_BEAD - 1)
        charge(0x05AFE4, 2 + 10);
    if (n < 3) {
        uint32_t blk = 0x05AFE8 + 0x1C * n;
        bool out = rd16(n ? BEADS_ON + 2 * (n - 1) : FIRST_SHOWN);
        charge(blk, 26);
        charge(blk + (out ? 0x12 : 0x0A), (out ? 0 : 2) + 26);
        wr16(s + TILE, out ? 0xCE2 : 0);
        return;
    }
    uint32_t blk = n < 9 ? 0x05B03C + 0x26 * (n - 3) : i == LAST_BEAD ? 0x05B120 : 0x05B14E;
    bool out = rd16(OTHERS_SHOWN);
    charge(blk, 26);
    if (!out) {
        charge(blk + 0x0A, 2 + 26);
        out = rd16(BEADS_ON + 2 * (n - 1));
    }
    if (!out) {
        charge(blk + 0x14, 2 + 26);
        wr16(s + TILE, 0);
        return;
    }
    charge(blk + 0x1C, n < 9 ? 26 : 46);
    wr16(s + TILE, n < 6 ? 0xCCC : n < 9 ? 0xCCB : i == LAST_BEAD ? 0xCE3 : 0xCE4);
    if (n == 9)
        wr16(OTHERS_SHOWN, 0xFFFF);
}

/* Where the original has the code for the beads of each n, a copy for each: from entry on, where
   it sees how far the right one and the left one reach, and which way each of them swings. Those
   parts are laid out alike. */
static const struct bead_code {
    uint32_t entry;
    uint16_t reach[2], swing[2]; /* the left one's first */
} Bead[10] = {{0x05B3F6, {0, 0}, {0x206, 0x128}},       {0x05B6B0, {0xD2, 0x30}, {0x27C, 0x192}},
              {0x05B9E0, {0xD2, 0x30}, {0x27C, 0x192}}, {0x05BD10, {0xD2, 0x30}, {0x27C, 0x192}},
              {0x05C040, {0xD2, 0x30}, {0x27C, 0x192}}, {0x05C370, {0xD2, 0x30}, {0x27C, 0x192}},
              {0x05C6A0, {0xD2, 0x30}, {0x27C, 0x192}}, {0x05C9D0, {0xD6, 0x30}, {0x284, 0x19A}},
              {0x05CD08, {0xE2, 0x40}, {0x28C, 0x1A2}}, {0x05D048, {0x148, 0x40}, {0x362, 0x222}}};

/* $5D4A0: whether every bead is straight down. */
static bool beads_level(void)
{
    uint16_t all = 0;
    for (uint32_t i = 0; i < BEAD_COUNT; i++)
        all |= rd16(BEAD_ANGLES + 4 * i);
    charge(0x05D4A0, 342);
    if (all == 0xC0)
        charge(0x05D522, 2 + 8);
    charge(0x05D526, 16);
    return all == 0xC0;
}

/* The claws have the say over their arm while it draws in, from blk: true if this one goes on
   with that. If not, it's all the way in, and the arm reaches out again. Or the arms are to come
   off, which they do once all is level. *blk is where the rest is, if it were a bead like the
   others. */
static bool claw_draws_in(bool right, uint32_t *blk, uint32_t s)
{
    uint32_t at = *blk, does = arm_does(right);
    bool in = (int16_t)rd16(BEAD_REACH + 8 * 8 + (right ? 0 : 4)) == 8;
    charge(at + 0x44, 30);
    if (!right) {
        *blk += 0x1A;
        if (!in)
            return true;
        charge(at + 0x50, 2 + 30);
        if (rd16(does) == COMES_OFF)
            charge(at + 0x66, 10);
        else {
            charge(at + 0x5C, 2 + 30);
            wr16(does, REACHES);
        }
        return false;
    }
    *blk += 0x66;
    if (rd16(does) != COMES_OFF) {
        charge(at + 0x50, 2 + 30);
        if (!in)
            return true;
        charge(at + 0x5C, 2 + 50);
        wr16(does, REACHES);
        wr16(ARMS_LIT, 0);
        return false;
    }
    charge(at + 0x6C, 18);
    bool level = beads_level();
    charge(at + 0x70, 14);
    if (!level)
        return true;
    charge(at + 0x76, 2 + 26);
    if (!rd16(ARMS_FLY)) {
        charge(at + 0x80, 2 + 146);
        wr16(ARMS_FLY, 1);
        wr16(ARMS_LIT, 0);
        wr16(FLIGHT_Y, rd16(s + Y));
        wr16(FLIGHT_X, rd16(s + X));
        wr16(FLIGHT_X_2, (uint16_t)(rd16(s + X) - 0x10));
        beads_do(0x05D664, BEAD_FLIES);
    }
    charge(at + 0xB2, 10);
    return false;
}

/* How far a bead reaches: out to $C for n = 1, and 4 more for each on from there, or in to 8. The
   original's copies differ. The left one's for n = 2 draws in by both speeds at once. For n = 8
   and 9 the left one goes by what the right arm does. And while the right one's for n = 2 or 8 is
   still at 0, it goes on into the left one's code, and has that one's reach. */
static void bead_reaches(uint32_t n, bool right, unsigned extra, uint32_t s)
{
    uint32_t blk = Bead[n].entry + Bead[n].reach[right],
             reach = BEAD_REACH + 8 * (n - 1) + 4 * !right;
    int16_t far = (int16_t)(8 + 4 * n);
    bool slip = n == 2 && !right, in;
    charge(blk, extra + 26);
    if (!rd16(arm_does(right))) {
        in = false;
        charge(blk + 0x0A, 2 + 26);
        if (!rd16(ARMS_LONG)) {
            charge(blk + 0x14, 2 + 30);
            if ((int16_t)rd16(reach) != far) {
                charge(blk + 0x20, 2 + 66);
                add32(reach, 0x2000);
                if ((int16_t)rd16(reach) >= far) {
                    charge(blk + 0x36, 2 + 38);
                    wr32(reach, (uint32_t)far << 16);
                }
            }
        }
        if (n == 9)
            blk += right ? 0x66 : 0x1A;
    } else if (n == 9) {
        in = claw_draws_in(right, &blk, s);
        extra = 0;
    } else {
        charge(blk + 0x44, 30);
        in = rd16(reach) != 8;
        extra = 2;
    }
    if (in) {
        bool off = rd16(arm_does(right || n >= 8)) == COMES_OFF;
        charge(blk + 0x50, extra + 30);
        if (off) {
            charge(blk + 0x5C, 2 + 46);
            add32(reach, 0u - 0x10000);
        }
        if (!off || slip) {
            charge(blk + 0x6A, slip ? 66 : 36);
            add32(reach, 0u - 0x8000);
        }
        if (!slip)
            charge(blk + 0x74, 30);
        if ((int16_t)rd16(reach) <= 8) {
            charge(blk + 0x80, 2 + (n == 7 ? 38 : 28));
            wr32(reach, 0x80000);
        }
    }
    charge(blk + (n == 7 ? 0x8E : 0x8A), right ? 66 : 56);
    wr16(BEAD_WIDE, rd16(reach));
    wr16(BEAD_HIGH, rd16(reach));
    if (right && (n == 2 || n == 8) && (int16_t)rd16(reach) <= 0)
        bead_reaches(n, false, 2, s);
}

/* The right claw is down again, and with it the arms: once the brain is beaten, that's when it
   can end. If they were to stay long, they fly up after the third time. True if they do. */
static bool claw_down(uint32_t blk)
{
    charge(blk, 30);
    if (rd16(SPECIAL_HIT) == 0xFFFF) {
        charge(blk + 0x0C, 2 + 20);
        wr16(BOSS_BEATEN, 1);
    }
    charge(blk + 0x14, 26);
    if (!rd16(ARMS_LONG))
        return false;
    charge(blk + 0x1E, 2 + 50);
    add16(ARMS_LONG, 1);
    if (rd16(ARMS_LONG) != 4)
        return false;
    charge(blk + 0x4A, 114);
    beads_do(0x05D664, BEAD_FLIES);
    charge(blk + 0x52, 116);
    return true;
}

/* A bead's angle moves on, from blk: from straight down to the side and back. The right one says
   when the two turn. The left one waits for it at the side. */
static void bead_swings(uint32_t n, bool right, unsigned extra)
{
    uint32_t blk = Bead[n].entry + Bead[n].swing[right], angle = BEAD_ANGLES + 8 * n + 4 * !right;
    uint32_t tired = BEAD_TIRED + 4 * n + 2 * !right, done = blk + (right ? 0xC0 : 0xA8);
    bool back = rd16(BEADS_BACK + 2 * n), beaten = rd16(BOSS_BEATEN) == 1;
    charge(blk, extra + 26);
    extra = 0;
    if (!back) {
        bool less = false;
        uint32_t test = blk + 0x20;
        charge(blk + 0x0A, 2 + 66);
        add32(angle, right ? 0u - 0x20000 : 0x20000);
        if (beaten) {
            charge(blk + (right ? 0x4C : 0x44), 30);
            less = rd16(tired) == 0xFFFF;
        }
        if (less)
            test = blk + (right ? 0x56 : 0x4E);
        int32_t to = right ? (less ? 0xA00000 : 0x600000) : less ? 0xE00000 : 0x1200000;
        charge(test, (less ? -2 : beaten ? 0 : 2) + 38);
        if (right ? (int32_t)rd32(angle) <= to : (int32_t)rd32(angle) >= to) {
            charge(test + 0x0E, 2 + (right ? 48 : 28));
            if (right)
                wr16(BEADS_BACK + 2 * n, 0xFFFF);
            wr32(angle, (uint32_t)to);
        }
        done = test + (right ? 0x20 : 0x18);
    } else {
        blk += right ? 0x82 : 0x72;
        charge(blk, 74);
        add32(angle, right ? 0x20000 : 0u - 0x20000);
        if (right ? (int32_t)rd32(angle) >= 0xC00000 : (int32_t)rd32(angle) <= 0xC00000) {
            bool claw = right && n == 9;
            charge(blk + 0x18, 2 + (claw ? 106 : right ? 78 : 58));
            if (right)
                wr16(BEADS_BACK + 2 * n, 0);
            wr32(angle, 0xC00000);
            if (claw)
                wr16(BEAD_ANGLE, 0xC0);
            if (beaten) {
                charge(blk + (claw ? 0x40 : right ? 0x36 : 0x2E), 2 + 20);
                wr16(tired, 0xFFFF);
            }
            if (claw) {
                if (claw_down(blk + 0x48))
                    return;
                extra = rd16(ARMS_LONG) ? 2 : 0;
            }
        }
        if (right && n == 9)
            done = blk + 0x78;
    }
    charge(done, extra + 44);
    wr16(BEAD_ANGLE, rd16(angle));
}

/* $5B398: the angle and the circle of the i'th bead for this turn. They come out one after the
   other, and wait for the others straight down when the arms are to come off. */
static void bead_moves(uint32_t i, uint32_t a, uint32_t s)
{
    uint32_t n = i / 2, entry = Bead[n].entry;
    bool right = i & 1, off;
    uint32_t swing = entry + Bead[n].swing[right], angle = BEAD_ANGLES + 8 * n + 4 * !right;
    for (uint32_t k = 0; k <= n && k < 9; k++)
        charge(0x05B398 + 0x0A * k, (k ? 2 : 0) + 24);
    if (n == 9)
        charge(0x05B3F2, 2 + 10);
    if (n == 0) {
        charge(0x05B3F6, 30);
        charge(0x05B402, 2 + 50);
        add16(BEADS_CLOCK, 1);
        uint16_t clock = rd16(BEADS_CLOCK);
        if ((int16_t)clock >= 0x12C) {
            charge(0x05B414, 2 + 20);
            wr16(FIRST_SHOWN, 1);
        }
        uint32_t k = 1;
        for (; k < 10; k++) {
            charge(0x05B410 + 0x0C * k, (k > 1 ? 2 : 0) + 30);
            if (clock == 8 * k)
                break;
        }
        charge(k < 10 ? 0x05B480 + 0x0C * k : 0x05B488, k < 10 ? 30 : 2 + 10);
        if (k < 10)
            wr16(BEADS_ON + 2 * (k - 1), 1);
        charge(0x05B4F8, 64);
        wr16(BEAD_WIDE, 8);
        wr16(BEAD_HIGH, 8);
        if (right)
            charge(0x05B512, 2 + 30);
    } else {
        charge(entry, 26);
        if (!rd16(BEADS_ON + 2 * (n - 1))) {
            charge(entry + 0x0A, 2 + (n < 8 ? 84 : 92));
            wr16(BEAD_WIDE, 0x10);
            wr16(BEAD_HIGH, 8);
            wr16(BEAD_ANGLE, rd16(BEAD_ANGLES + 8 * n));
            if (n >= 8) {
                if (!right) {
                    charge(entry + 0x2E, 2 + 20);
                    add16(a + O_X, (uint16_t)-0x10);
                }
                charge(entry + 0x34, 16);
            }
            return;
        }
        charge(entry + Bead[n].reach[1] - 0x0A, 24);
        bead_reaches(n, right, right ? 2 : 0, s);
        charge(entry + Bead[n].swing[1] - 0x22, 24);
        if (right)
            charge(swing - 0x18, 2 + 30);
    }
    if (!right) {
        charge(swing - (n ? 0x1E : 0x12), 50);
        add16(a + O_X, (uint16_t)-0x10);
    }
    off = rd16(arm_does(false)) == COMES_OFF;
    if (n && off)
        charge(swing - 0x0C, 2 + 30);
    if (off && (!n || rd16(angle) == 0xC0)) {
        charge(swing + (right ? 0x40 : 0x38), 44);
        wr16(BEAD_ANGLE, rd16(angle));
        return;
    }
    bead_swings(n, right, n && !off ? 0 : 2);
}

/* $5B2CC: where that puts it, from the middle of the brain. */
static void bead_place(uint32_t i, uint32_t a, uint32_t s)
{
    charge(0x05B2CC, 18);
    bead_moves(i, a, s);
    uint16_t at = rd16(BEAD_ANGLE) & 0xFF;
    charge(0x05B2D0, 98);
    if (at >= 0x80)
        charge(0x05B2F0, -2 + 16);
    for (uint32_t axis = 0; axis < 2; axis++) {
        uint32_t blk = axis ? 0x05B360 : 0x05B2F8, to = a + (axis ? O_Y : O_X);
        uint32_t d = axis ? sine(0x05B350, at) : cosine(at < 0x80 ? at : 0x100u - at);
        charge(blk, 94);
        charge(blk + 0x16, (d & 0xF0000000 ? 2 : 0) + 36);
        d = swing_times(d, rd16(axis ? BEAD_HIGH : BEAD_WIDE));
        charge(blk + 0x22, axis ? 78 : 164);
        wr32(to, ((uint32_t)rd16(to) << 16) - d);
    }
}

/* $5B238: they all blow up, the claws first. */
static void beads_blow_up(void)
{
    charge(0x05B238, 16);
    for (uint32_t i = 0; i < BEAD_COUNT; i++) {
        uint32_t a = object(i);
        charge(i & 1 ? 0x05B24C : 0x05B240, i & 1 ? 58 : 42);
        wr32(a + O_STEP, BEAD_BLOWS_UP);
        charge(0x05B2AC, 96);
        for (uint32_t w = O_CLOCK; w <= O_FRAME; w += 2)
            wr16(a + w, 0);
        wr16(a + O_WHO, 0);
        if (i & 1)
            charge(0x05B25E, 38);
    }
    charge(0x05B26C, -2 + 32);
    for (uint32_t i = 0; i < BEAD_COUNT; i++) {
        charge(0x05B27C, 80);
        wr16(object(i) + O_N, rd16(0x05B298 + 2 * (i / 2)));
    }
    charge(0x05B296, -2 + 16);
}

/* The noise and the points for a player's blow to a bead. The original looks here whether the brain
   is beaten, but then bead_touched finds no blow. */
static void bead_struck(uint32_t blk, uint32_t a)
{
    charge(blk, 2 + 30);
    charge(blk + 0x0C, 2 + 40);
    wr16(SOUND_REQUEST, 0x342);
    charge(0x04D882, 22);
    object_points(a, 0x100);
}

static void blow_over(uint32_t blk)
{
    charge(blk, 60);
    wr16(SPECIAL_HIT, 0);
    wr16(BLOW_LANDED, 0);
    wr16(ROD_HIT, 0);
}

/* $5AD68 */
static void bead_on_arm(uint32_t a)
{
    uint32_t i = (a - OBJECTS) / 0x20;
    charge(0x05AD68, 30);
    if ((int16_t)rd16(BOSS_LEG) < 2) {
        charge(0x05B224, 16);
        return;
    }
    charge(0x05AD74, 2 + 30);
    if (rd16(BOSS_BEATEN) == 2) {
        charge(0x05AD80, 2 + 24);
        if (i == LAST_BEAD)
            beads_blow_up();
        else
            charge(0x05AD8A, 2 + 16);
        return;
    }
    uint32_t s = bead_start(0x05AD8C, 154, a);
    bool beaten = rd16(SPECIAL_HIT) == 0xFFFF;
    charge(0x05ADA0, 30);
    charge(beaten ? 0x05ADAC : 0x05ADB4, beaten ? 2 + 22 : 12);
    wr16(s + TYPE, beaten ? 0 : 0x8071);
    charge(0x05ADB8, 130);
    wr32(s + BOXES, 0x020834);
    wr16(a + O_X, (0x78 - rd16(BOSS_X)) & 0xFF);
    wr16(a + O_Y, (0x60 - rd16(BOSS_Y)) & 0xFF);
    bead_place(i, a, s);
    charge(0x05ADE8, 80);
    place(a, s);
    for (uint32_t k = 1; k < 10 && (i & 1 || k <= i / 2); k++) /* whether it's one of the left's */
        charge(0x05ADFA + 0x0A * k, 2 + 24);
    bead_colours(i, s);
    bead_tile(i, s);
    charge(0x05B17C, 82);
    bead_drawn(a);
    if (rd16(ROD_HIT)) {
        bead_struck(0x05B196, a);
        charge(0x05B1B0, 40);
        add16(BRAIN_BLOWS, 1);
        uint16_t limit = boss_limit();
        charge(0x05B1BC, 26);
        if ((int16_t)limit <= (int16_t)rd16(BRAIN_BLOWS)) {
            charge(0x05B226, 50);
            brain_beaten();
        } else {
            charge(0x05B1C6, 2 + 86);
            wr16(ARMS_LIT, 1);
            if (!rd16(ARMS_OFF)) { /* that arm draws in */
                charge(0x05B1E4, 2 + 18);
                bool right = bead_index(a) & 1;
                charge(0x05B1E8, 34);
                charge(right ? 0x05B1F6 : 0x05B202, (right ? 2 : 0) + 30);
                wr16(arm_does(right), DRAWS_IN);
            }
            blow_over(0x05B20E);
        }
    }
    charge(0x05B220, 100);
    charge(0x05B224, 16);
}

/* The start of a flight: all from where the claws were. */
static void flight_start(void)
{
    static const struct {
        uint32_t blk, from, to, n;
    } Fill[3] = {{0x05D826, FLIGHT_Y, FLIGHT_YS, 11}, /* one too many, which the next one mends */
                 {0x05D84C, FLIGHT_X, FLIGHT_XS, 10},
                 {0x05D872, FLIGHT_X_2, FLIGHT_XS + 0x28, 10}};
    charge(0x05D7F8, 2 + 146);
    for (uint32_t w = 0x0F5F54; w <= 0x0F5F60; w += 2) /* all of these are only kept */
        if (w != BEAD_N)
            wr16(w, 0);
    for (uint32_t f = 0; f < 3; f++) {
        for (uint32_t i = 0; i < Fill[f].n; i++) {
            if (i)
                charge(Fill[f].blk + 0x08, 2 + 26);
            charge(Fill[f].blk, 28);
            wr32(Fill[f].to + 4 * i, (uint32_t)rd16(Fill[f].from) << 16);
        }
        charge(Fill[f].blk + 0x10, f < 2 ? 50 : 16);
    }
    for (uint32_t i = 0; i < 10; i++) {
        charge(0x05D88A, 34);
        wr16(0x0F5F62 + 2 * i, 0);
    }
    charge(0x05D894, -2 + 28);
    uint16_t spread = game_random(8);
    charge(0x05D89E, 36);
    wr16(FLIGHT_SPREAD, spread);
    add16(FLIGHT_ON, 1);
}

/* $5DC34: a bead comes down. Once the last claw is at the ground, they turn. Or if they're to stay
   long, that's how far each reaches now, and they're arms again. */
static void bead_falls(uint32_t i, uint32_t s)
{
    uint32_t y = FLIGHT_YS + 4 * (i / 2);
    unsigned extra = 0;
    charge(0x05DC34, 274);
    add32(y, rd32(0x05DDAC + 4 * (i / 2)));
    wr16(s + Y, rd16(y));
    if ((int16_t)rd16(y) >= 0xE0) {
        charge(0x05DC6E, 2 + 30);
        if (i == LAST_BEAD) {
            charge(0x05DC7A, 2 + 74);
            wr16(0x0F5F60, rd16(0x0F5F5E));
            add16(ARMS_WAY, 1);
            extra = 2;
            if (rd16(ARMS_LONG)) {
                uint16_t top = (0x60 - rd16(BOSS_Y)) & 0xFF;
                charge(0x05DC9A, 30);
                beads_do(0x059B44, BEAD_SWINGS);
                charge(0x05DCA2, 72);
                for (uint32_t k = 0; k < 18; k++) { /* their sprites are in that order too */
                    if (k)
                        charge(0x05DCD2, 2 + 42);
                    charge(0x05DCC4, 40);
                    wr16(BEAD_REACH + 4 * (17 - k),
                         (uint16_t)(rd16(PART_SPRITES + 16 * k + Y) - top));
                }
                charge(0x05DCE0, 38);
                wr16(arm_does(true), REACHES);
                wr16(arm_does(false), REACHES);
                extra = 0;
            }
        }
    }
    charge(0x05DC94, extra + 116);
}

/* $5DCE8: and up again, for the next flight or for good. */
static void bead_rises(uint32_t i, uint32_t s)
{
    uint32_t y = FLIGHT_YS + 4 * (i / 2);
    charge(0x05DCE8, 286);
    add32(y, 0u - rd32(0x05DDAC + 4 * (i / 2)));
    wr16(s + Y, rd16(y));
    if ((int16_t)rd16(FLIGHT_Y) >= (int16_t)rd16(y)) {
        charge(0x05DD26, 2 + 54);
        wr16(s + Y, rd16(FLIGHT_Y));
        if (i == LAST_BEAD) {
            charge(0x05DD3A, 2 + 46);
            add16(ARMS_FLIGHTS, 0xFFFF);
            wr16(FLIGHT_ON, 0);
            if (rd16(ARMS_FLIGHTS)) {
                charge(0x05DD4A, 2 + 90);
                wr16(ARMS_OFF, 1);
                wr16(ARMS_WAY, 1);
                wr16(ARMS_FLY, 1);
            } else {
                charge(0x05DD6C, 30);
                if ((int16_t)rd16(ARMS_LONG) >= 4) {
                    charge(0x05DD78, 2 + 24);
                    for (uint32_t k = 0; k < 18; k++) {
                        if (k)
                            charge(0x05DD90, 2 + 26);
                        charge(0x05DD84, 36);
                        wr32(BEAD_REACH + 4 * k, 0x80000);
                    }
                }
                charge(0x05DD98, 40);
                wr16(ARMS_HOME, 1);
            }
        }
    }
    charge(0x05DDA6, 116);
}

/* $5DDD4 and $5DE22: to the right or to the left, by how far they fly apart. */
static void bead_spreads(uint32_t entry, uint32_t i, uint32_t s)
{
    static const uint8_t Table[8] = {0, 1, 2, 3, 4, 5, 5, 6}; /* which one each goes by */
    uint32_t spread = rd16(FLIGHT_SPREAD), x = FLIGHT_XS + 0x28 * (i & 1) + 4 * (i / 2);
    bool long_ones = rd16(ARMS_LONG);
    charge(entry, 150);
    charge(0x05DE70, 26);
    if (long_ones)
        spread = 0;
    else
        for (uint32_t k = 0; k <= spread; k++)
            charge(0x05DE7A + 0x0C * k, 2 + 30);
    uint32_t table = Table[spread], d = rd32(0x05DF12 + 0x28 * table + 4 * (i / 2));
    charge(0x05DEDA + 8 * table, 28);
    charge(entry + 0x14, 66);
    charge(entry + (i & 1 ? 0x34 : 0x2A), i & 1 ? 12 : 2 + 22);
    charge(entry + 0x3A, 182);
    add32(x, entry == 0x05DDD4 ? d : 0u - d);
    wr16(s + X, rd16(x));
}

/* $5D7EE: a tick of a flight. The arms go apart on the way down, and come together again. */
static void bead_flight(uint32_t a, uint32_t s)
{
    charge(0x05D7EE, 26);
    if (!rd16(FLIGHT_ON))
        flight_start();
    bead_blinks(0x05D8AA, s, 4);
    charge(0x05D8F4, 18);
    uint32_t i = bead_index(a);
    charge(0x05D8F8, 64);
    bool up = rd16(ARMS_WAY) == 2, left = !(i & 1);
    uint32_t blk = 0x05D98C + 0x44 * (i / 2), way = blk + (up ? 0x28 : 0x0C);
    charge(i / 2 ? blk : 0x05D984, i / 2 ? 30 : 46);
    charge(way, (up ? 0 : 2) + 18);
    if (up)
        bead_rises(i, s);
    else
        bead_falls(i, s);
    charge(way + 0x04, 30);
    charge(way + (left ? 0x16 : 0x10), (left ? 0 : 2) + 18);
    bead_spreads(left == up ? 0x05DE22 : 0x05DDD4, i, s);
    charge(way + (left ? 0x1A : 0x14), 16);
}

/* $5D692. A blow does nothing to the arm here, but it counts, though never as the last one. */
static void bead_off_arm(uint32_t a)
{
    charge(0x05D692, 26);
    if (!rd16(ARMS_OFF)) {
        charge(0x05D69C, 2 + 16);
        return;
    }
    charge(0x05D69E, 26);
    if (!rd16(ARMS_FLY)) {
        charge(0x05D6A8, 2 + 16);
        return;
    }
    uint32_t s = rd32(SPECIAL_NEXT);
    wr16(PART_SPRITES + TILE, 0xCE4); /* the claws, whichever has its turn */
    wr16(PART_SPRITES + 16 + TILE, 0xCE3);
    bead_start(0x05D6AA, 214, a);
    charge(0x05D6D6, 112);
    wr16(s + TYPE, 0x8071);
    wr32(s + BOXES, 0x020834);
    bead_flight(a, s);
    charge(0x05D6F8, 82);
    bead_drawn(a);
    if (rd16(ROD_HIT)) {
        bead_struck(0x05D712, a);
        charge(0x05D72C, 106);
        add16(BRAIN_BLOWS, 1);
        wr16(ARMS_LIT, 1);
        blow_over(0x05D77A);
    }
    charge(0x05D78C, 26);
    if (rd16(ARMS_HOME)) {
        static const uint32_t Clear[] = {ARMS_LEVEL, ARMS_WAY,     ARMS_OFF, ARMS_LONG,
                                         ARM_DOES,   ARM_DOES + 2, ARMS_FLY, ARMS_HOME};
        charge(0x05D796, 2 + 24);
        for (uint32_t n = 0; n < 10; n++) {
            charge(0x05D7A2, 28);
            wr16(BEADS_CLOCK + 2 * n, 0);
        }
        charge(0x05D7A8, -2 + 18);
        beads_do(0x059B44, BEAD_SWINGS);
        charge(0x05D7AC, 160);
        for (uint32_t i = 0; i < sizeof Clear / sizeof *Clear; i++)
            wr16(Clear[i], 0);
    }
    charge(0x05D7DC, 116);
}

/* $5E02A: a bead blows up, once its wait is over. The first one that's done ends it for all. */
static void bead_blows_up(uint32_t a)
{
    uint32_t s = rd32(SPECIAL_NEXT);
    charge(0x05E02A, 174);
    add16(SPECIAL_DRAWN, 1);
    wr16(s + FLAGS, 7);
    if (rd16(a + O_N)) {
        charge(0x05E048, 2 + 26);
        add16(a + O_N, 0xFFFF);
    } else {
        unsigned extra = 0;
        charge(0x05E050, 58);
        add16(a + O_CLOCK, 1);
        add16(a + O_TICKS, 1);
        if ((int16_t)rd16(a + O_TICKS) >= 0x30) {
            charge(0x05E0CE, 76);
            add16(BOSS_BEATEN, 1);
            wr16(BOSS_CLOCK, 0);
            wr16(BOSS_MOVED, 0);
            for (uint32_t i = 0; i < BEAD_COUNT; i++) {
                if (!(i & 1))
                    charge(0x05E0E8, 78);
                wr16(object(i), 0);
            }
            charge(0x05E104, -2 + 10);
            charge(0x05E0C0, 116);
            return;
        }
        charge(0x05E062, 2 + 26);
        bool shows = (int16_t)rd16(a + O_FRAME) < 4;
        if (shows) {
            charge(0x05E06C, 2 + 30);
            if (rd16(a + O_CLOCK) & 2) {
                charge(0x05E078, 2 + 58);
                wr16(a + O_CLOCK, 0);
                add16(a + O_FRAME, 1);
                if (rd16(a + O_FRAME) == 1) {
                    charge(0x05E08C, 2 + 20);
                    wr16(SOUND_REQUEST, 0x22F);
                }
                charge(0x05E094, 26);
                shows = (int16_t)rd16(a + O_FRAME) < 4;
                extra = 2;
            }
        }
        if (shows) {
            charge(0x05E09E, extra + 54);
            wr16(s + TILE, frame_tile(0x05E0C6, a));
        }
    }
    charge(0x05E0B0, 56);
    bead_drawn(a);
    charge(0x05E0C0, 116);
}

/* The fourth round's objects are its beads, and nothing else. */
void bead_step(uint32_t step, uint32_t a)
{
    if (step == BEAD_SWINGS)
        bead_on_arm(a);
    else if (step == BEAD_FLIES)
        bead_off_arm(a);
    else /* BEAD_BLOWS_UP */
        bead_blows_up(a);
}

/* The last round's, which comes after either episode's ending: an orb that bounces off the walls,
   and parts in two after enough of them, until there are four. They're the first of the round's
   objects, and share the blows they've had. Once they're beaten, each goes to the next middle line
   of the screen, counterclockwise, and spirals in from there. In the middle they're one again,
   which blinks, breaks up and flies off. */
#define ORB_COUNT 4u
#define ORB_MIDDLE 0x80
#define ORB_TILES 0x058ED4u
#define ORB_BLOWS 0x0F5CCCu   /* 2 for each */
#define ORBS_PARTED 0x0F5E5Au /* how many times */
/* A word an orb: */
#define ORB_STUCK 0x0F5E5Cu  /* ticks left after a blow, while no other counts */
#define ORB_BLINKS 0x0F5E64u /* ticks left after it has parted */

/* What they do, by O_STEP. While one bounces, O_N and O_TICKS count the walls, and O_WHO is the
   ticks left in the blow's colours. Then O_WHO is its way to the line. In the spiral O_N is the
   angle, O_DX how far off it is, and O_DY how fast it turns, both 16.16. */
#define ORB_BOUNCES 0x058E0Au
#define ORB_LEAVES 0x059394u
#define ORB_LINES_UP 0x059436u
#define ORB_SPIRALS 0x05958Eu
#define ORB_WAITS 0x059708u
#define ORB_ENDS 0x059820u

enum orb_way { GOES_DOWN, GOES_LEFT, GOES_RIGHT = 0x10, GOES_UP };

static uint32_t orb_index(uint32_t a) { return (a - OBJECTS) / 0x20; }

/* The original's tests for which one it is, from blk and then from next. */
static void orb_tests(uint32_t blk, unsigned blk_c, uint32_t next, uint32_t a)
{
    charge(blk, blk_c);
    for (uint32_t i = 0; i < orb_index(a); i++)
        charge(next + 0x0A * i, 2 + 24);
}

/* $58D8C: the first orb comes in, 80 ticks into the round. */
void orbs_step(void)
{
    uint16_t on = rd16(BOSS_ON);
    charge(0x058D8C, 126);
    if (on != 0xFFFF) {
        charge(0x058D9C, 2 + 30);
        if ((int16_t)on < 0x50) {
            charge(0x058DA8, 2 + 26);
            if (!on) {
                charge(0x058DB2, 2 + 20);
                objects_hide_1();
                charge(0x058DB8, 20);
                objects_hide_2();
                charge(0x058DBE, 20);
                wr16(0x0F5D56, 0); /* nothing in this round reads it */
            }
            charge(0x058DC4, 30);
            add16(BOSS_ON, 1);
        } else {
            uint32_t a = object(0);
            charge(0x058DCE, 148);
            wr16(a, 0xFFFF);
            wr32(a + O_STEP, ORB_BOUNCES);
            wr32(a + O_DX, 0u - 0x10000);
            wr32(a + O_DY, 0x28000);
            wr16(a + O_X, ORB_MIDDLE);
            wr16(a + O_Y, 0x20);
            wr16(BOSS_ON, 0xFFFF);
        }
    }
    charge(0x058E04, 116);
}

/* $58FE6: the blow's colours, those it blinks in, or its own. */
static void orb_colours(uint32_t a, uint32_t s)
{
    static const struct {
        uint32_t blk, blinks, own;
    } Orb[ORB_COUNT] = {{0x05903A, 0x059058, 0x059060},
                        {0x059068, 0x059086, 0x05908E},
                        {0x059096, 0x0590B4, 0x0590BC},
                        {0x0590C4, 0x0590E0, 0x0590E8}};
    uint32_t i = orb_index(a), n = i, blinks = ORB_BLINKS + 2 * i;
    charge(0x058FE6, 34);
    if (rd32(a + O_STEP) == ORB_BOUNCES) {
        charge(0x058FF2, 2 + 22);
        if (rd16(a + O_WHO)) {
            charge(0x058FFA, 2 + 46);
            add16(a + O_WHO, 0xFFFF);
            if (rd16(a + O_WHO) & 8) {
                charge(0x05900A, 2 + 32);
                wr16(s + FLAGS, 0xC);
                return;
            }
        }
    }
    orb_tests(0x059012, 24, 0x05901C, a);
    charge(Orb[i].blk, 26);
    if (rd16(blinks)) {
        charge(Orb[i].blk + 0x0A, 2 + 54);
        add16(blinks, 0xFFFF);
        if (!(rd16(blinks) & 8)) {
            charge(Orb[i].blinks, (i == 3 ? -2 : 2) + 32);
            wr16(s + FLAGS, 0xD);
            return;
        }
        if (i == 3) /* a slip of the original's: it has the first one's here */
            n = 0;
    }
    charge(Orb[n].own, 32);
    wr16(s + FLAGS, (uint16_t)(8 + n));
}

/* $59142: ORB_STUCK goes down. False once it's over. */
static bool orb_stuck(uint32_t a)
{
    static const uint32_t Blk[ORB_COUNT] = {0x05916E, 0x059182, 0x059196, 0x0591AA};
    uint32_t i = orb_index(a), stuck = ORB_STUCK + 2 * i;
    orb_tests(0x059142, 28, 0x05914E, a);
    charge(Blk[i], 26);
    if (!rd16(stuck)) {
        charge(0x05916C, 16);
        return false;
    }
    charge(Blk[i] + 0x08, -2 + 44);
    add16(stuck, 0xFFFF);
    return true;
}

/* $591BE: the newest one parts after enough walls, and the other half goes back the way it came. */
static void orb_parts(uint32_t a)
{
    static const struct {
        uint32_t newest, blk, parts;
        uint16_t walls;
        int extra;
    } Part[ORB_COUNT - 1] = {{0, 0x0591EC, 0x0591F8, 0x18, 0},
                             {0x059246, 0x05924E, 0x05925A, 8, -2},
                             {0x0592AA, 0x0592B4, 0x0592C2, 8, 2}};
    uint32_t n = rd16(ORBS_PARTED);
    charge(0x0591BE, 54);
    for (uint32_t i = 0; i < 2 && i < n; i++)
        charge(0x0591CE + 0x0C * i, 2 + 30);
    if (n < ORB_COUNT - 1) {
        if (n) /* the first is alone, and isn't tested for */
            charge(Part[n].newest, 24);
        if (!n || a == object(n)) {
            charge(Part[n].blk, (unsigned)(Part[n].extra + 26));
            if ((int16_t)rd16(a + O_N) >= Part[n].walls) {
                uint32_t b = object(n + 1);
                charge(Part[n].parts, 250);
                wr16(b, 0xFFFF);
                wr32(b + O_STEP, ORB_BOUNCES);
                wr32(b + O_DX, 0u - rd32(a + O_DX));
                wr32(b + O_DY, 0u - rd32(a + O_DY));
                wr16(b + O_X, rd16(a + O_X));
                wr16(b + O_Y, rd16(a + O_Y));
                wr16(b + O_N, 0);
                wr16(ORB_BLINKS + 2 * n, 0x20);
                wr16(ORB_BLINKS + 2 * n + 2, 0x20);
                add16(ORBS_PARTED, 1);
            } else
                charge(Part[n].blk + 0x0A, 2 + 10);
        }
    }
    charge(0x0591E6, (n < ORB_COUNT - 1 ? 0 : 2) + 44);
}

/* It turns, with the frame's step at blk. */
static void orb_turns(uint32_t blk, unsigned tile_c, uint32_t a, uint32_t s)
{
    animate(blk, a, 2, 6);
    charge(blk + 0x1A, tile_c);
    wr16(s + TILE, frame_tile(ORB_TILES, a));
}

/* $58EE0, off a wall. Every twelfth one swaps how fast it goes along and how fast up or down. */
static void orb_off_wall(uint32_t a)
{
    uint16_t at = rd16(TOUCHED);
    charge(0x058EF0, 2 + 50);
    add16(a + O_N, 1);
    add16(a + O_TICKS, 1);
    charge(0x059312, 26);
    if (rd16(a + O_TICKS) == 12) {
        uint32_t dx = rd32(a + O_DX);
        charge(0x05931C, 2 + 26);
        wr16(a + O_TICKS, 0);
        charge(0x059382, 80);
        wr32(a + O_DX, rd32(a + O_DY));
        wr32(a + O_DY, dx);
    } else
        charge(0x05933C, 16);
    charge(0x058EFC, 38);
    if (at & 1) {
        charge(0x058F0C, 2 + 24);
        wr32(a + O_DX, 0u - rd32(a + O_DX));
    }
    charge(0x058F10, 18);
    if (at & 2) {
        charge(0x058F18, 2 + 68);
        wr32(a + O_DY, 0u - rd32(a + O_DY));
    }
    charge(0x058F32, 16);
}

/* And after a blow, which sends it back. */
static void orb_struck(uint32_t a)
{
    uint32_t i = orb_index(a);
    charge(0x058F44, -2 + 42);
    wr32(a + O_DX, 0u - rd32(a + O_DX));
    orb_tests(0x0590F0, 24, 0x0590FA, a);
    charge(0x05911A + 0x0A * i, 36);
    wr16(ORB_STUCK + 2 * i, 0x30);
    charge(0x058F4C, 120);
    wr16(a + O_WHO, 0x10);
    add16(ORB_BLOWS, 2);
    wr16(SPECIAL_HIT, 0);
    wr16(BLOW_LANDED, 0);
    uint16_t limit = boss_limit();
    charge(0x058F74, 26);
    if ((int16_t)limit <= (int16_t)rd16(ORB_BLOWS)) {
        charge(0x058F7C, -2 + 310);
        for (uint32_t k = 0; k < ORB_COUNT; k++) {
            wr32(object(k) + O_STEP, ORB_LEAVES);
            wr16(OBJECT_SPRITES + 16 * k + TYPE, 0);
        }
        wr16(SOUND_REQUEST, 0xFF);
    }
    charge(0x058F32, 16);
}

/* $58E0A: it bounces off the walls till the blows have beaten it. */
static void orb_bounces(uint32_t a, uint32_t s)
{
    charge(0x058E0A, 46);
    add16(OBJECTS_DRAWN, 1);
    if (!rd16(a + O_WHO)) {
        charge(0x058E1A, 2 + 18);
        rock_touched(a);
        charge(0x058E1E, 26);
        if (rd16(ROCK_HIT)) {
            charge(0x058E28, 2 + 20);
            charge(0x04D882, 22);
            object_points(a, 0x100);
        }
    }
    charge(0x058E2E, 54);
    wr16(s + TYPE, 0x8071);
    wr32(s + BOXES, 0x020916);
    orb_colours(a, s);
    charge(0x058E3E, 166);
    add32(a + O_X, rd32(a + O_DX));
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    orb_turns(0x058E6A, 116, a, s);
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x10);
    wr16(a, rd16(OBJECTS_DRAWN));
    orb_parts(a);
    charge(0x058EA6, 10);
    charge(0x058EE0, 20);
    touch_sides(a);
    charge(0x058EE6, 26);
    if (rd16(TOUCHED)) {
        orb_off_wall(a);
        return;
    }
    charge(0x058F34, 18);
    bool stuck = orb_stuck(a);
    charge(0x058F38, 14);
    if (!stuck) {
        charge(0x058F3C, -2 + 26);
        if (rd16(ROCK_HIT)) {
            orb_struck(a);
            return;
        }
    }
    charge(0x058ED2, 16);
}

/* $59394: beaten, it turns to where it has to go. It isn't drawn this once. */
static void orb_leaves(uint32_t a)
{
    bool right = (int16_t)rd16(a + O_X) > ORB_MIDDLE, low = (int16_t)rd16(a + O_Y) > ORB_MIDDLE;
    uint32_t dx = 0, dy = 0;
    enum orb_way way;
    charge(0x059394, 42);
    charge(right ? 0x0593A2 : 0x0593EC, (right ? 2 : 0) + 26);
    if (low) {
        charge(right ? 0x0593AC : 0x0593F6, 2 + 104);
        way = right ? GOES_UP : GOES_RIGHT;
    } else {
        charge(right ? 0x0593CC : 0x059416, 104);
        way = right ? GOES_LEFT : GOES_DOWN;
    }
    if (way == GOES_RIGHT || way == GOES_LEFT)
        dx = way == GOES_RIGHT ? 0x10000 : 0u - 0x10000;
    else
        dy = way == GOES_DOWN ? 0x10000 : 0u - 0x10000;
    wr16(a + O_WHO, (uint16_t)way);
    wr32(a + O_DX, dx);
    wr32(a + O_DY, dy);
    wr32(a + O_STEP, ORB_LINES_UP);
}

/* $594A4: whether it's on its line. The spiral starts there. */
static bool orb_on_line(uint32_t a)
{
    static const struct {
        uint16_t way, angle;
        uint32_t blk, line, off; /* what's to be in the middle, and what says how far off it is */
    } Way[4] = {{GOES_DOWN, 0x80, 0x0594CE, O_Y, O_X},
                {GOES_LEFT, 0xC0, 0x05952E, O_X, O_Y},
                {GOES_RIGHT, 0x40, 0x05955E, O_X, O_Y},
                {GOES_UP, 0xFF, 0x0594FE, O_Y, O_X}};
    uint32_t n = 0;
    charge(0x0594A4, 26);
    while (n < 3 && rd16(a + O_WHO) != Way[n].way)
        charge(0x0594A4 + 0x0A * ++n, 2 + 26);
    charge(Way[n].blk, 26);
    bool there = rd16(a + Way[n].line) == ORB_MIDDLE;
    if (there) {
        bool before = n < 2; /* it's left of the middle, or above it */
        uint32_t off = rd32(a + Way[n].off) - (ORB_MIDDLE << 16);
        charge(Way[n].blk + 0x0A, 2 + (before ? 118 : 120));
        wr32(a + O_STEP, ORB_SPIRALS);
        wr16(a + O_N, Way[n].angle);
        wr32(a + O_DX, before ? 0u - off : off);
        wr32(a + O_DY, 0);
    }
    charge(Way[n].blk + 0x2E, 16);
    return there;
}

/* $59436: beaten, it goes to a middle line of the screen. */
static void orb_lines_up(uint32_t a, uint32_t s)
{
    charge(0x059436, 18);
    orb_colours(a, s);
    charge(0x05943A, 18);
    bool there = orb_on_line(a);
    charge(0x05943E, 18);
    if (!there) {
        charge(0x059446, 2 + 80);
        add32(a + O_Y, rd32(a + O_DY));
        add32(a + O_X, rd32(a + O_DX));
    }
    charge(0x059456, 86);
    place(a, s);
    orb_turns(0x059472, 82, a, s);
}

/* Where it is along one axis, by its angle's sine or cosine: the original has blk for one that's
   below 0. */
static uint32_t orb_at(uint32_t blk, uint32_t a, uint32_t d)
{
    bool below = d & 0xF0000000;
    charge(below ? blk : blk + 0x12, below ? 2 + 38 : 32);
    d = swing_times(d, rd16(a + O_DX));
    if (below)
        charge(blk + 0x0C, 16);
    return d + (ORB_MIDDLE << 16);
}

/* $5958E: it spirals in to the middle, faster and faster. */
static void orb_spirals(uint32_t a, uint32_t s)
{
    charge(0x05958E, 38);
    wr16(SOUND_REQUEST, 0x33A);
    orb_colours(a, s);
    charge(0x05959A, 34);
    uint16_t angle = rd16(a + O_N) & 0xFF;
    if (!angle) {
        charge(0x0595A8, 2 + 16);
        wr16(a + O_N, 0xFF); /* already for the y, but not for the x */
    }
    charge(0x0595AE, 74);
    if (angle >= 0x80) {
        charge(0x0595C4, -2 + 16);
        angle = 0x100 - angle;
    }
    charge(0x0595CC, 94);
    wr32(a + O_X, orb_at(0x0595E2, a, cosine(angle)));
    charge(0x0595FE, 66);
    charge(0x05961C, 78);
    uint32_t d = sine(0x059634, rd16(a + O_N));
    charge(0x059644, 94);
    wr32(a + O_Y, orb_at(0x05965A, a, d));
    charge(0x059676, 90);
    add32(a + O_DX, 0u - 0x4000);
    if ((int16_t)rd16(a + O_DX) <= 0) {
        charge(0x059692, 2 + 72);
        wr32(a + O_STEP, ORB_WAITS);
        wr32(a + O_X, ORB_MIDDLE << 16);
        wr32(a + O_Y, ORB_MIDDLE << 16);
    }
    charge(0x0596AA, 146);
    add32(a + O_DY, 0x2000);
    wr16(a + O_N, rd16(a + O_N) - rd16(a + O_DY));
    place(a, s);
    orb_turns(0x0596D6, 82, a, s);
}

/* $59708: in the middle, till all four are. */
static void orb_waits(uint32_t a, uint32_t s)
{
    uint16_t at = 0;
    charge(0x059708, 18);
    orb_colours(a, s);
    charge(0x05970C, 86);
    place(a, s);
    orb_turns(0x059728, 228, a, s);
    for (uint32_t i = 0; i < ORB_COUNT; i++)
        at |= rd16(object(i) + O_X) | rd16(object(i) + O_Y);
    if (at != ORB_MIDDLE) {
        charge(0x059798, 2 + 16);
        return;
    }
    /* whether each player is there, to no end */
    charge(0x05979A, 34);
    charge(0x0597A8, (rd16(PLAYER_SPRITES + TILE) ? 2 : 0) + 34);
    charge(0x0597B6, (rd16(PLAYER_SPRITES + 16 + TILE) ? 2 : 0) + 416);
    for (uint32_t i = 0; i < ORB_COUNT; i++) {
        uint32_t b = object(i);
        wr32(b + O_STEP, ORB_ENDS);
        wr16(b + O_TICKS, 0);
        wr32(b + O_DX, 0);
        wr32(b + O_DY, 0);
    }
}

/* $59820: it blinks, breaks up in six pictures, and flies off in two more. The first one ends the
   round for all. */
static void orb_ends(uint32_t a, uint32_t s)
{
    static const struct {
        uint16_t until, colours;
    } Turns[3] = {{0x40, 8}, {0x80, 0xD}, {0x90, 8}};
    charge(0x059820, 178);
    add32(a + O_Y, rd32(a + O_DY));
    add32(a + O_X, rd32(a + O_DX));
    place(a, s);
    add16(a + O_TICKS, 1);
    int16_t ticks = (int16_t)rd16(a + O_TICKS);
    uint32_t n = 0, look = 0;
    while (n < 3 && ticks >= Turns[n].until)
        if (++n < 3)
            charge(0x059844 + 0x0A * n, 2 + 26);
    if (n == 3) {
        charge(0x059862, 2 + 42);
        wr16(s + FLAGS, 8);
        while (look < 6 && ticks >= 0x94 + 4 * (int)look)
            if (++look < 6)
                charge(0x059868 + 0x0A * look, 2 + 26);
        if (look == 6) {
            charge(0x0598A4, 2 + 26);
            if (ticks == 0xA8) {
                charge(0x0598AE, 2 + 20);
                wr16(SOUND_REQUEST, 0x224);
            }
            charge(0x0598B6, 50);
            wr32(a + O_DY, 0u - 0x30000);
            if (ticks >= 0xB0) {
                look = 7;
                charge(0x0598C8, 2 + 26);
            }
        }
        if (ticks < 0xF0) {
            charge(0x05991E + 0x0A * look, 26);
            wr16(s + TILE, (uint16_t)(0xD00 + 4 * look));
            add16(a + O_CLOCK, 1);
            charge(0x0599A4, 32);
            return;
        }
        charge(0x0598D2, 2 + 136);
        for (uint32_t i = 0; i < ORB_COUNT; i++)
            wr16(object(i), 0);
        wr16(SPECIAL_OVER, 1);
        wr16(BOSS_BEATEN_TOO, 1);
        n = 0;
    }
    charge(n == 1 ? 0x059914 : 0x05990A, 26);
    wr16(s + FLAGS, Turns[n].colours);
    charge(0x05996E, 30);
    orb_turns(0x05997A, 50, a, s);
    charge(0x0599A4, 32);
}

/* The last round's objects are its orbs, and nothing else. Returns where the next sprite goes. */
uint32_t orb_step(uint32_t step, uint32_t a, uint32_t s)
{
    switch (step) {
    case ORB_BOUNCES:
        orb_bounces(a, s);
        break;
    case ORB_LEAVES:
        orb_leaves(a);
        return s;
    case ORB_LINES_UP:
        orb_lines_up(a, s);
        break;
    case ORB_SPIRALS:
        orb_spirals(a, s);
        break;
    case ORB_WAITS:
        orb_waits(a, s);
        break;
    default: /* ORB_ENDS */
        orb_ends(a, s);
    }
    return s + 16;
}
