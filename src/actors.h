#ifndef ACTORS_H
#define ACTORS_H

#include "mem.h"

/* What the original has from +0 in a sprite's or an actor's record. A pass of the
   collisions sets the boxes it goes by, then reads what they touched. */
#define TYPE 0x0 /* negative while it can be touched, and what it is in the low byte */
#define HIT 0x2  /* the other's type, and a bit from $8000 down for each own box it's in */
#define BOXES 0x4
#define FLAGS 0x8   /* the low 4 its colours */
#define FACING 0x40 /* of FLAGS: right */
#define X 0xA
#define Y 0xC
#define TILE 0xE /* 0: it isn't there */

/* The two players' states, $80 bytes each. From +0, a copy of the sprite as the
   last tick left it. */
#define P1_STATE 0x0F4124u
#define P_IN 0x14 /* 0: to be put in the round */
#define P_LIVES 0x16
#define P_IMMUNE 0x18 /* ticks left in which nothing touches them */
#define P_TILE 0x1A   /* the sprite's, while it blinks */
#define P_X_PART 0x1E /* what a tick moves them, 16.16; the fraction stays */
#define P_Y_PART 0x22
#define P_INPUT 0x26 /* the last tick's */
#define P_DOING 0x28 /* players.c's doing */
#define P_WAS_DOING 0x2A
#define P_CLOCK 0x2C /* 16.16: a frame of the animation is due at 1 */
#define P_FRAME 0x30 /* with the rod swung, 3 and 4: each way */
#define P_BUSY 0x32  /* not 0: seen through to its end. -1: the rod has let go, or missed */
#define P_ENDED 0x34 /* the animation: 1 it came round, 2 it's in its last part */
#define P_ANGLE 0x36 /* of the curve out of the screen, 256 to the circle */
#define P_DX 0x38    /* 16.16 a tick */
#define P_DY 0x3C
#define P_NEXT 0x40 /* P_DOING, and the sprite's FLAGS, from the end of this tick */
#define P_NEXT_FLAGS 0x42
#define P_LADDERS 0x44 /* each of these four and P_ON_RISER is two HITs */
#define P_HURT 0x48
#define P_NEAR 0x4C
#define P_CAUGHT 0x50
#define P_ON_RISER 0x54 /* on a riser: the ladders don't count */
#define P_ON_DRIFTER 0x58
#define P_ON_BOBBER 0x5C
#define P_HURT_TOO 0x60
#define P_SIDES 0x64   /* what ground_find found: 1 below, 2 right, 4 left */
#define P_ROD 0x66     /* the last of the rod's sprites */
#define P_HELD 0x6A    /* the enemy on it */
#define P_PLACING 0x6E /* a ladder: 1 up, 2 down */
#define P_PLACED 0x70  /* its frame */
#define P_PLACE_CLOCK 0x72
#define P_CLEARED 0x76 /* bit 15, and the ticks left once the round is cleared */
#define P_WARPED 0x78  /* 1: up has to be let go before the next door */

/* The enemies', $A0 bytes each. From +0, a copy as in the players'. */
#define E_SPRITE 0x10
#define E_RECORD 0x14
#define E_FIRST_RECORD 0x18
#define E_HARMS 0x1C /* 0 or less: it's over, and does the players nothing */
#define E_IN 0x1E    /* 0 once it's gone */
#define E_KIND 0x20
#define E_PACE 0x22   /* 0-16: which of its kind's plans it picks from... */
#define E_PLAN_N 0x24 /* ...the eight of that, and which it was */
#define E_PLAYER 0x26 /* the one it's after, 1 or 2 */
#define E_TARGET_X 0x28
#define E_TARGET_Y 0x2A
#define E_PLAN 0x2C /* $41-$4B */
#define E_PLAN_TICKS 0x2E
#define E_SPEED_N 0x30 /* what the speeds start from */
#define E_SPEED 0x32   /* these four are 16.16 a tick */
#define E_CLIMB_N 0x36
#define E_CLIMB 0x38
#define E_PACES 0x3C /* the animation's */
#define E_CLIMB_PACES 0x40
#define E_DROP 0x44   /* what it leaves, or 0 for any */
#define E_X_PART 0x46 /* as P_X_PART */
#define E_Y_PART 0x4A
#define E_STICK 0x4E /* where it wants to go, as a player's input */
#define E_WAS_STICK 0x50
#define E_DOING 0x52 /* enemies.c's */
#define E_WAS_DOING 0x54
#define E_CLOCK 0x56 /* 16.16 */
#define E_FRAME 0x5A
#define E_BUSY 0x5C  /* the animation is to be seen through */
#define E_ENDED 0x5E /* it has come to its end */
#define E_DX 0x60    /* 16.16 a tick */
#define E_DY 0x64
#define E_NEXT 0x68 /* E_DOING, and the sprite's FLAGS, from the end of this tick */
#define E_NEXT_FLAGS 0x6A
#define E_LADDERS 0x6C
#define E_HURTS 0x70
#define E_NEAR 0x74
#define E_CAUGHT 0x78
#define E_ON_RISER 0x80
#define E_ON_DRIFTER 0x84
#define E_ON_BOBBER 0x88
#define E_SIDES 0x8C  /* as P_SIDES */
#define E_BLOWS 0x8E  /* how many; $100 and $200 for whose; bit 15 from one to the next swing */
#define E_THROWN 0x92 /* off the rod: 1 or, off the left side, -1 */
#define E_ANGLE 0x94  /* of that, or of a flier's way */
#define E_SHOT 0x96   /* the one it has out, or its other parts' first sprite */
#define E_PARTS 0x9A  /* how many of those there are */
#define E_WARPED 0x9C /* 1: up has to be let go before the next door */

/* The round's objects', 20 of $20 bytes. +0 is 0 with none there, -1 with one that hasn't
   been drawn yet, and else which of the tick's sprites it was, from 1. */
#define OBJECTS 0x0F5652u
#define OBJECT_COUNT 20u
#define O_STEP 0x2 /* the original's routine for what it's doing */
#define O_X 0x6    /* these four are 16.16 */
#define O_Y 0xA
#define O_DX 0xE
#define O_DY 0x12
#define O_N 0x16 /* which of its lot it is, or an angle, or its bounces */
#define O_CLOCK 0x18
#define O_FRAME 0x1A
#define O_TICKS 0x1C
/* 0-2 while it settles. Then $10 or $20 for whose it is, + 3 to go left, 4 to go right,
   or 5 once it's struck an enemy. */
#define O_WHO 0x1E

#define SPECIAL_ROUND 0x0F3050u
#define SPECIAL_OVER 0x0F3052u
#define BOSS_BEATEN_TOO 0x0F3054u /* set with it, once its enemy is beaten */
/* What the next blow takes off a special round's enemy, with $100 or $200 for whose it is.
   Six words, one each for a boss's parts. */
#define SPECIAL_HIT 0x0F3056u
#define BLOW_LANDED 0x0F5938u /* 1 with one of them */
#define BOSS_FRAME 0x0F5C52u  /* in rounds 2 and 4 to 7: which of its lists of boxes */
#define BOSS_X 0x0F0020u      /* layer 2's scroll, where that enemy is */
#define BOSS_Y 0x0F0024u
#define SPECIAL_TIME 0x0F3068u /* ticks left for its bonus, or -1 for no limit */
/* 1 by a player. Or 1 past a side of the screen, and 2 past the top or the bottom. */
#define TOUCHED 0x0F593Au
#define ROCK_HIT 0x0F593Eu /* a rod has touched this rock, or this orb of round $14 */
/* The words from here to OBJECTS_GONE are 0 at the start of a tick. The first are counts
   of each kind of object, which the original only keeps. */
#define OBJECT_COUNTS 0x0F58D2u
#define OBJECTS_DRAWN 0x0F590Cu  /* sprites so far this tick */
#define SPECIAL_DRAWN 0x0F590Eu  /* the same for a special round's own */
#define OBJECTS_GONE 0x0F5912u   /* sprites to hide after the last one */
#define SPECIAL_GONE 0x0F5C94u   /* the same for a special round's own */
#define SPECIAL_NEXT 0x0F5CB8u   /* where the next of those goes */
#define RICOCHET_DROPS 0x0F5D22u /* ricochets still to split */
#define PLAYER_SPRITES 0x0F8440u
#define ROD_SPRITES 0x0F8010u    /* 4 a player */
#define SHOT_SPRITES 0x0F8210u   /* the enemies' shots', 5 */
#define OBJECT_SPRITES 0x0F8090u /* the round's objects', 20 */
#define SPRITES_WERE 0x0F596Cu   /* these as of the last tick */
#define MOVER_SPRITES 0x0F81D0u  /* the risers', the drifters' or the bobbers': 2, and 2 below */
/* The enemies' own other parts', 20, or a special round's own objects'. */
#define PART_SPRITES 0x0F8260u
#define PART_SPRITES_WERE 0x0F5AAEu /* as of the last tick */
/* 2 for the planes of episode 2's special round $11, or the robots of round $12.
   The next two are to these what SPECIAL_NEXT and SPECIAL_GONE are to a special round's others. */
#define PLANE_SPRITES 0x0F8460u
#define PLANE_NEXT 0x0F6000u
#define PLANES_GONE 0x0F6004u

/* What most of the special rounds' enemies on layer 2 have. */
#define BLOW 0x0F594Au /* the last one, as in SPECIAL_HIT */
#define BOSS_ON 0x0F5CBCu
#define BOSS_BEATEN 0x0F6014u
#define SPAWN_DUE 0x0F5C92u /* one is to come out */
#define BOSS_ACTS 0x0F5C7Eu /* 1 while what it's doing goes on */
#define BOSS_TICKS 0x0F5D16u
#define BOSS_RESTED 0x0F5C78u /* this and the next four count ticks */
#define BOSS_MOVED 0x0F5C7Au
#define BOSS_CLOCK 0x0F5C7Cu
#define SHAPE_CLOCK 0x0F5C8Eu
#define FORM_CLOCK 0x0F5D28u
#define PART_LIT 0x0F5D10u   /* 1: in the blow's colours. For the last two forms: boss6_flashes */
#define BOSS_LEG 0x0F5C66u   /* which of its ways it's on */
#define BOSS_LEG_X 0x0F5C68u /* where the last one ended */
#define BOSS_LEG_Y 0x0F5C6Au
#define BOSS_STAYS 0x0F5C54u /* 1 while the second boss is up, or once a leg is under way */
/* A leg that's a swing goes along a circle. */
#define SWING_AT 0x0F5C56u /* a long, 16.16: the angle, 256 to the circle */
#define SWING_TO 0x0F5C5Au
#define SWING_BACKWARD 0x0F5C5Eu /* 1: the angle goes down */
#define SWING_X 0x0F5C60u        /* the middle of the circle */
#define SWING_Y 0x0F5C62u
#define SWING_DONE 0x0F5C64u
#define SWING_SPEED 0x0F5C6Eu /* 16.16 a tick */
/* Round $13's: which of its four fives of objects has its turn this tick, the last ones first. */
#define SPECIAL_SHARE 0x0F5ECAu

static inline uint32_t player(uint32_t p) { return P1_STATE + 0x80 * p; }
static inline uint32_t enemy(uint32_t e) { return ENEMIES + 0xA0 * e; }
static inline uint32_t object(uint32_t i) { return OBJECTS + 0x20 * i; }

/* An object's sprite goes where it is. */
static inline void place(uint32_t a, uint32_t s)
{
    wr16(s + X, rd16(a + O_X));
    wr16(s + Y, rd16(a + O_Y));
}

/* The first part of a sprite, but its place. */
static inline void look(uint32_t s, uint32_t boxes, uint16_t flags)
{
    wr16(s + TYPE, boxes ? 0x8071 : 0);
    if (!boxes)
        wr16(s + HIT, 0);
    wr32(s + BOXES, boxes);
    wr16(s + FLAGS, flags);
}

/* It's drawn at s: returns where the next one is. count is 0 if its kind has none. */
static inline uint32_t drawn(uint32_t a, uint32_t s, uint32_t count)
{
    if (count)
        add16(count, 1);
    wr16(a, rd16(OBJECTS_DRAWN));
    return s + 16;
}

static inline uint16_t frame_tile(uint32_t tiles, uint32_t a)
{
    return rd16(tiles + 2u * rd16(a + O_FRAME));
}

static inline void start_over(uint32_t a)
{
    for (uint32_t w = O_N; w < O_WHO; w += 2)
        wr16(a + w, 0);
}

#endif
