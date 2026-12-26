#ifndef ACTORS_H
#define ACTORS_H

#include "mem.h"

/* What the original has from +0 in a sprite's or an actor's record. A pass of the
   collisions sets the boxes it goes by, then reads what they touched. */
#define TYPE 0x0 /* negative while it can be touched, and what it is in the low byte */
#define HIT 0x2  /* the other's type, and a bit from $8000 down for each own box it's in */
#define BOXES 0x4
#define FLAGS 0x8 /* bit 6: facing right; the low 4 its colours */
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

/* The enemies', $A0 bytes each. */
#define E_SPRITE 0x10
#define E_RECORD 0x14
#define E_HARMS 0x1C /* 0: it does the players nothing */
#define E_LADDERS 0x6C
#define E_HURTS 0x70
#define E_NEAR 0x74
#define E_CAUGHT 0x78
#define E_ON_RISER 0x80
#define E_THROWN 0x92
#define E_THROWN_FOR 0x94

#define SPECIAL_ROUND 0x0F3050u
#define PLAYER_SPRITES 0x0F8440u
#define ROD_SPRITES 0x0F8010u    /* 4 a player */
#define SHOT_SPRITES 0x0F8210u   /* the enemies' shots', 5 */
#define OBJECT_SPRITES 0x0F8090u /* the round's objects', 20 */
#define MOVER_SPRITES 0x0F81D0u  /* the risers', the drifters' or the bobbers': 2, and 2 below */
#define PART_SPRITES 0x0F8260u   /* the enemies' own other parts', 20 */

static inline uint32_t player(uint32_t p) { return P1_STATE + 0x80 * p; }
static inline uint32_t enemy(uint32_t e) { return ENEMIES + 0xA0 * e; }

#endif
