/* The players, once a tick, in a round and in the demo. The original has much of
   it twice, for each player or each way to go. Charges as in game.c. */
#include "actors.h"
#include "game.h"

#define EXTRA_LETTERS 0x0F4230u  /* a word a player: the letters of EXTRA they have */
#define NEW_LETTERS 0x0F4234u    /* 5 words a player: the ones they've just got */
#define PLAYER_TICKS 0x0F4248u   /* the texts of a player who's out blink by it */
#define GROUND_FLOWER 0x0F424Cu  /* the flower tile ground_find found last */
#define FLOWERS_PICKED 0x0F594Cu /* each flower's player, 1 or 2 */
#define PLAYERS_DONE 0x0F306Au   /* bit 0 player 1, bit 1 player 2: danced to the end */
#define PLACED_SPRITES 0x0F85A0u /* 3 a player, for the ladder being placed */

/* What a player can be doing: P_DOING, P_NEXT, and the animations' order. */
enum doing {
    IDLE,
    WALK_RIGHT,
    WALK_LEFT,
    CLIMB_DOWN,
    CLIMB_UP,
    ROD_OUT, /* with nothing to catch */
    PLACE_LADDER,
    ROD_CATCH,
    SWING, /* and back, in turn */
    SWING_BACK,
    CLIMB_IDLE,
    FALL,
    STAND,
    HURT,
    OUT, /* off the screen in a curve */
    CLEARED,
    APPEAR = 17, /* in the round's first ticks, and out of a warp door */
};

/* An input word's bits, active high. */
#define IN_RIGHT 1
#define IN_LEFT 2
#define IN_DOWN 4
#define IN_UP 8
#define IN_ROD 0x10
#define IN_LADDER 0x20

static bool is_p1(uint32_t a) { return a == P1_STATE; }
/* By the sprite as of the last tick, so not yet for one who's just come in. */
static bool looks_p1(uint32_t a) { return (rd16(a + TYPE) & 0xF0) == 0x10; }

/* $E95E on: one EXTRA letter, i, or 5 for the spaces: two texts, one after the
   other. */
static void letter_text(uint32_t d, uint32_t i)
{
    uint32_t blk = 0x00E95E + d + 0x22 * i;
    charge(blk, 68);
    uint32_t next = draw_text_wide_at(0x00ECFE + d + 0x20 * i);
    charge(blk + 0x12, 60);
    draw_text_wide_at(next);
    charge(blk + 0x20, 16);
}

/* $E818, $EEB6: a player's side of the screen: their score, their lives and the
   letters they've just got. The second player's code and texts are $69E on. */
static void player_text(uint32_t p, uint32_t a)
{
    uint32_t d = 0x69E * p, got = NEW_LETTERS + 10 * p, letters = EXTRA_LETTERS + 2 * p;
    charge(0x00E818 + d, 116);
    draw_text_at(0x00EB08 + d);
    charge(0x00E82E + d, 92);
    draw_number_at(0x00EB1E + d);
    charge(0x00E844 + d, 142);
    int16_t lives = (int16_t)rd16(a + P_LIVES);
    if (lives == -1) {
        charge(0x00E85C + d, -2 + 68);
        draw_text_at(0x00EC04 + d); /* FREE */
        charge(0x00E86E + d, 10);
    } else {
        charge(0x00E870 + d, 18);
        if (lives > 6) {
            charge(0x00E876 + d, -2 + 8);
            lives = 7;
        }
        charge(0x00E87A + d, 52);
        uint32_t table = 0x00EB32 + d;
        if (rd16(0x0F3012)) { /* another version's; main clears it */
            charge(0x00E88C + d, -2 + 12);
            table = 0x00EC18 + d;
        }
        charge(0x00E892 + d, 74);
        draw_text_wide_at(rd32(table + 4u * (uint32_t)(lives - 1)));
    }
    charge(0x00E8A2 + d, 114);
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t blk = 0x00E8CC + d + 0x20 * i - 0x20;
        if (i)
            charge(blk, 22);
        if (rd16(got + 2 * i)) {
            charge(blk + (i ? 6 : 8), -2 + 18);
            letter_text(d, i);
            charge(blk + (i ? 10 : 12), i ? 58 : 54);
            wr16(got + 2 * i, 0xFFFF);
            wr16(letters, (uint16_t)(rd16(letters) | 1u << i));
        }
    }
    charge(0x00E94C + d, 26);
    if (!rd16(letters)) {
        charge(0x00E954 + d, -2 + 18);
        letter_text(d, 5);
    }
    charge(0x00E958 + d, 52);
}

/* $EA4C, $F0EA: INSERT COIN for a player who's out; $EAAA, $F148: PUSH and their
   button. Both blink. */
static void start_text(uint32_t p, bool credits)
{
    uint32_t blk = 0x00EA4C + 0x69E * p + (credits ? 0x5E : 0);
    uint32_t text = 0x00EDFE + 0x69E * p + (credits ? 0x2E : 0);
    charge(blk, 70);
    if (!(rd16(PLAYER_TICKS) & 0x10)) {
        charge(blk + 0x0E, -2 + 68);
        draw_text_at(text);
        charge(blk + 0x20, 68);
        draw_text_at(text + 0x16);
        charge(blk + 0x32, 10);
    } else {
        charge(blk + 0x34, 68);
        draw_text_at(text + 0x5C);
        charge(blk + 0x46, 68);
        draw_text_at(text + 0x72);
    }
    charge(blk + 0x58, 60);
}

/* What the map has at x, y: bit is set in sides for something solid, and else
   cleared. A flower counts as nothing: it sets sides' bit 16. */

/* $10F36: in a round, by layer 2's tile. The original steps to it a tile at a
   time, round each edge of the layer's page. */
static uint32_t map2_probe(uint32_t sides, uint16_t x, uint16_t y, unsigned bit)
{
    uint32_t map = rd32(MAP2);
    uint16_t col = map & 0x3FF, row = map & 0xFC00;
    charge(0x010F36, 74);
    if (x & 0x8000) {
        charge(0x011006, 18);
        charge(0x01100C, 76);
        return sides & ~(1u << bit);
    }
    charge(0x010F42, 2 + 48);
    if (x >> 4) {
        charge(0x010F52, -2 + 4);
        for (unsigned n = x >> 4; n--;) {
            charge(0x010F54, 26);
            col = (col + 0x20) & 0x3FF;
        }
        charge(0x010F60, 4 + 10);
    }
    charge(0x010F64, 48);
    row = (uint16_t)(row + col);
    col = row & 0x1F;
    row &= 0xFFE0;
    if (y >> 4) {
        charge(0x010F74, -2 + 4);
        for (unsigned n = y >> 4; n--;) {
            charge(0x010F76, 26);
            col = (col + 2) & 0x1F;
            if (!col) {
                charge(0x010F80, -2 + 26);
                row = (uint16_t)(row + 0x400);
                if ((int16_t)row < 0x4000) {
                    charge(0x010F8A, -2 + 16);
                    row = (row & 0xFFF) | 0x7000;
                }
                charge(0x010F92, 18); /* never past $7FFF as a signed word */
            }
            charge(0x010FA0, 10);
        }
        charge(0x010FA4, 4 + 10);
    }
    charge(0x010FA8, 42);
    uint32_t at = (map & 0xFFFF0000) | (uint16_t)(row + col);
    uint16_t tile = rd16(at) & 0xFFF;
    bool solid = false, flower = false;
    if (tile) {
        charge(0x010FB8, -2 + 30);
        if (rd16(EPISODE) == 1) {
            charge(0x010FC2, -2 + 18);
            if (tile >= 0x4A) {
                charge(0x010FC8, -2 + 18);
                flower = tile <= 0x5B;
                if (flower)
                    charge(0x010FCE, -2 + 10);
            }
        } else {
            charge(0x010FD0, 18);
            if (tile >= 0x86A) {
                charge(0x010FD6, -2 + 18);
                flower = tile <= 0x879;
                if (flower)
                    charge(0x010FDC, -2 + 10);
            }
            if (!flower) {
                charge(0x010FDE, 18);
                if (tile >= 0xA50) {
                    charge(0x010FE4, -2 + 18);
                    flower = tile <= 0xA57;
                    if (flower)
                        charge(0x010FEA, -2 + 10);
                }
            }
        }
        if (flower) {
            charge(0x010FFA, 36);
            sides |= 0x10000;
            wr32(GROUND_FLOWER, at);
        } else {
            charge(0x010FEC, 18);
            solid = true;
            if (tile >= 0x5C) {
                charge(0x010FF2, -2 + 18);
                solid = tile > 0x60;
                if (!solid)
                    charge(0x010FF8, -2 + 10);
            }
        }
    }
    if (solid)
        charge(0x01100A, 6);
    else
        charge(0x011006, 18);
    charge(0x01100C, 76);
    return solid ? sides | 1u << bit : sides & ~(1u << bit);
}

/* $11138: in a special one, by the tile's colour in layer 1. */
static uint32_t map1_probe(uint32_t sides, uint16_t x, uint16_t y, unsigned bit)
{
    bool solid;
    unsigned extra = 0;
    charge(0x011138, 98);
    uint32_t at = rd32(MAP1) + (uint32_t)(int16_t)((x & 0xFFF0) << 1) + ((y & 0xFFF0) >> 3);
    uint16_t colour = rd16(at) & 0xF000;
    if (rd16(SPECIAL_ROUND) == 0x14) {
        charge(0x011158, -2 + 18);
        solid = colour == 0x5000;
        if (!solid)
            charge(0x01115E, -2 + 10);
    } else {
        charge(0x011160, 30);
        if (rd16(EPISODE) == 1) {
            charge(0x01116A, -2 + 18);
            solid = colour == 0;
            if (!solid)
                charge(0x011170, -2 + 10);
        } else {
            charge(0x011172, 18);
            solid = colour == 0xF000;
            extra = -2u;
        }
    }
    if (solid)
        charge(0x01117C, 6);
    else
        charge(0x011178, extra + 18);
    charge(0x01117E, 16);
    return solid ? sides | 1u << bit : sides & ~(1u << bit);
}

/* $10DE6: what's around the sprite s: bit 0 below it, 1 right, 2 left. Narrow is
   for what's thinner than its 16 pixels, as the players are, and in a round it has
   bit 3 too, in the middle. The original takes narrow and returns in D7. */
uint32_t ground_find(uint32_t s, bool narrow)
{
    static const struct look {
        uint32_t test; /* the block that looks if there's ground yet */
        int8_t under;  /* where to look again if there isn't */
        uint8_t n;
        struct {
            uint32_t blk;
            int8_t dx, dy;
            uint8_t bit;
        } probe[4];
    } Way[2][2] = {
        {{0x010E5E, 0, 3, {{0x010E08, 0, 15, 2}, {0x010E1E, 16, 15, 1}, {0x010E3E, 16, 16, 0}}},
         {0x010F08,
          -4,
          4,
          {{0x010E8A, 0, 8, 3},
           {0x010EA8, -12, 15, 2},
           {0x010EC8, 12, 15, 1},
           {0x010EE8, 4, 16, 0}}}},
        {{0x011080, 0, 3, {{0x01102A, 0, 12, 2}, {0x011040, 16, 12, 1}, {0x011060, 16, 16, 0}}},
         {0x01110A, -4, 3, {{0x0110AC, -12, 12, 2}, {0x0110CA, 12, 12, 1}, {0x0110EA, 4, 16, 0}}}},
    };
    bool special = rd16(SPECIAL_ROUND);
    uint32_t (*probe)(uint32_t, uint16_t, uint16_t, unsigned) = special ? map1_probe : map2_probe;
    charge(0x010DE6, 26);
    charge(special ? 0x011012 : 0x010DF0, (special ? 0 : 2) + 106);
    uint16_t x = rd16(s + X), y = rd16(s + Y);
    const struct look *w = &Way[special][narrow];
    uint32_t sides = 0, test = w->test;
    for (unsigned i = 0; i < w->n; i++) {
        uint16_t at = (uint16_t)(x + w->probe[i].dx);
        charge(w->probe[i].blk, i ? 126 : narrow ? 96 : 2 + 80);
        if (i || narrow)
            at &= 0xFF;
        sides = probe(sides, at, (y + w->probe[i].dy) & 0xFF, w->probe[i].bit);
    }
    charge(test, 52);
    if (!(sides & 1)) {
        charge(test + 8, -2 + 90);
        sides = probe(sides, (x + w->under) & 0xFF, (y + 16) & 0xFF, 0);
        charge(test + 0x24, 36);
    }
    if (!narrow)
        charge(test + 0x28, 10);
    charge(special ? 0x011132 : 0x010F30, 68);
    return sides;
}

/* What a player does next, and which way they go. */

/* $100AE-$10228: the sprite faces the way it does. */
static void next(uint32_t a, uint32_t s, enum doing doing)
{
    charge((doing < FALL ? 0x010084u : 0x01013Au) + 14u * doing, 52);
    wr16(a + P_NEXT, (uint16_t)doing);
    wr16(a + P_NEXT_FLAGS, rd16(s + FLAGS));
}

/* $10086, $1009A, $1011E, $10132, and the end of $10176 and $101AC: turned left or
   right too. */
static void next_facing(uint32_t blk, uint32_t a, uint32_t s, enum doing doing, bool left)
{
    uint16_t flags = rd16(s + FLAGS);
    charge(blk, left ? 68 : 66);
    wr16(a + P_NEXT, (uint16_t)doing);
    wr16(a + P_NEXT_FLAGS, left ? flags & ~0x40 : flags | 0x40);
}

enum way { HALT, RIGHT, LEFT, DOWN, UP };

/* $10238-$10280: a pixel a tick, or none. */
static void go(uint32_t a, enum way way)
{
    charge(0x010238 + 0x12u * way, 64);
    wr32(a + P_DX, way == RIGHT ? 0x10000 : way == LEFT ? 0xFFFF0000 : 0);
    wr32(a + P_DY, way == DOWN ? 0x10000 : way == UP ? 0xFFFF0000 : 0);
}

/* $10292 */
static void go_falling(uint32_t a)
{
    charge(0x010292, 40);
    wr32(a + P_DY, 0x18000);
}

/* Bits of P_LADDERS: one at all, one to stay on, and one down or up from here. */
enum ladder { ANY = 31, MIDST = 15, GOES_DOWN = 14, GOES_UP = 13 };

/* $10004, $1000E, $10018, $10022, and blk, which tests what they return. */
static bool ladder(uint32_t a, enum ladder which, uint32_t blk)
{
    charge(which == ANY ? 0x010004 : 0x01000E + 10u * (MIDST - which), 40);
    charge(blk, 16);
    return rd32(a + P_LADDERS) >> which & 1;
}

/* $1002C: true while the rod has to be seen through, or if it has just let go,
   which turns the player round. */
static bool rod_busy(uint32_t a, uint32_t s)
{
    int16_t busy = (int16_t)rd16(a + P_BUSY);
    charge(0x01002C, 38);
    if (busy) {
        charge(0x010038, -2 + 10);
        if (busy < 0) {
            charge(0x010054, 66);
            wr16(a + P_BUSY, 0);
            wr16(a + P_ENDED, 0);
            wr16(a + P_FRAME, 0);
            next(a, s, STAND);
            charge(0x010064, 32);
            uint16_t flags = rd16(a + P_NEXT_FLAGS);
            charge(flags & 0x40 ? 0x010074 : 0x01006E, flags & 0x40 ? 12 : -2 + 20);
            charge(0x010078, 36);
            wr16(a + P_NEXT_FLAGS, flags ^ 0x40);
            return true;
        }
        charge(0x01003A, -2 + 26);
        if (rd16(a + P_ENDED) != 1) {
            charge(0x010042, -2 + 64);
            wr16(a + P_NEXT, rd16(a + P_DOING));
            wr16(a + P_NEXT_FLAGS, rd16(s + FLAGS));
            return true;
        }
    }
    charge(0x010082, 20);
    return false;
}

/* The ways to go, each from the block at blk. extra: falling through to it. */

static void go_ladder(uint32_t blk, unsigned extra, uint32_t a, uint32_t s, bool up)
{
    charge(blk, extra + 18);
    next(a, s, up ? CLIMB_UP : CLIMB_DOWN);
    charge(blk + 4, 18);
    go(a, up ? UP : DOWN);
    charge(blk + 8, 16);
}

/* Unless there's something in the way. */
static void go_side(uint32_t blk, uint32_t a, bool left)
{
    bool wall = rd16(a + P_SIDES) & (left ? 4 : 2);
    charge(blk, 26);
    charge(blk + (wall ? 14 : 8), wall ? 18 : -2 + 18);
    go(a, wall ? HALT : left ? LEFT : RIGHT);
    charge(blk + (wall ? 18 : 12), 16);
}

static void stand(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 34);
    wr16(a + P_WARPED, 0);
    bool busy = rod_busy(a, s);
    charge(blk + 8, 14);
    if (!busy) {
        charge(blk + 12, -2 + 18);
        next(a, s, STAND);
    }
    charge(blk + 16, 18);
    go(a, HALT);
    charge(blk + 20, 16);
}

static void walk(uint32_t blk, uint32_t a, uint32_t s, bool left)
{
    bool ended = rd16(a + P_ENDED);
    charge(blk, 34);
    wr16(a + P_WARPED, 0);
    bool busy = rod_busy(a, s);
    charge(blk + 8, 14);
    if (busy) {
        charge(blk + 0x0C, -2 + 18);
        if (!ended) {
            charge(blk + 0x12, -2 + 18);
            go(a, HALT);
            charge(blk + 0x16, 16);
            return;
        }
    }
    charge(blk + 0x18, 18);
    next_facing(left ? 0x01009A : 0x010086, a, s, left ? WALK_LEFT : WALK_RIGHT, left);
    go_side(blk + 0x1C, a, left);
}

/* Up with no ladder: through a warp door, if there's one here. */
static void go_door(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 18);
    bool busy = rod_busy(a, s);
    charge(blk + 4, 14);
    if (!busy) {
        charge(blk + 8, -2 + 18);
        next(a, s, STAND);
        charge(blk + 0x0C, 22);
        if (!rd16(a + P_WARPED)) {
            charge(blk + 0x12, -2 + 52);
            uint16_t y = rd16(s + Y);
            uint32_t to = warp_find((uint32_t)rd16(s + X) << 16 | y);
            charge(blk + 0x24, 14);
            if ((uint16_t)to != y) { /* so not to a door at the same height */
                charge(blk + 0x28, -2 + 62);
                wr16(a + P_WARPED, 1);
                wr16(s + Y, (uint16_t)to);
                wr16(s + X, (uint16_t)(to >> 16));
                next(a, s, APPEAR);
            }
        }
    }
    charge(blk + 0x3C, 18);
    go(a, HALT);
    charge(blk + 0x40, 16);
}

/* In each of the five places to be, by the ladders and the ground, a stick held two
   ways at once along an axis does nothing. */
static bool stuck(uint16_t stick)
{
    if ((stick & 3) != 3 && (stick & 12) != 12)
        return false;
    charge(0x010236, 16);
    return true;
}

/* $FAF4: on a ladder, off either end of it. */
static void on_ladder(uint32_t a, uint32_t s, uint16_t stick)
{
    charge(0x00FAF4, 64);
    wr16(a + P_WARPED, 0);
    if (stuck(stick))
        return;
    if (!stick) {
        charge(0x00FB46, 18);
        next(a, s, CLIMB_IDLE);
        charge(0x00FB4A, 18);
        go(a, HALT);
        charge(0x00FB4E, 16);
    } else if (stick & (IN_DOWN | IN_UP))
        go_ladder(stick & IN_UP ? 0x00FBBE : 0x00FBB4, 0, a, s, stick & IN_UP);
    else { /* off it. With a wall there, level with the row above if that's within 8
              pixels, and else not at all */
        bool left = stick & IN_LEFT;
        uint32_t blk = left ? 0x00FB82 : 0x00FB50;
        charge(blk, 18);
        next(a, s, left ? CLIMB_DOWN : CLIMB_UP);
        charge(blk + 4, 26);
        if (!(rd16(a + P_SIDES) & (left ? 4 : 2))) {
            charge(blk + 0x0C, -2 + 18);
            go(a, left ? LEFT : RIGHT);
            charge(blk + 0x10, 16);
            return;
        }
        uint16_t above = rd16(a + Y) & 15;
        charge(blk + 0x12, 38);
        if (above <= 8) {
            charge(blk + 0x20, -2 + 18);
            go(a, left ? LEFT : RIGHT);
            charge(blk + 0x24, 32);
            wr16(a + P_Y_PART, (uint16_t)-above);
        } else {
            charge(blk + 0x2C, 18);
            go(a, HALT);
            charge(blk + 0x30, 16);
        }
    }
}

/* $FBC8: on the ground, or at the top of a ladder. */
static void by_ladder(uint32_t a, uint32_t s, uint16_t stick)
{
    static const uint32_t Side[2][2] = {{0x00FCB4, 0x00FCD4}, {0x00FD4C, 0x00FD6C}};
    bool left = stick & IN_LEFT, up = stick & IN_UP;
    charge(0x00FBC8, 48);
    if (stuck(stick))
        return;
    if (!stick)
        stand(0x00FC16, a, s);
    else if (!(stick & (IN_DOWN | IN_UP)))
        walk(left ? 0x00FC5C : 0x00FC2C, a, s, left);
    else if (stick == IN_DOWN) {
        charge(0x00FC8C, 34);
        wr16(a + P_WARPED, 0);
        if (ladder(a, GOES_DOWN, 0x00FC94))
            go_ladder(0x00FC98, -2u, a, s, false);
        else {
            charge(0x00FCA2, 18);
            bool busy = rod_busy(a, s);
            charge(0x00FCA6, 14);
            if (!busy) {
                charge(0x00FCAA, -2 + 18);
                next(a, s, STAND);
            }
            charge(0x00FCAE, 18);
            go(a, HALT);
            charge(0x00FCB2, 16);
        }
    } else if (stick == IN_UP) {
        charge(0x00FCF4, 18);
        if (ladder(a, GOES_UP, 0x00FCF8)) {
            charge(0x00FCFC, -2 + 34);
            wr16(a + P_WARPED, 0);
            next(a, s, CLIMB_UP);
            charge(0x00FD04, 18);
            go(a, UP);
            charge(0x00FD08, 16);
        } else
            go_door(0x00FD0A, a, s);
    } else {
        uint32_t blk = Side[up][left];
        charge(blk, 34);
        wr16(a + P_WARPED, 0);
        if (ladder(a, up ? GOES_UP : GOES_DOWN, blk + 8))
            go_ladder(blk + 0x0C, -2u, a, s, up);
        else {
            charge(blk + 0x16, 18);
            next_facing(left ? 0x01009A : 0x010086, a, s, left ? WALK_LEFT : WALK_RIGHT, left);
            charge(blk + 0x1A, 18);
            go(a, left ? LEFT : RIGHT);
            charge(blk + 0x1E, 16);
        }
    }
}

/* $FD8C: at the foot of a ladder that hangs in the air. */
static void below_ladder(uint32_t a, uint32_t s, uint16_t stick)
{
    charge(0x00FD8C, 64);
    wr16(a + P_WARPED, 0);
    if (stuck(stick))
        return;
    if (!stick) {
        charge(0x00FDDE, 18);
        next(a, s, CLIMB_IDLE);
        charge(0x00FDE2, 18);
        go(a, HALT);
        charge(0x00FDE6, 16);
    } else if (stick & (IN_DOWN | IN_UP))
        go_ladder(stick & IN_UP ? 0x00FE22 : 0x00FE18, 0, a, s, stick & IN_UP);
    else {
        bool left = stick & IN_LEFT;
        uint32_t blk = left ? 0x00FE00 : 0x00FDE8;
        charge(blk, 18);
        next_facing(left ? 0x010132 : 0x01011E, a, s, CLIMB_IDLE, left);
        go_side(blk + 4, a, left);
    }
}

/* $FE2C: on the ground, with no ladder. */
static void on_ground(uint32_t a, uint32_t s, uint16_t stick)
{
    charge(0x00FE2C, 48);
    if (stuck(stick))
        return;
    if (stick & (IN_RIGHT | IN_LEFT))
        walk(stick & IN_LEFT ? 0x00FEC0 : 0x00FE90, a, s, stick & IN_LEFT);
    else if (stick == IN_UP)
        go_door(0x00FF06, a, s);
    else
        stand(stick ? 0x00FEF0 : 0x00FE7A, a, s);
}

/* $10146, $10176, $101AC: falling, with its sound at the start. */
static void next_falling(uint32_t blk, uint32_t a)
{
    charge(blk, 26);
    if (rd16(a + P_NEXT) != FALL) {
        bool p1 = is_p1(a);
        charge(blk + 8, -2 + 24);
        charge(blk + (p1 ? 0x10 : 0x1A), p1 ? -2 + 30 : 20);
        wr16(SOUND_REQUEST, p1 ? 0x338 : 0x339);
    }
}

/* $FF48: in the air. */
static void in_air(uint32_t a, uint32_t s, uint16_t stick)
{
    charge(0x00FF48, 64);
    wr16(a + P_WARPED, 0);
    if (stuck(stick))
        return;
    if (!(stick & (IN_RIGHT | IN_LEFT))) {
        uint32_t blk = !stick ? 0x00FF9A : stick == IN_DOWN ? 0x00FFE8 : 0x00FFF6;
        charge(blk, 18);
        next_falling(0x010146, a);
        charge(0x010168, 52);
        wr16(a + P_NEXT, FALL);
        wr16(a + P_NEXT_FLAGS, rd16(s + FLAGS));
        charge(blk + 4, 18);
        go(a, HALT);
        charge(blk + 8, 18);
        go_falling(a);
        charge(blk + 12, 16);
        return;
    }
    bool left = stick & IN_LEFT, wall = rd16(a + P_SIDES) & (left ? 4 : 2);
    uint32_t blk = left ? 0x00FFC8 : 0x00FFA8, turn = left ? 0x0101AC : 0x010176;
    charge(blk, 18);
    next_falling(turn, a);
    next_facing(turn + 0x22, a, s, FALL, left);
    charge(blk + 4, 26);
    blk += wall ? 0x16 : 0x0C;
    charge(blk, wall ? 18 : -2 + 18);
    go(a, wall ? HALT : left ? LEFT : RIGHT);
    charge(blk + 4, 18);
    go_falling(a);
    charge(blk + 8, 16);
}

/* $11180: the rod reaches out in front and takes the nearest enemy it touches there,
   unless the other rod has it. True if it touched any it could have. */
static bool rod_find(uint32_t a)
{
    bool any = false, p1 = is_p1(a), right = rd16(a + FLAGS) & 0x40;
    uint16_t left = rd16(ENEMIES_LEFT);
    charge(0x011180, 26);
    if (!left) {
        charge(0x011188, -2 + 20);
        return false;
    }
    charge(0x01118C, 120);
    wr32(a + P_CAUGHT, 0);
    uint32_t held = rd32(a + P_HELD);
    if (held) {
        charge(0x01119C, -2 + 64);
        wr32(held + E_CAUGHT, 0);
        wr32(a + P_HELD, 0);
        held = 0;
    }
    charge(0x0111A8, 64);
    uint32_t rod = rd32(a + P_ROD) - 0x10;
    for (uint32_t b = ENEMIES; left--; b += 0xA0) {
        charge(0x0111C0, 22);
        if (rd16(b + TILE)) {
            charge(0x0111C8, 2 + 36);
            wr16(rod + TYPE, 0x8021);
            if (!p1) {
                charge(0x0111D4, -2 + 12);
                wr16(rod + TYPE, 0x8041);
            }
            charge(0x0111D8, 58);
            wr32(rod + BOXES, 0x020866);
            if (right)
                charge(0x0111EC, -2 + 8);
            charge(0x0111F0, 128);
            uint16_t x = rd16(rod + X);
            wr16(rod + X, (uint16_t)(rd16(a + X) + (right ? 0x24 : -0x24)));
            wr16(rod + Y, rd16(a + Y));
            wr32(b + BOXES, 0x020820);
            sprites_collide(rod, b);
            charge(0x011214, 54);
            wr16(rod + X, x);
            bool take = rd16(rod + HIT);
            unsigned extra = 0;
            if (take) {
                charge(0x011224, -2 + 26);
                if (rd32(b + E_CAUGHT)) {
                    charge(0x01122A, -2 + 30);
                    take = rd16(b + E_CAUGHT) == rd16(rod + TYPE);
                    extra = 2;
                }
            }
            if (take) {
                charge(0x011234, extra + 66);
                wr16(a + P_CAUGHT, rd16(rod + HIT));
                wr16(a + P_CAUGHT + 2, rd16(b + HIT));
                extra = 0;
                if (held) {
                    int16_t was = (int16_t)rd16(held + X), now = (int16_t)rd16(b + X);
                    charge(0x011246, -2 + 28);
                    charge(0x01124C, -2 + 66);
                    charge(right ? 0x011266 : 0x011260, right ? 14 : -2 + 14);
                    take = right ? now < was : now > was;
                    if (take) {
                        charge(0x01126C, 24);
                        wr32(held + E_CAUGHT, 0);
                    } else
                        charge(right ? 0x01126A : 0x011264, -2 + 10);
                }
                if (take) {
                    charge(0x011270, 88);
                    held = b;
                    wr32(a + P_HELD, b);
                    wr16(b + E_CAUGHT + 2, rd16(rod + HIT));
                    wr16(b + E_CAUGHT, rd16(b + HIT));
                    wr16(b + E_THROWN, 0);
                    wr16(b + E_THROWN_FOR, 0);
                }
                charge(0x011288, 8);
                any = true;
            }
        }
        charge(0x01128C, 26);
    }
    charge(0x011296, 4 + 84);
    return any;
}

/* $F8CA, and $F9EC where a ladder goes down from here: the two buttons, which
   take the player's tick if they do anything. The rod goes out, or swings if it's out
   with an enemy on it; only $F8CA has the other button, for a ladder down, or
   up. */
static bool use_buttons(uint32_t a, uint32_t s, uint16_t input, bool top)
{
    uint32_t d = top ? 0x122 : 0;
    uint16_t last = rd16(a + P_INPUT);
    bool p1 = is_p1(a), rod = false;
    charge(0x00F8CA + d, 34);
    if (input & IN_ROD) {
        charge(0x00F8D8 + d, 2 + 18);
        rod = !(last & IN_ROD);
    }
    unsigned extra = 0;
    if (rod) {
        charge(0x00F8E0 + d, 2 + 22);
        if (rd16(a + P_BUSY)) {
            charge(0x00F8E6 + d, -2 + 22);
            rod = rd16(a + P_ENDED);
            extra = 2;
        }
    }
    if (rod) {
        uint16_t doing = rd16(a + P_DOING);
        charge(0x00F8EE + d, extra + 24);
        if (p1) {
            charge(0x00F8F6 + d, -2 + 20);
            wr16(0x0F605C, 0);
        }
        charge(0x00F8FC + d, 24);
        if (!p1) {
            charge(0x00F904 + d, -2 + 20);
            wr16(0x0F605E, 0);
        }
        charge(0x00F90A + d, 34);
        if (doing != SWING_BACK)
            charge(0x00F916 + d, -2 + 26);
        if (doing != SWING_BACK && doing != SWING)
            charge(0x00F91E + d, -2 + 26);
        if (doing == SWING_BACK || doing == ROD_CATCH) {
            charge(0x00F926 + d, (doing == ROD_CATCH ? -2 : 0) + 18);
            next(a, s, SWING);
            charge(0x00F92A + d, 10);
        } else if (doing == SWING) {
            charge(0x00F92C + d, 18);
            next(a, s, SWING_BACK);
            charge(0x00F930 + d, 10);
        } else {
            charge(0x00F932 + d, 18);
            bool caught = rod_find(a);
            charge(0x00F936 + d, 14);
            charge((caught ? 0x00F95A : 0x00F93A) + d, (caught ? 0 : -2) + 18);
            next(a, s, caught ? ROD_CATCH : ROD_OUT);
            if (caught && top)
                charge(0x00FA80, 10);
            else {
                uint32_t blk = (caught ? 0x00F95E : 0x00F93E) + d;
                charge(blk, 24);
                charge(blk + (p1 ? 8 : 0x12), (p1 ? -2 : 0) + 30);
                wr16(SOUND_REQUEST, (uint16_t)((caught ? 0x334 : 0x33A) + !p1));
            }
        }
        charge(top ? 0x00FA86 : 0x00F97E, 18);
        go(a, HALT);
        if (top) {
            charge(0x00FA8A, 8);
            charge(0x00FA8E, 28);
        } else
            charge(0x00F982, 36);
        wr16(a + P_INPUT, input);
        return true;
    }
    charge(top ? 0x00FA82 : 0x00F97A, 14);
    if (top) {
        charge(0x00FA8E, 28);
        wr16(a + P_INPUT, input);
        return false;
    }
    bool place = false, floor = false;
    charge(0x00F98C, 34);
    if (input & IN_LADDER) {
        charge(0x00F998, -2 + 18);
        place = !(last & IN_LADDER);
        if (place) {
            charge(0x00F99E, -2 + 22);
            place = !rd16(a + P_ON_RISER);
        }
    }
    if (place) {
        bool down = input & IN_DOWN;
        charge(0x00F9A4, -2 + 20);
        if (down) {
            charge(0x00F9BA, 30);
            floor = (int16_t)rd16(s + Y) >= 0xD0;
        }
        if (floor) {
            charge(0x00F9E0, 16);
            wr16(a + P_PLACING, 0);
            place = false;
        } else {
            charge(down ? 0x00F9C4 : 0x00F9AA, -2 + 18);
            place = !ladder(a, down ? GOES_DOWN : GOES_UP, down ? 0x00F9C8 : 0x00F9AE);
        }
        if (place) {
            charge(down ? 0x00F9CC : 0x00F9B2, down ? -2 + 16 : -2 + 26);
            wr16(a + P_PLACING, down ? 2 : 1);
            charge(0x00F9D2, 18);
            next(a, s, PLACE_LADDER);
            charge(0x00F9D6, 18);
            go(a, HALT);
            charge(0x00F9DA, 18);
        }
    }
    if (!place)
        charge(0x00F9E4, 4);
    charge(0x00F9E6, 28);
    wr16(a + P_INPUT, input);
    return place;
}

/* What takes the player's tick before the stick and the buttons do. */

/* $1688C: none of the enemies' shots, nor their own other parts. */
void shots_clear(void)
{
    static const struct {
        uint32_t blk, sprites, n;
    } Clear[2] = {{0x01689A, SHOT_SPRITES, 5}, {0x0168E0, PART_SPRITES, 20}};
    charge(0x01688C, 52);
    for (int k = 0; k < 2; k++) {
        for (uint32_t s = Clear[k].sprites; s < Clear[k].sprites + 16 * Clear[k].n; s += 16) {
            charge(Clear[k].blk, 134);
            wr32(s, 0);
            wr32(s + 4, 0);
            wr16(s + FLAGS, 0);
            wr16(s + X, 0x180);
            wr16(s + Y, 0x180);
            wr16(s + TILE, 0);
        }
        if (k)
            break;
        charge(0x0168BE, 4 + 20);
        for (uint32_t i = 0; i < 5; i++) {
            charge(0x0168C8, 8);
            for (uint32_t w = 0; w < 34; w += 2) {
                charge(0x0168CC, 22);
                wr16(0x0F48C2 + 34 * i + w, 0);
            }
            charge(0x0168D2, 4 + 10);
        }
        charge(0x0168D6, 4 + 20);
    }
    charge(0x016904, 4 + 52);
}

/* $F716: once the round's enemies are gone, 120 ticks and then the dance. */
static bool round_cleared(uint32_t a, uint32_t s)
{
    uint16_t count = rd16(ENEMY_COUNT), left = rd16(a + P_CLEARED);
    bool wait = true, over = false;
    charge(0x00F716, 26);
    if (count) {
        charge(0x00F71E, -2 + 26);
        wait = count == rd16(0x0F48AE);
        if (wait) {
            charge(0x00F728, 2 + 20);
            shots_clear();
        }
    }
    if (wait) {
        charge(0x00F72E, 26);
        if (rd16(SPECIAL_ROUND)) { /* it's over when its own clock says so */
            charge(0x00F736, -2 + 26);
            over = rd16(0x0F3052);
            if (!over) {
                charge(0x00F73E, -2 + 26);
                if (!(left & 0x8000)) {
                    charge(0x00F746, -2 + 26);
                    wr16(a + P_CLEARED, 0x8078);
                }
            }
        } else {
            charge(0x00F74E, 22);
            if (!left) {
                charge(0x00F754, -2 + 26);
                charge(0x00F75C, -2 + 26);
                wr16(a + P_CLEARED, 0x8078);
            } else {
                charge(0x00F764, 18);
                over = !(left & 0xFFF);
                if (!over) {
                    charge(0x00F778, 16);
                    wr16(a + P_CLEARED, left - 1);
                }
            }
        }
    }
    if (over) {
        charge(0x00F76A, (rd16(SPECIAL_ROUND) ? 0 : -2) + 18);
        next(a, s, CLEARED);
        charge(0x00F76E, 18);
        go(a, HALT);
        charge(0x00F772, 18);
    } else
        charge(0x00F77C, 4);
    charge(0x00F77E, 16);
    return over;
}

/* $F780: just come in, until the animation has come round. */
static bool appearing(uint32_t a, uint32_t s)
{
    bool on = rd16(a + P_DOING) == APPEAR;
    charge(0x00F780, 26);
    if (on) {
        charge(0x00F788, -2 + 22);
        on = !rd16(a + P_ENDED);
    }
    if (on) {
        charge(0x00F78E, -2 + 18);
        next(a, s, APPEAR);
        charge(0x00F792, 18);
        go(a, HALT);
        charge(0x00F796, 18);
    } else
        charge(0x00F79C, 4);
    charge(0x00F79E, 16);
    return on;
}

/* $102F6, $1029C: out of the screen in a curve, to player 1's or to player 2's side. */
static void go_out(uint32_t a, uint32_t s, bool p1)
{
    uint32_t d = p1 ? 0x5A : 0;
    unsigned angle = rd16(a + P_ANGLE) & 0xFF, i = angle - 0x40;
    charge(0x01029C + d, 122);
    if (angle < 0x40) {
        charge(0x0102C4 + d, -2 + 4);
        i = 0x40 - angle;
    }
    charge(0x0102C6 + d, 18);
    if (angle >= 0xC0) {
        charge(0x0102CC + d, -2 + 16);
        i = 0x100 - i;
    }
    charge(0x0102D4 + d, p1 ? 152 : 150);
    wr32(a + P_DX, p1 ? 0xFFFE0000 : 0x20000);
    wr32(a + P_DY, rd32(0x002F10 + 4 * i)); /* as bobbers_step has it */
    wr16(a + P_ANGLE, (uint16_t)(rd16(a + P_ANGLE) + 8));
    wr16(a + P_NEXT_FLAGS, p1 ? rd16(s + FLAGS) & ~0x40 : rd16(s + FLAGS) | 0x40);
}

/* The last of a player's lives is gone: their score, for the bookkeeping. */
static void game_over(uint32_t a)
{
    bool p1 = is_p1(a);
    charge(0x00F842, 2 + 24);
    charge(p1 ? 0x00F84A : 0x00F874, (p1 ? -2 : 0) + 44);
    bookkeeping_call(p1 ? 13 : 16);
    charge(p1 ? 0x00F858 : 0x00F882, p1 ? 102 : 92);
    wr32(0x0F22C2, rd32(p1 ? P1_SCORE : P2_SCORE));
    wr32(0x0F22C6, rd32(p1 ? 0x0F22CE : 0x0F22D2)); /* bookkeeping_tick's */
    charge(0x00F89A, 26);
    int16_t round = (int16_t)rd16(ROUND);
    if (round < 0) {
        charge(0x00F8A2, -2 + 12);
        round = (int16_t)(50 - round);
    }
    charge(0x00F8A8, 60);
    wr16(0x0F22CA, (uint16_t)round);
    bookkeeping_call(4);
    charge(0x00F8BC, 20);
}

/* $F7A0: hurt, then out of the screen, then in again if there's a life left. */
static bool hurt(uint32_t a, uint32_t s)
{
    uint16_t doing = rd16(a + P_DOING);
    bool out = doing == OUT;
    unsigned extra = 0;
    charge(0x00F7A0, 26);
    if (doing != HURT) {
        charge(0x00F7A8, -2 + 26);
        if (!out) {
            charge(0x00F7B0, -2 + 22);
            if (!rd16(a + P_HURT)) {
                charge(0x00F7B6, -2 + 22);
                if (!rd16(a + P_HURT_TOO)) {
                    charge(0x00F8C6, 4);
                    charge(0x00F8C8, 16);
                    return false;
                }
                extra = 2;
            }
        }
    }
    if (!out) {
        charge(0x00F7BE, extra + 46);
        wr32(a + P_HURT, 0);
        out = rd16(a + P_ENDED);
        if (!out) {
            charge(0x00F7C8, -2 + 42);
            wr16(s + TYPE, rd16(s + TYPE) & 0xFFF);
            next(a, s, HURT);
            charge(0x00F7D4, 18);
            go(a, DOWN);
            charge(0x00F7D8, 10);
        }
    }
    if (out) {
        bool p1 = looks_p1(a), gone;
        int16_t x = (int16_t)rd16(a + X);
        charge(0x00F7DC, 18);
        next(a, s, OUT);
        charge(0x00F7E0, 34);
        charge(p1 ? 0x00F7EC : 0x00F808, (p1 ? -2 : 0) + 18);
        go_out(a, s, p1);
        charge(p1 ? 0x00F7F0 : 0x00F80C, 26);
        gone = p1 ? x <= -16 : x >= 0x100;
        if (gone && !p1) {
            charge(0x00F816, 2 + 26);
            gone = x <= 0x110;
        }
        if (gone) {
            charge(p1 ? 0x00F7FA : 0x00F820, 2 + (p1 ? 50 : 40));
            wr16(p1 ? 0x0F60A4 : 0x0F60A6, 0);
            wr16(p1 ? 0x0F60A8 : 0x0F60AA, 0);
            charge(0x00F82C, 42);
            wr16(a + P_IN, 0);
            if (rd16(a + P_LIVES) != 0xFFFF) {
                uint16_t lives = (uint16_t)(rd16(a + P_LIVES) - 1);
                charge(0x00F83A, 2 + 26);
                wr16(a + P_LIVES, lives);
                if (!lives)
                    game_over(a);
            }
        }
    }
    charge(0x00F8C0, 18);
    charge(0x00F8C8, 16);
    return true;
}

/* $F698: the tick's step, kept on the screen but for one on the way out. */
static void move(uint32_t a, uint32_t s)
{
    static const struct {
        uint32_t axis, part, by;
        uint16_t least, most;
        uint32_t blk, end;
        unsigned c;
    } Axis[2] = {{X, P_X_PART, P_DX, 0x0F, 0xF0, 0x00F6B0, 0x00F6C8, 118},
                 {Y, P_Y_PART, P_DY, 0x30, 0xD0, 0x00F6E8, 0x00F700, 84}};
    charge(0x00F698, 90);
    for (int k = 0; k < 2; k++) {
        uint32_t part = a + Axis[k].part, blk = Axis[k].blk;
        wr32(part, rd32(part) + rd32(a + Axis[k].by));
        uint16_t at = (uint16_t)(rd16(part) + rd16(s + Axis[k].axis));
        if (rd16(a + P_DOING) != OUT) {
            /* the original has the two ends in the other order for y */
            bool over = (at & 0xFF) > Axis[k].most, under = (at & 0xFF) < Axis[k].least;
            charge(blk, -2 + 26);
            if (k ? under : over)
                charge(blk + 0x0A, -2 + 8);
            charge(blk + 0x0E, 18);
            if (k ? over : under)
                charge(blk + 0x14, -2 + 8);
            at = over ? Axis[k].most : under ? Axis[k].least : at & 0xFF;
        }
        charge(Axis[k].end, Axis[k].c);
        wr16(s + Axis[k].axis, at);
        wr16(part, 0);
    }
    wr16(a + P_DOING, rd16(a + P_NEXT));
    wr16(s + FLAGS, rd16(a + P_NEXT_FLAGS));
}

/* The buttons, and if they do nothing the stick, from the block at blk. */
static void steer(uint32_t blk, unsigned extra, uint32_t a, uint32_t s, uint16_t input, bool top,
                  void (*by_stick)(uint32_t, uint32_t, uint16_t))
{
    charge(blk, extra + 18);
    bool done = use_buttons(a, s, input, top);
    charge(blk + 4, 14);
    if (!done) {
        charge(blk + 0x0A, 2 + 18);
        by_stick(a, s, input & 15);
        charge(blk + 0x0E, 10);
    }
}

/* $F5EC on: the first of these that has something to do. extra: falling through
   to it. */
static void act(unsigned extra, uint32_t a, uint32_t s, uint16_t input)
{
    static const struct {
        uint32_t blk;
        bool (*fn)(uint32_t, uint32_t);
    } First[3] = {{0x00F5EC, round_cleared}, {0x00F5F6, appearing}, {0x00F600, hurt}};
    for (int i = 0; i < 3; i++) {
        charge(First[i].blk, extra + 18);
        bool done = First[i].fn(a, s);
        charge(First[i].blk + 4, 14);
        if (done)
            return;
        extra = 2;
    }
    charge(0x00F60A, 2 + 18);
    bool ground = rd16(a + P_SIDES) & 1;
    if (!ladder(a, ANY, 0x00F60E)) {
        charge(0x00F678, 26);
        if (ground)
            steer(0x00F680, -2u, a, s, input, false, on_ground);
        else {
            charge(0x00F690, 18);
            in_air(a, s, input & 15);
        }
        return;
    }
    charge(0x00F612, -2 + 18);
    if (ladder(a, MIDST, 0x00F616)) {
        charge(0x00F61A, -2 + 18);
        on_ladder(a, s, input & 15);
        charge(0x00F61E, 10);
        return;
    }
    charge(0x00F622, 26);
    if (ground) {
        steer(0x00F62A, -2u, a, s, input, false, by_ladder);
        return;
    }
    charge(0x00F63C, 18);
    if (!ladder(a, GOES_DOWN, 0x00F640)) {
        steer(0x00F666, 0, a, s, input, false, below_ladder);
        return;
    }
    charge(0x00F644, -2 + 18);
    if (ladder(a, GOES_UP, 0x00F648)) {
        charge(0x00F64C, -2 + 18);
        on_ladder(a, s, input & 15);
        charge(0x00F650, 10);
    } else
        steer(0x00F654, 0, a, s, input, true, by_ladder);
}

/* $F554: what's around a player, the flower they pick, and what they do. */
static void player_act(uint32_t a, uint32_t s, uint16_t input)
{
    static const enum doing Level[4] = {FALL, STAND, WALK_RIGHT, WALK_LEFT};
    charge(0x00F554, 26);
    uint32_t found = ground_find(s, true);
    uint16_t sides = (uint16_t)found;
    charge(0x00F55C, 22);
    if (rd16(a + P_ON_RISER)) {
        charge(0x00F570, 18);
        sides = 1;
    } else {
        charge(0x00F562, -2 + 22);
        if (rd16(a + P_ON_DRIFTER))
            charge(0x00F576, 10);
        else {
            charge(0x00F568, -2 + 22);
            if (rd16(a + P_ON_BOBBER))
                charge(0x00F578, 10);
            else {
                bool level = false;
                charge(0x00F56E, -2 + 10);
                for (uint32_t i = 0; i < 4 && !level; i++) {
                    charge(0x00F57A + 8 * i, (i ? -2 : 0) + 26);
                    level = rd16(a + P_DOING) == Level[i];
                }
                if (level) { /* onto the ground's own height */
                    charge(0x00F59A, (rd16(a + P_DOING) == WALK_LEFT ? -2 : 0) + 20);
                    if (sides & 1) {
                        charge(0x00F5A0, -2 + 20);
                        wr16(s + Y, rd16(s + Y) & 0xFFF0);
                    }
                }
            }
        }
    }
    charge(0x00F5A6, 30);
    wr16(a + P_SIDES, sides);
    unsigned extra = 0;
    if (found >> 16) {
        uint16_t who = 1;
        charge(0x00F5B0, -2 + 42);
        if (!looks_p1(a)) {
            charge(0x00F5C0, -2 + 8);
            who = 2;
        }
        charge(0x00F5C4, 16);
        extra = -2u;
        for (uint32_t i = 0; i < 16; i++) {
            charge(0x00F5CC, 44);
            if (rd32(FLOWERS + 4 * i) == rd32(GROUND_FLOWER)) {
                charge(0x00F5D6, -2 + 40);
                wr16(FLOWERS_PICKED + 2 * i, who);
                extra = 0;
                break;
            }
            charge(0x00F5E4, 22);
        }
    }
    act(extra, a, s, input);
    charge(0x00F694, 18);
    move(a, s);
    charge(0x00F696, 16);
}

/* The animations: the tables at $1049A and $1052A have one for each doing, and which
   of these places the rod with it. */

/* $1080C, $1081C: no rod. */
static void rod_hide(uint32_t p)
{
    charge(p ? 0x01081C : 0x01080C, p ? 52 : 62);
    for (uint32_t i = 4; i--;) {
        charge(0x01082A, 186);
        for (uint32_t w = 0; w < 16; w += 2)
            wr16(ROD_SPRITES + 0x40 * p + 0x10 * i + w, rd16(0x0105CA + w));
    }
    charge(0x010864, 4 + 52);
}

/* A muls's cycles on top of tools/charges': 2 for each change of bit in its
   source. */
static unsigned muls_cycles(uint16_t source)
{
    unsigned n = 0;
    for (uint32_t v = (source ^ (uint32_t)source << 1) & 0xFFFF; v; v &= v - 1)
        n += 2;
    return n;
}

/* A sprite of the rod's. Off the screen if there's none in this frame. */
static void rod_sprite(uint32_t to, uint16_t flags, uint16_t tile, uint16_t x, uint16_t y)
{
    wr16(to + FLAGS, flags);
    wr16(to + TILE, tile);
    wr16(to + X, x);
    wr16(to + Y, y);
}

/* $1086A, $10876: put out in front, up to three sprites long. The table has flags, a
   frame's bytes and sprites, then their tiles. */
static void rod_out(uint32_t p, uint32_t a, uint32_t s)
{
    uint16_t frame = rd16(a + P_FRAME), flags = rd16(0x0109E8) | (rd16(s + FLAGS) & 0xC0);
    uint16_t x = rd16(s + X), y = rd16(s + Y), step = 0x10;
    uint32_t tiles = 0x0109EE + (uint32_t)((int16_t)frame * 6), to = ROD_SPRITES + 0x40 * p;
    charge(p ? 0x010876 : 0x01086A, p ? 92 : 102);
    charge(0x010880, 158 + muls_cycles(frame));
    if (flags & 0x40)
        charge(0x0108B6, 8);
    else {
        charge(0x0108AC, -2 + 26);
        x -= 0x10;
        step = 0xFFF0;
    }
    for (uint32_t i = 0; i < 3; i++) {
        uint16_t tile = rd16(tiles + 2 * i);
        charge(0x0108BA, 48);
        x = (uint16_t)(x + step);
        if (!tile) {
            charge(0x0108C8, -2 + 16);
            x = y = 0x180;
        }
        charge(0x0108D0, 54);
        rod_sprite(to + 0x10 * i, flags, tile, x, y);
    }
    charge(0x0108E4, 4 + 100);
}

/* $108EA, $108F6: with an enemy on it; $1096E, $1097A: swung with one. Its last two
   sprites, each from a table for left and one for right: flags, a frame's bytes and
   sprites, then x, y and tile. */
static void rod_held(uint32_t p, uint32_t a, uint32_t s, bool swung)
{
    static const uint32_t Table[2][2] = {{0x010A1E, 0x010A6C}, {0x010ABA, 0x010B44}};
    uint16_t frame = rd16(a + P_FRAME), flags = rd16(s + FLAGS);
    bool right = flags & 0x40;
    uint32_t d = swung ? 0x84 : 0, table = Table[swung][right];
    uint32_t to = ROD_SPRITES + 0x40 * p + 0x20;
    charge((p ? 0x0108F6 : 0x0108EA) + d, (p ? 92 : 102) + (swung ? 8 : 0));
    charge(0x010900 + d, 32);
    charge((right ? 0x010912 : 0x01090A) + d, right ? 12 : -2 + 22);
    charge(0x010918 + d, 102 + muls_cycles(frame));
    flags = rd16(table) | (flags & 0xC0);
    uint32_t from = table + 6 + (uint32_t)((int16_t)frame * 12);
    for (uint32_t i = 0; i < 2; i++, from += 6) {
        uint16_t x = (uint16_t)(rd16(from) + rd16(s + X));
        uint16_t y = (uint16_t)(rd16(from + 2) + rd16(s + Y)), tile = rd16(from + 4);
        charge(0x010930 + d, swung ? 140 : 96);
        if (!swung) {
            if (!tile) {
                charge(0x01094C, -2 + 16);
                x = y = 0x180;
            }
            charge(0x010954, 54);
        }
        rod_sprite(to + 0x10 * i, flags, tile, x, y);
    }
    charge(swung ? 0x0109E2 : 0x010968, 4 + (swung ? 108 : 100));
}

/* $1038E: a tick of an animation: P_BUSY, its speed, its colours, then its frames'
   tiles, turned round if they have $F000. 0 is back to the first, -1 back to it and
   P_ENDED, -2 on to the frame the next word gives, and -3 nothing but the last part's start. d0
   is what the original has in D0. */
static void animation_step(uint32_t p, uint32_t a, uint32_t s, uint32_t anim, unsigned d0)
{
    enum doing doing = (enum doing)rd16(a + P_DOING);
    charge(0x01038E, 146);
    wr16(a + P_BUSY, rd16(anim));
    wr32(a + P_CLOCK, rd32(a + P_CLOCK) + rd32(anim + 2));
    uint32_t frames = anim + 8;
    if (rd16(a + P_CLOCK)) {
        charge(0x0103A6, 2 + 26);
        if (doing == ROD_CATCH) {
            bool p1 = is_p1(a);
            charge(0x0103AE, -2 + 24);
            charge(p1 ? 0x0103B6 : 0x0103C0, p1 ? -2 + 30 : 20);
            wr16(SOUND_REQUEST, p1 ? 0x334 : 0x335);
        }
        for (;;) {
            uint16_t frame = rd16(a + P_FRAME);
            charge(0x0103C8, 60);
            wr16(a + P_CLOCK, 0);
            d0 = rd16(frames + 2 * frame);
            if (!d0) {
                charge(0x0103D8, -2 + 50);
                wr16(a + P_FRAME, 0);
                wr16(a + P_ENDED, 0);
                d0 = rd16(frames);
                break;
            }
            charge(0x0103E6, 18);
            if (d0 == 0xFFFD) {
                charge(0x0103EC, -2 + 42);
                wr16(a + P_ENDED, 2);
                wr16(a + P_FRAME, frame + 1);
                continue;
            }
            charge(0x0103F8, 18);
            if (d0 == 0xFFFE) {
                charge(0x0103FE, -2 + 98);
                frame = rd16(frames + 2 * frame + 2);
                wr16(a + P_FRAME, frame);
                wr16(a + P_ENDED, 2);
                d0 = rd16(frames + 2 * frame);
                break;
            }
            charge(0x01041A, 18);
            if (d0 == 0xFFFF) {
                charge(0x010420, -2 + 42);
                wr16(a + P_FRAME, 0);
                wr16(a + P_ENDED, 1);
            }
            break;
        }
        if (d0 != 0xFFFF) {
            uint16_t flags = (rd16(s + FLAGS) & 0xFFF0) | rd16(anim + 6);
            bool turned = d0 & 0xF000;
            charge(0x01042C, 78);
            d0 &= 0xFFF;
            wr16(s + TILE, (uint16_t)d0);
            wr16(a + P_TILE, (uint16_t)d0);
            if (turned) {
                charge(0x01044A, -2 + 10);
                flags ^= 0x40;
            }
            charge(0x01044E, 28);
            wr16(s + FLAGS, flags);
            if (doing == ROD_OUT)
                rod_out(p, a, s);
            else if (doing == ROD_CATCH || doing == SWING || doing == SWING_BACK)
                rod_held(p, a, s, doing != ROD_CATCH);
            else
                rod_hide(doing == IDLE ? 0 : p); /* player 2's table has player 1's there */
            charge(0x010454, 16);
            wr16(a + P_FRAME, (uint16_t)(rd16(a + P_FRAME) + 1));
        }
    }
    charge(0x010458, 22);
    int16_t left = (int16_t)rd16(a + P_IMMUNE);
    if (left) { /* blinking, slower and slower */
        charge(0x010460, 2 + 18);
        if (left <= 60) {
            charge(0x010466, -2 + 18);
            d0 = 2;
        } else {
            charge(0x01046C, 18);
            if (left <= 120) {
                charge(0x010472, -2 + 18);
                d0 = 1;
            } else {
                charge(0x010478, 18);
                if (left <= 180) {
                    charge(0x01047E, -2 + 8);
                    d0 = 0;
                }
            }
        }
        bool off = (uint32_t)left >> (d0 & 31) & 1;
        charge(0x010482, 16);
        charge(off ? 0x010486 : 0x01048E, off ? -2 + 26 : 20);
        wr16(s + TILE, off ? 0x2D7 : rd16(a + P_TILE));
    }
    charge(0x010494, 84);
}

/* $10350: a player's animation, from its start if they do something else now. */
static void player_animate(uint32_t p, uint32_t a, uint32_t s)
{
    uint16_t doing = rd16(a + P_DOING);
    charge(0x010350, 66);
    if (doing != rd16(a + P_WAS_DOING)) {
        charge(0x01035E, -2 + 100);
        wr32(a + P_CLOCK, rd32(a + P_CLOCK) + 0x10000);
        wr16(a + P_FRAME, 0);
        wr16(a + P_BUSY, 0);
        wr16(a + P_ENDED, 0);
        wr16(a + P_WAS_DOING, doing);
    }
    charge(0x010378, 82);
    animation_step(p, a, s, rd32((p ? 0x01052A : 0x01049A) + 8u * doing), 8u * doing);
    charge(0x010388, 52);
}

/* $10BCE: the ladder a player puts up or down, three tiles that take shape where they
   stand. */
static void player_ladder(uint32_t a, uint32_t s)
{
    uint16_t placing = rd16(a + P_PLACING), frame = rd16(a + P_PLACED);
    bool p1 = looks_p1(a), done = false;
    uint32_t to = p1 ? PLACED_SPRITES : PLACED_SPRITES + 0x30;
    charge(0x010BCE, 86);
    if (!frame) {
        charge(0x010BDA, 2 + 22);
        if (!placing) {
            charge(0x010CDC, 16);
            charge(0x010CE0, 84);
            return;
        }
        uint16_t y = rd16(s + Y);
        charge(0x010BE2, 2 + 34);
        charge(p1 ? 0x010BEE : 0x010BFE, p1 ? -2 + 42 : 32);
        wr16(SOUND_REQUEST, p1 ? 0x332 : 0x333);
        charge(0x010C0C, 66);
        if (placing != 1) {
            charge(0x010C24, -2 + 26);
            y = (uint16_t)((y & 0xFF0) + 0x30);
        } else {
            charge(0x010C2E, 22);
            if (y & 15) {
                charge(0x010C36, -2 + 16);
                y = (uint16_t)((y & 0xFF0) + 0x10);
            }
        }
        charge(0x010C3E, 28);
        y &= 0xFF;
        wr16(to + TYPE, 0x8051);
        for (uint32_t i = 0; i < 3; i++, y -= 0x10) {
            charge(0x010C4A, 74);
            wr16(to + 16 * i + X, rd16(s + X) & 0xF0);
            wr16(to + 16 * i + Y, y);
            wr16(to + 16 * i + TILE, 0);
        }
        charge(0x010C66, 4 + 16);
        wr16(a + P_PLACE_CLOCK, 1);
    }
    charge(0x010C6C, 54);
    wr32(a + P_PLACE_CLOCK, rd32(a + P_PLACE_CLOCK) + 0x8000);
    if (rd16(a + P_PLACE_CLOCK)) { /* every other tick */
        charge(0x010C7A, -2 + 70);
        wr16(a + P_PLACE_CLOCK, 0);
        if (!p1)
            charge(0x010C94, -2 + 20);
        charge(0x010C9E, 96);
        uint32_t row = rd32((p1 ? 0x010CE6 : 0x010D66) + 4u * placing) + 8u * frame;
        uint16_t flags = rd16(row);
        done = flags & 0x8000;
        if (!done) {
            charge(0x010CB6, -2 + 16);
            for (uint32_t i = 0; i < 3; i++) {
                charge(0x010CBC, 54);
                wr16(to + 16 * i + FLAGS, flags);
                wr16(to + 16 * i + TILE, rd16(row + 2 + 2 * i));
            }
            charge(0x010CCE, 4 + 26);
            wr16(a + P_PLACED, frame + 1);
        }
    }
    if (done) {
        charge(0x010CD4, 40);
        wr32(a + P_PLACE_CLOCK, 0);
        wr16(a + P_PLACED, 0);
        charge(0x010CDC, 16);
        wr16(a + P_PLACING, 0);
    }
    charge(0x010CE0, 84);
}

/* Start, with credits: in, for one of them. */
static void join(uint32_t p)
{
    uint32_t blk = p ? 0x00E744 : 0x00E6E8;
    uint16_t credits = rd16(CREDITS);
    charge(0x00E6D8, 2 + 32);
    if (p)
        player2_init();
    else
        player1_init();
    charge(0x00E6DE, 34);
    charge(blk, (p ? 0 : -2) + 112);
    wr32(P1_SCORE + 4 * p, 0);
    wr16(0x0F60A4 + 2 * p, 0);
    wr16(0x0F60A8 + 2 * p, 0);
    bookkeeping_call(1);
    charge(blk + 0x20, 64);
    bookkeeping_call(p ? 14 : 11);
    charge(blk + 0x32, 64);
    bookkeeping_call(p ? 15 : 12);
    charge(blk + 0x44, 64);
    bookkeeping_call(3);
    charge(blk + 0x56, p ? 20 : 30);
    charge(0x00E79E, 46);
    /* sbcd, on the low byte alone */
    wr16(CREDITS, (credits & 0xFF00) | ((credits - (credits & 15 ? 1 : 7)) & 0xFF));
}

/* $E60C, once a tick: both players. */
void players_step(void)
{
    charge(0x00E60C, 124);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p), s = PLAYER_SPRITES + 16 * p;
        charge(0x00E612, 118);
        uint16_t input = rd16(rd32(rd32(0x00E7C0 + 4 * p) + 8));
        if (rd16(a + P_LIVES)) {
            charge(0x00E634, 2 + 22);
            if (rd16(a + TILE)) {
                charge(0x00E63A, -2 + 22);
                if (!rd16(a + P_IN)) {
                    charge(0x00E640, -2 + 32);
                    if (p)
                        player2_init();
                    else
                        player1_init();
                }
                charge(0x00E646, 32);
                player_text(p, a);
                charge(0x00E64C, 18);
                player_act(a, s, input);
                charge(0x00E650, 18);
                player_animate(p, a, s);
                charge(0x00E654, 18);
                player_ladder(a, s);
            }
            charge(0x00E658, 130);
            for (uint32_t i = 0; i < 16; i += 4)
                wr32(a + i, rd32(s + i));
            if (rd16(a + P_DOING) == CLEARED) {
                charge(0x00E676, 2 + 22);
                if (rd16(a + P_ENDED)) { /* the round is over for them */
                    charge(0x00E67E, 2 + 42);
                    if (!looks_p1(a))
                        charge(0x00E68E, -2 + 8);
                    charge(0x00E692, 30);
                    wr16(PLAYERS_DONE, rd16(PLAYERS_DONE) | (looks_p1(a) ? 1 : 2));
                }
            }
        } else {
            charge(0x00E69C, 32);
            if (p)
                player2_clear();
            else
                player1_clear();
            charge(0x00E6A2, 46);
            wr16(PLAYER_TICKS, (uint16_t)(rd16(PLAYER_TICKS) + 1));
            if (!rd16(CREDITS)) {
                charge(0x00E6B0, -2 + 32);
                start_text(p, false);
                charge(0x00E6B6, 10);
            } else {
                charge(0x00E6BA, 32);
                start_text(p, true);
                charge(0x00E6C0, 26);
                if (rd16(PLAYERS_ON)) {
                    charge(0x00E6CA, 2 + 42);
                    if (rd16(SYSTEM_HELD) >> p & 1)
                        join(p);
                }
            }
        }
        charge(0x00E7B0, 22);
    }
    charge(0x00E7BA, 2 + 140);
}
