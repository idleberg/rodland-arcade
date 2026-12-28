/* The round's objects, once a tick, in a round and in the demo: the flowers, the
   letters of EXTRA, what an enemy leaves behind for the players to set off, and the
   fruit that comes of that. Charges as in game.c. */
#include "actors.h"
#include "game.h"

#define RUSHES_COUNT 0x0F58F4u
#define BLAST_SPOTS 0x0F5926u /* x and y of the four far blasts */
#define SPLIT_WAY 0x0F5936u
#define STRUCK 0x0F593Cu /* an enemy, at */
#define STRUCK_X 0x0F5944u
#define STRUCK_Y 0x0F5946u
#define FRUIT 0x0F5948u /* the last one's, 1-5 */

/* The flowers' state: a word each in the four lists, as in FLOWERS_PICKED. */
#define FLOWERS_ON 0x0F6016u
#define FLOWERS_CLOCK 0x0F6018u
#define FLOWERS_FRAME 0x0F601Au
#define FLOWER_POINTS 0x0F603Cu /* which, from 1 */
#define FLOWERS_RUN 0x0F605Cu   /* a word a player: how many they've picked, up to 5 */
#define FLOWER_AT 0x0F6060u     /* the one being seen to, doubled */

#define PLAYER_BOXES 0x020802u

/* Its sprite as it was drawn last. */
static uint32_t sprite_was(uint32_t a)
{
    return SPRITES_WERE + (uint32_t)(int16_t)((rd16(a) - 1) << 4);
}

/* $4E208 */
void object_clear(uint32_t a)
{
    charge(0x04E208, 96);
    start_over(a);
    wr16(a + O_WHO, 0);
}

/* $4E27C: takes it out of the round. */
void object_leave(uint32_t a, uint32_t s)
{
    charge(0x04E27C, 108);
    wr16(a + O_FRAME, 0);
    wr16(a, 0);
    wr16(s + X, 0x180);
    wr16(a + O_X, 0x180);
    wr16(s + Y, 0x180);
    wr16(a + O_Y, 0x180);
}

/* $4C02C: a new one goes up a little, then down to the ground, and stays. */
static void object_settle(uint32_t a, uint32_t s)
{
    charge(0x04C02C, 100);
    place(a, s);
    if (rd16(a + O_WHO) == 0) {
        charge(0x04C058, 26);
        if ((int16_t)rd16(a + O_CLOCK) < 4) {
            charge(0x04C06E, 48);
            add16(a + O_Y, 0xFFFF);
            add16(a + O_CLOCK, 1);
        } else {
            charge(0x04C062, 2 + 48);
            add16(a + O_WHO, 1);
            wr16(a + O_CLOCK, 0);
        }
    } else if (rd16(a + O_WHO) == 1) {
        charge(0x04C078, 48);
        bool ground = ground_find(s, true) & 1;
        charge(0x04C088, 40);
        if (ground) {
            charge(0x04C094, 2 + 32);
            add16(a + O_WHO, 1);
        } else {
            charge(0x04C09A, 48);
            add16(a + O_Y, 1);
            add16(a + O_CLOCK, 1);
        }
    } else
        charge(0x04C056, 16);
}

/* $4F0EC: TOUCHED for either player, the second one first, whose it is then, and
   which way it's to go from them. The original's check that it's there at all is
   left out of this and of the four below: none is called for one that isn't. */
static void touch_players(uint32_t a)
{
    static const struct {
        uint32_t hit;
        unsigned lead, left, right;
        uint32_t to_left, to_right;
    } Way[2] = {{0x04F1B6, 0, 26, 26, 0x04F1DA, 0x04F1D2},
                {0x04F164, 4, 16, 26, 0x04F18A, 0x04F180}};
    charge(0x04F0EC, 206);
    wr32(PLAYER_SPRITES + 0x10 + BOXES, PLAYER_BOXES);
    wr32(PLAYER_SPRITES + BOXES, PLAYER_BOXES);
    wr16(TOUCHED, 0);
    charge(0x04F12A, 22);
    if (rd16(a) != 0xFFFF) {
        charge(0x04F132, 2 + 114);
        uint32_t was = sprite_was(a);
        for (uint32_t p = 2; p--;) {
            uint32_t b = PLAYER_SPRITES + 0x10 * p;
            if (!p)
                charge(0x04F196, 64);
            sprites_collide(was, b);
            charge(p ? 0x04F156 : 0x04F1AA, 38);
            if (!rd16(was + HIT))
                continue;
            charge(Way[p].hit, -2 + Way[p].lead + 74);
            wr16(SOUND_REQUEST, (uint16_t)(0x32D + p));
            wr16(TOUCHED, 1);
            bool left = (int16_t)rd16(b + X) < (int16_t)rd16(was + X);
            charge(left ? Way[p].to_left : Way[p].to_right, left ? Way[p].left : 2 + Way[p].right);
            wr16(a + O_WHO, (uint16_t)(0x10 * (p + 1) + (left ? 3 : 4)));
            break;
        }
    }
    charge(0x04F190, 116);
}

/* $4C286: it's to be the next kind of fruit. */
static void turn_to_fruit(uint32_t a)
{
    charge(0x04C286, 114);
    add16(FRUIT, 1);
    if ((int16_t)rd16(FRUIT) >= 6) {
        charge(0x04C29C, 2 + 20);
        wr16(FRUIT, 1);
    }
    charge(0x04C2A4, 156);
    wr32(a + O_STEP, rd32(0x04C2C0 + 4u * (rd16(FRUIT) - 1u)));
}

/* Where the enemy was struck, a little up. */
static void go_to_struck(uint32_t a)
{
    wr16(a + O_X, rd16(STRUCK_X));
    add16(STRUCK_Y, (uint16_t)-8);
    wr16(a + O_Y, rd16(STRUCK_Y));
}

/* $4F504: a fruit where an enemy was, in the first free slot. */
static void fruit_for_enemy(void)
{
    charge(0x04F504, 116);
    for (uint32_t i = 0; i < OBJECT_COUNT; i++) {
        uint32_t a = object(i);
        charge(0x04F512, 58);
        if (!rd16(a)) {
            charge(0x04F532, 202);
            wr16(a, 0xFFFF);
            go_to_struck(a);
            start_over(a);
            wr16(a + O_WHO, 0);
            turn_to_fruit(a);
            charge(0x04F576, 10);
            charge(0x04F52C, 116);
            return;
        }
        charge(0x04F524, 2 + 22);
    }
    charge(0x04F52C, -2 + 116);
}

/* $4F294: STRUCK in a special round, where the collisions have found what its sprite of the
   last tick touched. The original takes the enemy's place through an A2 that it hasn't set:
   it's where the blinks at the round's start left it, by the risers. */
static void strike_boss(uint32_t was)
{
    charge(0x04F294, 26);
    if (!rd16(BLOW_LANDED))
        return;
    charge(0x04F29C, -2 + 22);
    if (!rd16(was + HIT))
        return;
    charge(0x04F2A2, -2 + 78);
    wr16(STRUCK, 1);
    wr16(STRUCK_X, rd16(RISERS + 2));
    wr16(STRUCK_Y, rd16(RISERS + 4));
}

/* $4F1E2, $4F2BC: STRUCK for every enemy it touches; or a fruit for each instead. */
static void strike_enemies(uint32_t a, bool kill)
{
    uint32_t blk = kill ? 0x04F2F8 : 0x04F230;
    unsigned extra = 0;
    charge(kill ? 0x04F2BC : 0x04F1E2, kill ? 114 : 134);
    if (!kill)
        wr16(STRUCK, 0);
    charge(kill ? 0x04F2D6 : 0x04F204, 22);
    if (rd16(a) != 0xFFFF) {
        uint32_t was = sprite_was(a);
        charge(kill ? 0x04F2DE : 0x04F20C, 2 + 76);
        if (!kill && rd16(SPECIAL_ROUND)) {
            strike_boss(was);
            charge(0x04F28E, 116);
            return;
        }
        if (!kill)
            charge(0x04F226, 2 + 26);
        if (!rd16(ENEMIES_LEFT))
            charge(blk, 2 + 10);
        else {
            charge(blk + 0x04, 32);
            uint32_t b = ENEMIES;
            for (uint32_t n = rd16(ENEMIES_LEFT); n--; b += 0xA0) {
                charge(blk + 0x12, 76);
                wr32(b + BOXES, PLAYER_BOXES);
                sprites_collide(was, b);
                charge(blk + 0x28, 38);
                if (rd16(was + HIT)) {
                    charge(blk + 0x36, 2 + (kill ? 94 : 84));
                    if (!kill)
                        wr16(STRUCK, 1);
                    wr16(STRUCK_X, rd16(b + X));
                    wr16(STRUCK_Y, rd16(b + Y));
                    wr16(b + E_HARMS, 0xFFFF);
                    if (kill) {
                        wr16(b, 0);
                        fruit_for_enemy();
                    }
                }
                charge(blk + 0x54, 26);
            }
            extra = 4;
        }
    }
    charge(blk + 0x5E, extra + 116);
}

/* $4F35C, $4F3DC: hides every one of n sprites that it touches. */
static void strike_sprites(uint32_t a, uint32_t entry, uint32_t sprites, uint32_t n)
{
    unsigned extra = 0;
    charge(entry, 114);
    charge(entry + 0x0E, 22);
    if (rd16(a) != 0xFFFF) {
        uint32_t was = sprite_was(a);
        charge(entry + 0x16, 2 + 74);
        for (uint32_t b = sprites; b < sprites + 16 * n; b += 16) {
            charge(entry + 0x32, 22);
            if (rd16(b + TILE)) {
                charge(entry + 0x3A, 2 + 76);
                wr32(b + BOXES, 0x02082A);
                sprites_collide(was, b);
                charge(entry + 0x50, 38);
                if (rd16(was + HIT)) {
                    charge(entry + 0x5E, 2 + 48);
                    wr16(b + TILE, 0);
                    wr16(b + Y, 0x180);
                    wr16(b + X, 0x180);
                }
            }
            charge(entry + 0x70, 26);
        }
        extra = 4;
    }
    charge(entry + 0x7A, extra + 116);
}

/* What the blasts and the two like them do to all that's in the way. blk is where
   the original calls the second of the three. */
static void strike_all(uint32_t a, uint32_t blk)
{
    strike_enemies(a, true);
    charge(blk, 18);
    strike_sprites(a, 0x04F35C, SHOT_SPRITES, 5);
    charge(blk + 4, 18);
    strike_sprites(a, 0x04F3DC, PART_SPRITES, 20);
}

/* TOUCHED for out of sight, which is what episode 2's second special round has instead: 1 for any
   side. */
static uint16_t touch_out(int16_t x, int16_t y)
{
    for (uint32_t i = 0; i < 4; i++) {
        int16_t at = i < 2 ? x : y;
        charge(0x04EFDE + 10 * i, (i ? 2 : 0) + 26);
        if (i & 1 ? at >= 0x130 : at == -0x20) {
            charge(0x04F00A + 12 * i, 34);
            return 1;
        }
    }
    charge(0x04F006, 2 + 10);
    charge(0x04EF56, 10);
    return 0;
}

/* TOUCHED for the sides in special round $14, further in, where it's also put back on them. In a
   corner it's both. */
static uint16_t touch_walls(uint32_t a, int16_t x, int16_t y)
{
    uint16_t at = 0;
    charge(0x04EF74, 26);
    bool left = x < 8, right = false, top = y < 0x18;
    if (!left) {
        charge(0x04EF7E, 2 + 26);
        right = x >= 0xF8;
    }
    if (left || right) {
        charge(left ? 0x04EF9E : 0x04EFAE, 50);
        wr16(a + O_X, left ? 8 : 0xF8);
        at = 1;
    }
    charge(0x04EF88, (at ? 0 : 2) + 26);
    if (!top) {
        charge(0x04EF92, 2 + 26);
        if (y < 0xD8) {
            charge(0x04EF9C, 2 + 10);
            charge(0x04EF56, 10);
            return at;
        }
    }
    charge(top ? 0x04EFBE : 0x04EFCE, 50);
    wr16(a + O_Y, top ? 0x18 : 0xD8);
    return at | 2;
}

/* $4EF0A: TOUCHED for the sides of the screen. */
void touch_sides(uint32_t a)
{
    int16_t x = (int16_t)rd16(a + O_X), y = (int16_t)rd16(a + O_Y);
    unsigned at = 0;
    charge(0x04EF0A, 114);
    if (rd16(SPECIAL_ROUND) == 0x14) {
        wr16(TOUCHED, touch_walls(a, x, y));
        charge(0x04EF6E, 84);
        return;
    }
    charge(0x04EF22, 2 + 30);
    if (rd16(SPECIAL_ROUND) == 0x11) {
        wr16(TOUCHED, touch_out(x, y));
        charge(0x04EF6E, 84);
        return;
    }
    charge(0x04EF2E, 2 + 26);
    if (x < 0x10)
        at = 1;
    else {
        charge(0x04EF38, 2 + 26);
        if (x >= 0xF0)
            at = 1;
        else {
            charge(0x04EF42, 2 + 26);
            if (y < 0x10)
                at = 2;
            else {
                charge(0x04EF4C, 2 + 26);
                if (y >= 0xF0)
                    at = 2;
                else
                    charge(0x04EF56, 2 + 10);
            }
        }
    }
    if (at)
        charge(at == 1 ? 0x04EF5A : 0x04EF66, at == 1 ? 30 : 20);
    wr16(TOUCHED, (uint16_t)at);
    charge(0x04EF6E, 84);
}

/* $4F03A: the same for well off the screen, for the slots below 16 to the right of
   it and for the others to the left. */
static void touch_far(uint32_t a)
{
    int16_t x = (int16_t)rd16(a + O_X), y = (int16_t)rd16(a + O_Y);
    bool right = a < object(16);
    uint32_t blk = right ? 0x04F050 : 0x04F068;
    unsigned at = 0;
    charge(0x04F03A, 108);
    charge(blk, (right ? 2 : 0) + 26);
    if (right ? x >= 0x130 : x < -0x40)
        at = 1;
    else {
        charge(blk + 0x0A, 2 + 26);
        if (y >= (right ? 0x130 : 0x200))
            at = 2;
        else
            charge(blk + 0x14, 2 + 10);
    }
    if (at)
        charge(at == 1 ? 0x04F080 : 0x04F08C, at == 1 ? 30 : 20);
    wr16(TOUCHED, (uint16_t)at);
    charge(0x04F094, 84);
}

/* A tick of the animation: the next frame, from blk, where the clock has a bit of mask. True
   where that's past the last one. */
bool animate_on(uint32_t blk, uint32_t a, uint16_t mask, uint16_t frames)
{
    add16(a + O_CLOCK, 1);
    if (!(rd16(a + O_CLOCK) & mask))
        return false;
    charge(blk, 2 + 58);
    wr16(a + O_CLOCK, 0);
    add16(a + O_FRAME, 1);
    return (int16_t)rd16(a + O_FRAME) >= (int16_t)frames;
}

/* The same, but round and round. */
void animate(uint32_t blk, uint32_t a, uint16_t mask, uint16_t frames)
{
    if (animate_on(blk, a, mask, frames)) {
        charge(blk + 0x14, 2 + 16);
        wr16(a + O_FRAME, 0);
    }
}

/* $4BDC4: a letter of EXTRA, from the five in turn, 9 frames each. */
static uint32_t letter_step(uint32_t a, uint32_t s)
{
    charge(0x04BDC4, 38);
    add16(OBJECTS_DRAWN, 1);
    object_settle(a, s);
    charge(0x04BDCE, 18);
    touch_players(a);
    charge(0x04BDD2, 98);
    look(s, 0x020916, 0xF);
    add16(a + O_CLOCK, 1);
    if (rd16(a + O_CLOCK) & 8) {
        charge(0x04BDF4, 2 + 74);
        wr16(a + O_CLOCK, 0);
        add16(a + O_FRAME, 1);
        add16(a + O_TICKS, 1);
        if ((int16_t)rd16(a + O_FRAME) >= 45) {
            charge(0x04BE0C, 2 + 16);
            wr16(a + O_FRAME, 0);
        }
    }
    charge(0x04BE12, 26);
    if ((int16_t)rd16(a + O_TICKS) >= 45) {
        charge(0x04BE1C, 2 + 18);
        object_leave(a, s);
        charge(0x04BE20, 36);
        add16(OBJECTS_GONE, 1);
        return s;
    }
    charge(0x04BE82, 56);
    uint16_t tile = frame_tile(0x04BE28, a);
    if (tile & 0xF000) {
        charge(0x04BE96, 2 + 28);
        wr16(s + FLAGS, rd16(s + FLAGS) | 0x40);
    }
    charge(0x04BEA0, 38);
    wr16(s + TILE, tile & 0xFFF);
    if (!rd16(TOUCHED)) {
        charge(0x04BFA6, 52);
        wr16(a, rd16(OBJECTS_DRAWN));
        return s + 16;
    }
    charge(0x04BEAE, 2 + 38);
    uint32_t p = (rd16(a + O_WHO) & 0xF0) != 0x10, blk = p ? 0x04BF2C : 0x04BEBE;
    uint32_t letter = rd16(a + O_FRAME) / 9u;
    for (uint32_t i = 0; i < 5 - letter; i++)
        charge(blk + 10 * i, (i || !p ? 2 : 0) + 26);
    charge(blk + 0x32 + 12 * (4 - letter), 30);
    wr16(NEW_LETTERS + 10 * p + 2 * letter, 1);
    charge(0x04BF9A, 18);
    object_leave(a, s);
    charge(0x04BF9E, 36);
    add16(OBJECTS_GONE, 1);
    return s;
}

/* One that waits for a player, as each of these is at first. True if there's one:
   next is what it does then, and c what the block for that charges. */
static bool wait_step(uint32_t entry, uint32_t a, uint32_t *s, uint32_t boxes, uint16_t flags,
                      uint16_t tile, uint32_t count, uint32_t next, unsigned c)
{
    charge(entry, 38);
    add16(OBJECTS_DRAWN, 1);
    object_settle(a, *s);
    charge(entry + 0x0A, 18);
    touch_players(a);
    charge(entry + 0x0E, count ? 150 : 130);
    look(*s, boxes, flags);
    wr16(*s + TILE, tile);
    *s = drawn(a, *s, count);
    if (!rd16(TOUCHED))
        return false;
    charge(entry + (count ? 0x42 : 0x3C), 2 + c);
    wr32(a + O_STEP, next);
    start_over(a);
    return true;
}

/* $4D77E: points for the player whose object it is. */
void object_points(uint32_t a, uint32_t points)
{
    uint32_t p = (rd16(a + O_WHO) & 0xF0) == 0x20, blk = p ? 0x04D80C : 0x04D79C;
    charge(0x04D77E, 38);
    charge(blk - 0x0E, (p ? 0 : 2) + 58);
    if (rd16(GAME_ACTIVE)) {
        charge(blk, 2 + 68);
        score_add(blk, P1_SCORE + 4 * p, points);
    }
    charge(blk + 0x5C, 52);
}

/* $4D88C, $4D93C, $4D9EC, $4DA9C, $4DB4C: a fruit, n from 0, and its points. */
static uint32_t fruit_step(uint32_t n, uint32_t a, uint32_t s)
{
    static const struct {
        uint32_t blk;
        unsigned c;
        uint32_t points;
    } Points[5] = {{0x04D778, 12, 0x1000},
                   {0x04D86E, 22, 0x2000},
                   {0x04D778, 12, 0x1000},
                   {0x04D86E, 22, 0x2000},
                   {0x04D878, 22, 0x5000}};
    uint32_t entry = 0x04D88C + 0xB0 * n;
    if (wait_step(entry, a, &s, 0x020966 + 10 * n, 0xE, (uint16_t)(0x223 + 4 * n),
                  OBJECT_COUNTS + 0x26 + 4 * n, entry + 0x68, 106)) {
        charge(Points[n].blk, Points[n].c);
        object_points(a, Points[n].points);
    }
    charge(entry + 0x66, 16);
    return s;
}

/* $4D8F4 and the four like it: the points, which rise and go. */
static uint32_t points_step(uint32_t n, uint32_t a, uint32_t s)
{
    static const uint16_t Tile[5] = {0x28E, 0x299, 0x29D, 0x2A1, 0x2A5};
    uint32_t entry = 0x04D8F4 + 0xB0 * n, count = OBJECT_COUNTS + 0x28 + 4 * n;
    charge(entry, 38);
    add16(OBJECTS_DRAWN, 1);
    charge(0x04DBFC, 126);
    wr16(s + TYPE, 0);
    wr16(s + HIT, 0);
    wr32(s + BOXES, 0);
    place(a, s);
    int16_t clock = (int16_t)rd16(a + O_CLOCK);
    if (clock >= 0x40)
        charge(0x04DC28, 2 + 26);
    if (clock >= 0x60) {
        charge(0x04DC32, 2 + 18);
        object_leave(a, s);
        charge(0x04DC36, 16);
    } else {
        if (clock < 0x40) {
            charge(0x04DC38, 32);
            add32(a + O_Y, (uint32_t)-0x8000);
        }
        charge(0x04DC40, 32);
        add16(a + O_CLOCK, 1);
    }
    charge(entry + 0x0A, 18);
    if (!rd16(a)) {
        charge(entry + 0x10, 2 + 18);
        object_leave(a, s);
        charge(entry + 0x14, 76);
        add16(count, 0xFFFF);
        add16(OBJECTS_GONE, 1);
        add16(OBJECTS_DRAWN, 0xFFFF);
        return s;
    }
    charge(entry + 0x28, 104);
    wr16(s + FLAGS, 0xE);
    wr16(s + TILE, Tile[n]);
    return drawn(a, s, count);
}

/* $4C1B4, $4C4DC, $4CA54, $4CD7C: the puff something goes in. If it struck an enemy,
   there's a fruit then. */
static uint32_t puff_step(uint32_t n, uint32_t a, uint32_t s)
{
    static const struct {
        uint32_t entry, fruit;
        uint16_t flags;
        uint32_t tiles, count;
        unsigned gone;
    } Puff[4] = {{0x04C1B4, 0x04C23A, 0, 0x04C280, OBJECT_COUNTS + 0x04, 70},
                 {0x04C4DC, 0x04C556, 0xF, 0x04C59C, OBJECT_COUNTS + 0x0A, 76},
                 {0x04CA54, 0x04CAC8, 0, 0x04CB0E, OBJECT_COUNTS + 0x10, 56},
                 {0x04CD7C, 0x04CDF0, 0xF, 0x04CE36, OBJECT_COUNTS + 0x16, 56}};
    uint32_t entry = Puff[n].entry, fruit = Puff[n].fruit;
    charge(entry, 182);
    add16(OBJECTS_DRAWN, 1);
    look(s, 0, Puff[n].flags);
    place(a, s);
    add16(a + O_CLOCK, 1);
    if (rd16(a + O_CLOCK) & 8) {
        charge(entry + 0x3E, 2 + 58);
        wr16(a + O_CLOCK, 0);
        add16(a + O_FRAME, 1);
        if ((int16_t)rd16(a + O_FRAME) >= 3) {
            charge(entry + 0x52, 2 + 38);
            if ((rd16(a + O_WHO) & 0xF) != 5) {
                charge(entry + 0x62, 2 + 18);
                object_leave(a, s);
                charge(entry + 0x66, Puff[n].gone);
                add16(Puff[n].count, 0xFFFF);
                add16(OBJECTS_GONE, 1);
                if (n == 0) {
                    if (rd16(SPECIAL_ROUND) != 6) {
                        charge(0x04C232, 2 + 20);
                        wr16(SPECIAL_HIT, 0);
                    }
                    charge(0x04C238, 16);
                } else if (n == 1)
                    add16(OBJECTS_DRAWN, 0xFFFF);
                return s;
            }
            charge(fruit, 18);
            turn_to_fruit(a);
            charge(fruit + 4, 90);
            start_over(a);
            wr16(a + O_WHO, 0);
            charge(n == 3 ? 0x04CB00 : fruit + 0x38, 52);
            wr16(a, rd16(OBJECTS_DRAWN));
            return s + 16;
        }
    }
    charge(fruit + 0x26, n == 3 ? 114 : 62);
    wr16(s + TILE, frame_tile(Puff[n].tiles, a));
    if (n != 3)
        charge(fruit + 0x38, 52);
    return drawn(a, s, Puff[n].count);
}

/* It goes in a puff, by step. */
static void puff(uint32_t a, uint32_t step)
{
    wr16(SOUND_REQUEST, 0x230);
    wr32(a + O_STEP, step);
    start_over(a);
}

static void struck(uint32_t a)
{
    go_to_struck(a);
    wr16(a + O_WHO, (rd16(a + O_WHO) & 0xFFF0) | 5);
}

/* What $4C0A4 and $4C3EC end in, from blk: a puff at the side of the screen or at
   an enemy. */
static void fly_end(uint32_t blk, uint32_t a, uint32_t step)
{
    charge(blk, 26);
    if (!rd16(TOUCHED)) {
        charge(blk + 0x34, 26);
        if (!rd16(STRUCK)) {
            charge(blk + 0x32, 16);
            return;
        }
        charge(blk + 0x3C, -2 + 118);
        struck(a);
    }
    charge(blk + 0x0A, (rd16(TOUCHED) ? 2 : 0) + 108);
    puff(a, step);
    charge(blk + 0x32, 16);
}

/* What it moves by, with the sprite the other way round if that's to the left. */
static uint32_t heading(uint32_t blk, uint32_t a, uint32_t s, uint32_t d)
{
    if ((rd16(a + O_WHO) & 0xF) != 3)
        return d;
    charge(blk, 2 + 26);
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x40);
    return (uint32_t)-(int32_t)d;
}

/* $4C0A4: straight across. */
static uint32_t dart_step(uint32_t a, uint32_t s)
{
    charge(0x04C0A4, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_enemies(a, false);
    charge(0x04C0AE, 122);
    look(s, 0x020916, 0);
    uint32_t d = heading(0x04C0D8, a, s, rd32(a + O_DX));
    charge(0x04C0E0, 170);
    add32(a + O_X, d);
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    animate(0x04C10C, a, 1, 4);
    charge(0x04C126, 116);
    wr16(s + TILE, frame_tile(0x04C1AC, a));
    s = drawn(a, s, OBJECT_COUNTS + 0x02);
    touch_sides(a);
    fly_end(0x04C148, a, 0x04C1B4);
    return s;
}

/* $4C3EC: one of eight, each its own way. */
static uint32_t star_step(uint32_t a, uint32_t s)
{
    charge(0x04C3EC, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_enemies(a, false);
    charge(0x04C3F6, 218);
    look(s, 0x02092A, 0xF);
    add32(a + O_X, rd32(a + O_DX));
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    animate(0x04C434, a, 8, 4);
    charge(0x04C44E, 116);
    wr16(s + TILE, frame_tile(0x04C4D4, a));
    s = drawn(a, s, OBJECT_COUNTS + 0x08);
    touch_sides(a);
    fly_end(0x04C470, a, 0x04C4DC);
    return s;
}

/* $4C608: bounces along, on half a turn of the cosine table each time, and falls
   where there's no ground at the end of it. The original's branches for the second special
   round are left out: nothing there turns into a ball. */
static uint32_t ball_step(uint32_t a, uint32_t s)
{
    charge(0x04C608, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_enemies(a, false);
    charge(0x04C612, 122);
    look(s, 0x020934, 0);
    uint32_t d = heading(0x04C63C, a, s, rd32(a + O_DX));
    charge(0x04C644, 270);
    add32(a + O_X, d);
    wr16(a + O_X, rd16(a + O_X) & 0xFF);
    wr16(s + X, rd16(a + O_X));
    uint16_t angle = rd16(a + O_N) & 0xFF, i = (uint16_t)(angle - 0x40);
    if (angle < 0x40) {
        charge(0x04C680, -2 + 4);
        i = 0x40 - angle;
    }
    charge(0x04C682, 18); /* and the turn's last quarter, which it never comes to */
    charge(0x04C690, 172);
    uint32_t up = (0u - rd32(0x002F10 + 4u * i)) << 6;
    wr16(s + Y, (uint16_t)((up >> 16) + rd16(a + O_Y)) & 0xFF);
    bool down = (int16_t)rd16(a + O_N) >= 0x80, fall = false;
    if (!down) {
        charge(0x04C6BA, 2 + 42);
        add16(a + O_N, 4);
        down = (int16_t)rd16(a + O_N) >= 0x80;
        if (down) {
            charge(0x04C6C8, 2 + 16);
            wr16(a + O_N, 0x80);
        }
    }
    if (down) {
        charge(0x04C6CE, 48);
        bool ground = ground_find(s, true) & 1;
        charge(0x04C6DE, 40);
        if (ground) {
            charge(0x04C6EA, 2 + 102);
            wr16(a + O_N, 0);
            wr16(s + Y, (uint16_t)((rd16(s + Y) & 0xF0) + 1));
            wr16(SOUND_REQUEST, 0x32C);
        }
        charge(0x04C726, 26);
        fall = (int16_t)rd16(a + O_N) >= 0x81;
        if (fall) {
            charge(0x04C83A, 70);
            wr16(a + O_Y, (rd16(a + O_Y) + 7) & 0xFF);
            wr16(s + Y, rd16(a + O_Y));
        } else {
            charge(0x04C730, 2 + 16);
            add16(a + O_N, 1);
        }
    }
    charge(0x04C734, 46);
    animate(0x04C744, a, 8, 4);
    charge(0x04C75E, 30);
    charge(0x04C774, 52);
    wr16(s + TILE, frame_tile(0x04C7F6, a));
    charge(0x04C784, 114);
    wr16(a, rd16(OBJECTS_DRAWN));
    touch_sides(a);
    charge(0x04C792, 26);
    uint16_t side = rd16(TOUCHED);
    bool end = side == 1;
    if (side)
        charge(0x04C79C, 2 + 30);
    if (!end) {
        charge(0x04C7FE, 26);
        if (rd16(STRUCK)) {
            charge(0x04C806, -2 + 26);
            if (rd16(SPECIAL_ROUND)) {
                charge(0x04C850, 18);
                charge(0x04D882, 22);
                object_points(a, 0x100);
                ball_strikes_part();
            } else {
                charge(0x04C810, 2 + 118);
                struck(a);
            }
            end = true;
        }
    }
    if (end) {
        charge(0x04C7A8, (side == 1 ? 2 : 0) + 128);
        puff(a, 0x04CA54);
        wr16(a + O_Y, rd16(s + Y));
    }
    charge(0x04C7D6, 34);
    charge(0x04C7E2, 2 + 56);
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x10);
    add16(OBJECT_COUNTS + 0x0E, 1);
    charge(0x04C7F4, 16);
    return s + 16;
}

/* $4CC18: one of four that go off the sides of the screen, five times. */
static uint32_t ricochet_step(uint32_t a, uint32_t s)
{
    charge(0x04CC18, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_enemies(a, false);
    charge(0x04CC22, 218);
    look(s, 0x02093E, 0xF);
    add32(a + O_X, rd32(a + O_DX));
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    animate(0x04CC60, a, 2, 4);
    charge(0x04CC7A, 144);
    wr16(s + TILE, frame_tile(0x04CCD2, a));
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x10);
    s = drawn(a, s, OBJECT_COUNTS + 0x14);
    bool end = (int16_t)rd16(a + O_N) >= 5;
    if (!end) {
        charge(0x04CCDA, 18);
        touch_sides(a);
        charge(0x04CCDE, 30);
        if (rd16(TOUCHED)) {
            bool side = rd16(TOUCHED) == 1;
            uint32_t d = a + (side ? O_DX : O_DY);
            if (!side)
                charge(0x04CCF4, 30);
            charge(side ? 0x04CCEA : 0x04CD00, 2 + 56);
            wr32(d, (uint32_t)-(int32_t)rd32(d));
            add16(a + O_N, 1);
            return s;
        }
        charge(0x04CCF4, 30);
        charge(0x04CD0A, 26);
        if (rd16(STRUCK)) {
            charge(0x04CD12, -2 + 26);
            if (rd16(SPECIAL_ROUND)) {
                charge(0x04CD46, 38);
                wr16(SOUND_REQUEST, 0x222);
                charge(0x04D882, 22);
                object_points(a, 0x100);
                ricochet_strikes_boss();
            } else {
                charge(0x04CD1C, 2 + 118);
                struck(a);
            }
            charge(0x04CCA8, 108);
            puff(a, 0x04CD7C);
        }
    } else {
        charge(0x04CCA8, 2 + 108);
        puff(a, 0x04CD7C);
    }
    charge(0x04CCD0, 16);
    return s;
}

/* $51BEA: the third special round's rocket, and the sixth's, up to the boss. */
static uint32_t rocket_step(uint32_t a, uint32_t s)
{
    charge(0x051BEA, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_enemies(a, false);
    charge(0x051BF4, 106);
    look(s, 0x020920, 0);
    uint32_t d = heading(0x051C1A, a, s, rd32(a + O_DX));
    charge(0x051C22, 150);
    add32(a + O_X, d);
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    animate(0x051C4A, a, 1, 4);
    charge(0x051C64, 116);
    wr16(s + TILE, frame_tile(0x051CB2, a));
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x10);
    s = drawn(a, s, 0);
    touch_sides(a);
    charge(0x051C86, 26);
    bool side = rd16(TOUCHED), end = side;
    if (!side) {
        charge(0x051CBA, 26);
        end = rd16(STRUCK);
        if (end) {
            charge(0x051CC2, -2 + 30);
            if (rd16(SPECIAL_ROUND) == 6)
                end = rocket_strikes_boss6(a);
            else
                rocket_strikes_boss(a);
        }
    }
    if (end) {
        charge(0x051C90, (side ? 2 : 0) + 88);
        wr32(a + O_STEP, 0x04C1B4);
        start_over(a);
    }
    charge(0x051CB0, 16);
    return s;
}

/* $4D064: one of eight blasts, two to each side in two rows. The far ones come an
   animation frame later, at the spots the near ones' maker left for them. */
static uint32_t blast_step(uint32_t a, uint32_t s)
{
    charge(0x04D064, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_all(a, 0x04D06E);
    charge(0x04D076, 74);
    look(s, 0x020952, 0);
    uint16_t n = rd16(a + O_N);
    bool hidden = false;
    if (!rd16(a + O_FRAME)) {
        charge(0x04D090, 2 + 30);
        hidden = n & 1;
    }
    if (hidden) {
        charge(0x04D09A, 2 + 42);
        wr16(s + X, 0x180);
        wr16(s + Y, 0x180);
    } else {
        charge(0x04D0AA, 22);
        if (!rd16(a + O_TICKS)) {
            for (uint32_t k = 0; k < 4; k++) {
                charge(0x04D0B2 + 0x1E * k, (k ? 0 : 2) + 26);
                if (n == 2 * k + 1) {
                    charge(0x04D0BC + 0x1E * k, 2 + (k == 3 ? 48 : 58));
                    wr16(a + O_X, rd16(BLAST_SPOTS + 4 * k));
                    wr16(a + O_Y, rd16(BLAST_SPOTS + 4 * k + 2));
                    break;
                }
            }
            charge(0x04D126, 16);
            add16(a + O_TICKS, 1);
        }
        charge(0x04D12A, 40);
        place(a, s);
    }
    charge(0x04D136, 46);
    add16(a + O_CLOCK, 1);
    if (rd16(a + O_CLOCK) & 8) {
        charge(0x04D146, 2 + 58);
        wr16(a + O_CLOCK, 0);
        add16(a + O_FRAME, 1);
        if ((int16_t)rd16(a + O_FRAME) >= 7) {
            charge(0x04D15A, 2 + 18);
            object_leave(a, s);
            charge(0x04D15E, 76);
            add16(OBJECT_COUNTS + 0x1C, 0xFFFF);
            add16(OBJECTS_GONE, 1);
            add16(OBJECTS_DRAWN, 0xFFFF);
            return s;
        }
    }
    charge(0x04D172, 144);
    wr16(s + TILE, frame_tile(0x04D19A + 16u * n, a));
    return drawn(a, s, OBJECT_COUNTS + 0x1C);
}

/* $4D340: one of four that go round their player, faster and faster. */
static uint32_t orbit_step(uint32_t a, uint32_t s)
{
    charge(0x04D340, 58);
    wr16(SOUND_REQUEST, 0x230);
    add16(OBJECTS_DRAWN, 1);
    strike_all(a, 0x04D352);
    charge(0x04D35A, 122);
    look(s, 0x020948, 0);
    uint32_t d = heading(0x04D384, a, s, rd32(a + O_DX));
    int16_t ticks = (int16_t)rd16(a + O_TICKS);
    charge(0x04D38C, 46);
    if (ticks >= 0xB0) {
        charge(0x04D39A, 2 + 16);
        d = (uint32_t)-(int32_t)d;
    } else {
        charge(0x04D3A0, 26);
        if (ticks >= 0x20) {
            charge(0x04D3AA, 2 + 30);
            /* the original tests the ticks in the speed's own register */
            d = (d & 0xFFFF0000) | (ticks & 4);
            if (ticks & 4) {
                charge(0x04D3B6, 2 + 16);
                d = (uint32_t)-(int32_t)d;
            }
        }
    }
    charge(0x04D3BC, 62);
    uint32_t p = (rd16(a + O_WHO) & 0xF0) != 0x10;
    charge(p ? 0x04D3E6 : 0x04D3D0, p ? 52 : 2 + 62);
    wr16(a + O_X, rd16(PLAYER_SPRITES + 0x10 * p + X));
    wr16(a + O_Y, rd16(PLAYER_SPRITES + 0x10 * p + Y));
    charge(0x04D3F8, 174);
    add32(a + O_DY, d);
    add32(a + O_X, rd32(a + O_DY));
    place(a, s);
    add16(a + O_TICKS, 1);
    if ((int16_t)rd16(a + O_TICKS) >= 0xD0) {
        charge(0x04D422, 2 + 18);
        object_leave(a, s);
        charge(0x04D426, 56);
        add16(OBJECT_COUNTS + 0x20, 0xFFFF);
        add16(OBJECTS_GONE, 1);
        return s;
    }
    charge(0x04D434, 46);
    animate(0x04D444, a, 1, 4);
    charge(0x04D45E, 114);
    wr16(s + TILE, frame_tile(0x04D47E, a));
    return drawn(a, s, OBJECT_COUNTS + 0x20);
}

/* $4D65A: one of eight that go off to the sides, faster and faster. */
static uint32_t rush_step(uint32_t a, uint32_t s)
{
    charge(0x04D65A, 38);
    add16(OBJECTS_DRAWN, 1);
    strike_all(a, 0x04D664);
    charge(0x04D66C, 78);
    look(s, 0x02095C, 1);
    uint16_t n = rd16(a + O_N);
    if ((int16_t)n < 4) {
        charge(0x04D688, 2 + 20);
        wr16(s + FLAGS, 0x41);
    }
    charge(0x04D68E, 80);
    uint32_t d = rd32(a + O_DX);
    bool left = d & 0x80000000;
    add32(a + O_X, d);
    charge(left ? 0x04D6B0 : 0x04D6A4, left ? 32 : 2 + 42);
    wr32(a + O_DX, left ? d - 0x3000 : d + 0x3000);
    charge(0x04D6B8, 106);
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    animate(0x04D6D6, a, 2, 4);
    charge(0x04D6F0, 88);
    wr16(s + TILE, frame_tile(0x04D738 + 8u * n, a));
    touch_far(a);
    charge(0x04D708, 26);
    if (rd16(TOUCHED)) {
        charge(0x04D712, 2 + 18);
        object_leave(a, s);
        charge(0x04D716, 56);
        add16(OBJECT_COUNTS + 0x24, 0xFFFF);
        add16(OBJECTS_GONE, 1);
        return s;
    }
    charge(0x04D724, 72);
    return drawn(a, s, OBJECT_COUNTS + 0x24);
}

/* The five that split into several once a player has them. */
enum split { STARS, RICOCHETS, BLASTS, ORBITS, RUSHES };

static const struct {
    uint32_t entry, boxes;
    uint16_t flags, tile;
    uint32_t count, on; /* on: a flag the original sets, tests and clears again */
    uint16_t sound;     /* or 0 */
    uint32_t next, dx;  /* the parts': their O_DXs, and then their O_DYs */
    uint32_t parts;
    unsigned start;
    uint32_t again; /* in their loop, once one is made, and past it */
    unsigned again_c;
    uint32_t end;
} Split[5] = {
    {0x04C2D8, 0x02092A, 0xF, 0x45, OBJECT_COUNTS + 0x06, 0x0F5916, 0, 0x04C3EC, 0x04C3AC, 8, 120,
     0x4A, 36, 0x56},
    {0x04CB16, 0x02093E, 0xF, 0x1A7, OBJECT_COUNTS + 0x12, 0x0F5914, 0, 0x04CC18, 0x04CBF8, 4, 152,
     0x4A, 48, 0x5A},
    {0x04CE3E, 0x020952, 0, 0x1BF, OBJECT_COUNTS + 0x18, 0x0F591A, 0x230, 0x04D064, 0x04CF14, 8,
     120, 0x40, 48, 0x50},
    {0x04D21A, 0x020948, 0, 0x141, OBJECT_COUNTS + 0x1E, 0x0F591C, 0, 0x04D340, 0x04D320, 4, 168,
     0x4A, 108, 0x70},
    {0x04D486, 0x02095C, 1, 0x10D, RUSHES_COUNT, 0x0F5918, 0x329, 0x04D65A, 0x04D54A, 8, 120, 0x2E,
     48, 0x3E},
};

/* Where the blasts and the last kind's parts start from, and what that charges. */
typedef struct {
    int8_t x, y;
    uint8_t c;
} start_at;

static void part_place(uint32_t lead, uint32_t past, uint32_t o, uint32_t n, uint32_t at,
                       const start_at *p)
{
    charge(lead, 48);
    charge(rd32(past + 4 + 4 * n), p->c);
    wr16(o + O_X, (uint16_t)((at >> 16) + (uint32_t)p->x));
    wr16(o + O_Y, (uint16_t)(at + (uint32_t)p->y));
    charge(past, 26);
}

/* Into the free slots, as many as there are. After its last part, the original
   looks past the end of the slots for more, so this does too. */
static void split(enum split k, uint32_t a, uint32_t blk)
{
    static const start_at Blast[8] = {{0x10, -0x20, 74}, {0x30, -0x20, 122}, {0x10, 0, 54},
                                      {0x30, 0, 94},     {-0x10, -0x20, 74}, {-0x30, -0x20, 122},
                                      {-0x10, 0, 54},    {-0x30, 0, 94}};
    static const start_at Rush[8] = {{-0x10, 0, 54},   {0x10, 0, 54},    {-0x10, 0x20, 74},
                                     {0x10, 0x20, 74}, {0x10, 0, 54},    {-0x10, 0, 54},
                                     {0x10, 0x20, 74}, {-0x10, 0x20, 74}};
    uint32_t at = (uint32_t)rd16(a + O_X) << 16 | rd16(a + O_Y), n = 0, o = 0;
    uint16_t who = rd16(a + O_WHO);
    if (k == ORBITS)
        wr16(SPLIT_WAY, who & 0xF);
    for (uint32_t i = k == RUSHES ? 12 : 0;;) {
        o = object(i);
        if (k == RUSHES) { /* the last eight slots, free or not */
            charge(blk, 70);
            wr16(o, 0xFFFF);
            part_place(0x04D58A, 0x04D598, o, n, at, &Rush[n]);
            charge(blk + 0x14, 112);
        } else {
            charge(blk, 58);
            if (rd16(o)) {
                charge(blk + 0x12, 2 + 22);
                if (++i < OBJECT_COUNT)
                    continue;
                charge(blk + 0x1A, -2 + 10);
                break;
            }
            charge(blk + 0x1E, k == BLASTS ? 30 : 164);
            wr16(o, 0xFFFF);
            if (k == BLASTS) {
                part_place(0x04CF54, 0x04CF62, o, n, at, &Blast[n]);
                if (n & 1)
                    wr32(BLAST_SPOTS + 2 * (n - 1), rd32(o + O_X) >> 16 << 16 | rd16(o + O_Y));
                charge(blk + 0x26, 112);
            } else {
                wr16(o + O_X, (uint16_t)(at >> 16));
                wr16(o + O_Y, (uint16_t)at);
            }
        }
        wr32(o + O_STEP, Split[k].next);
        wr32(o + O_DX, rd32(Split[k].dx + 4 * n));
        wr32(o + O_DY, rd32(Split[k].dx + 4 * (Split[k].parts + n)));
        object_clear(o);
        charge(blk + Split[k].again, Split[k].again_c);
        if (k == RICOCHETS)
            wr16(o + O_WHO, who);
        else if (k == ORBITS) {
            wr16(o + O_WHO, (who & 0xFFF0) | rd16(SPLIT_WAY));
            wr16(o + O_FRAME, (uint16_t)n);
        } else if (k != STARS)
            wr16(o + O_N, (uint16_t)n);
        i++;
        if (++n >= Split[k].parts)
            break;
    }
    charge(blk + Split[k].end, (n == Split[k].parts ? -2 : 0) + (k == ORBITS ? 132u : 116u));
    if (k == RUSHES)
        add16(OBJECTS_GONE, 1);
    else {
        if (k == ORBITS) /* of the last slot it looked at */
            wr16(o + O_FRAME, 0);
        add16(k == RICOCHETS ? Split[k].count : OBJECTS_DRAWN, 0xFFFF);
    }
    wr16(a, 0);
}

/* $4C2D8, $4CB16, $4CE3E, $4D21A, $4D486 */
static uint32_t split_step(enum split k, uint32_t a, uint32_t s)
{
    uint32_t entry = Split[k].entry, blk = entry + (Split[k].sound ? 0x32 : 0x2A);
    charge(entry, 38);
    add16(OBJECTS_DRAWN, 1);
    object_settle(a, s);
    charge(entry + 0x0A, 18);
    touch_players(a);
    charge(entry + 0x0E, 26);
    if (rd16(TOUCHED)) {
        charge(entry + 0x18, 2 + (Split[k].sound ? 66 : 46));
        if (Split[k].sound)
            wr16(SOUND_REQUEST, Split[k].sound);
        charge(blk + 0x2C, Split[k].start);
        wr16(Split[k].on, 0);
        if (k == RICOCHETS)
            add16(RICOCHET_DROPS, 0xFFFF);
        split(k, a, blk + (k == RICOCHETS ? 0x4E : k == ORBITS ? 0x56 : 0x44));
        return s;
    }
    charge(blk, 140);
    look(s, Split[k].boxes, Split[k].flags);
    wr16(s + TILE, Split[k].tile);
    return drawn(a, s, Split[k].count);
}

/* $4BDB2's call through O_STEP: what the object is doing. Returns where the next sprite goes. The
   bosses' own in episode 1 are in bosses.c, and of those here the first one's round has only the
   ball, the second's the ricochet, and the third's and the sixth's the rocket: the others' branches
   for a special round are left out. The other episode's are in bosses2.c: the first round and the
   third have none. */
static uint32_t object_step(uint32_t a, uint32_t s)
{
    uint32_t step = rd32(a + O_STEP);
    uint16_t special = rd16(SPECIAL_ROUND);
    if (special && special <= 7 && boss_object_step(step, a, &s))
        return s;
    if (special == 0x11 && alarm_object_step(step, a, &s))
        return s;
    if (special == 0x13) {
        bead_step(step, a);
        return s;
    }
    if (special == 0x14)
        return orb_step(step, a, s);
    switch (step) {
    case 0x04BDC4:
        return letter_step(a, s);
    case 0x04BFB4:
        wait_step(step, a, &s, 0x020916, 0, 0xBD, OBJECT_COUNTS, 0x04C0A4, 126);
        charge(0x04C02A, 16);
        return s;
    case 0x04C0A4:
        return dart_step(a, s);
    case 0x04C1B4:
        return puff_step(0, a, s);
    case 0x04C2D8:
        return split_step(STARS, a, s);
    case 0x04C3EC:
        return star_step(a, s);
    case 0x04C4DC:
        return puff_step(1, a, s);
    case 0x04C5A4:
        wait_step(step, a, &s, 0x020934, 0, 0x18F, OBJECT_COUNTS + 0x0C, 0x04C608, 88);
        charge(0x04C606, 16);
        return s;
    case 0x04C608:
        return ball_step(a, s);
    case 0x04CA54:
        return puff_step(2, a, s);
    case 0x04CB16:
        return split_step(RICOCHETS, a, s);
    case 0x04CC18:
        return ricochet_step(a, s);
    case 0x04CD7C:
        return puff_step(3, a, s);
    case 0x04CE3E:
        return split_step(BLASTS, a, s);
    case 0x04D064:
        return blast_step(a, s);
    case 0x04D21A:
        return split_step(ORBITS, a, s);
    case 0x04D340:
        return orbit_step(a, s);
    case 0x04D486:
        return split_step(RUSHES, a, s);
    case 0x04D65A:
        return rush_step(a, s);
    case 0x051B78:
        wait_step(step, a, &s, 0x020920, 0, 0xBD, 0, 0x051BEA, 126);
        charge(0x051BE8, 16);
        return s;
    case 0x051BEA:
        return rocket_step(a, s);
    case 0x04D88C:
    case 0x04D93C:
    case 0x04D9EC:
    case 0x04DA9C:
    case 0x04DB4C:
        return fruit_step((step - 0x04D88C) / 0xB0, a, s);
    case 0x04D8F4:
    case 0x04D9A4:
    case 0x04DA54:
    case 0x04DB04:
    case 0x04DBB4:
        return points_step((step - 0x04D8F4) / 0xB0, a, s);
    default: /* there are no others */
        return s;
    }
}

/* From a list of drops, one a turn. Past the last it starts again, or stays there if not
   again. blk is where the difficulty is first tested, and lists where each one's is. */
static uint16_t drop_from(uint32_t blk, uint32_t turn, const uint32_t lists[4],
                          const uint8_t last[4], bool again)
{
    uint16_t difficulty = rd16(DIFFICULTY);
    charge(blk, (blk == 0x04DCBC || blk == 0x04DF44 ? 2 : 0) + 50); /* the first player's two */
    add16(turn, 1);
    for (uint32_t d = 1; d <= difficulty; d++) {
        bool bra = d == 3 && blk == 0x04DCBC; /* here there's no test for the last */
        charge(blk + 0x12 + 12 * (d - 1), 2 + (bra ? 10 : 30));
    }
    uint32_t list = lists[difficulty];
    charge(list, 30);
    if ((int16_t)rd16(turn) > last[difficulty]) {
        charge(list + 0x0C, 2 + 20);
        wr16(turn, again ? 1 : last[difficulty]);
    }
    charge(list + 0x14, 66);
    return rd16(list + 0x28 + 2u * rd16(turn));
}

/* $4DC46: which kind of object is dropped. By the high byte, 0 for an enemy of a kind
   below $100 and 1 for any other's: lists, for each player and difficulty. An enemy's
   own record can ask for 2 to 14 instead, and 15 is a letter, once every flower has been
   picked. */
static uint16_t drop_kind(void)
{
    static const uint32_t Lists[4][4] = {{0x04DCEA, 0x04DD28, 0x04DD6A, 0x04DDB0},
                                         {0x04DE20, 0x04DE5E, 0x04DEA0, 0x04DEE6},
                                         {0x04DF7A, 0x04DFBE, 0x04E006, 0x04E052},
                                         {0x04E0C8, 0x04E10C, 0x04E154, 0x04E1A0}};
    static const uint32_t Blk[4] = {0x04DCBC, 0x04DDEA, 0x04DF44, 0x04E092};
    static const uint8_t Last[2][4] = {{10, 12, 14, 8}, {13, 15, 17, 11}};
    uint32_t by = rd16(DROP_BY) >> 8, p = (rd16(DROP_BY) & 0xFF) != 1;
    uint16_t kind = 0;
    charge(0x04DC46, 186);
    wr16(SOUND_REQUEST, 0x32B);
    if (by < 2) {
        charge(by ? 0x04DF3C : 0x04DCB2, 18);
        charge(0x04DF20, 46);
        charge(p ? 0x04DF36 : 0x04DF34, p ? 24 : 2 + 16);
        charge(by ? 0x04DF3E : 0x04DCB6, 14);
        uint32_t l = 2 * by + p;
        kind = drop_from(Blk[l], DROP_TURNS + 2 * l, Lists[l], Last[by], by);
    } else if (by == 2) { /* or 4 with RUSHES_COUNT not 0, but it's just been cleared */
        charge(0x04E1E0, 26);
        charge(0x04E1EA, 2 + 24);
        kind = 6;
    } else {
        charge(by == 3 ? 0x04E1F0 : by < 14 ? 0x04E1F6 : by == 14 ? 0x04E202 : 0x04E1FC, 24);
        kind = by == 3 ? 4 : by < 14 ? 0 : by == 14 ? 2 : 7;
    }
    charge(0x04DC6C, 84);
    return kind;
}

/* The one to put in the round this tick, if there's a slot for it. */
static void drop(void)
{
    static const struct {
        uint32_t blk;
        unsigned c;
        uint32_t step, dx, dy;
    } Kind[8] = {
        {0x04BAB8, 82, 0x04BFB4, 0xFFFD0000, 0},      {0x04BAD4, 82, 0x04C2D8, 0x04C3AC, 0x04C3CC},
        {0x04BAF0, 82, 0x04C5A4, 0xFFFF0000, 0},      {0x04BB0C, 54, 0x04CB16, 0, 0},
        {0x04BB1E, 82, 0x04CE3E, 0x04CF14, 0x04CF34}, {0x04BB3A, 82, 0x04D21A, 0x04D320, 0x04D330},
        {0x04BB56, 82, 0x04D486, 0x04D54A, 0x04D56A}, {0x04BB72, 100, 0x04BDC4, 0, 0}};
    charge(0x04BA32, 2 + 18);
    uint16_t kind = drop_kind();
    charge(0x04BA36, 28);
    wr16(DROP_BY, 0);
    for (uint32_t i = 0; i < OBJECT_COUNT; i++) {
        uint32_t a = object(i);
        charge(0x04BA42, 58);
        if (rd16(a)) {
            charge(0x04BA54, 2 + 22);
            continue;
        }
        charge(0x04BA60, 130);
        wr16(a, 0xFFFF);
        wr16(a + O_X, rd16(DROP_X));
        add16(DROP_Y, (uint16_t)-8);
        wr16(a + O_Y, rd16(DROP_Y));
        object_clear(a);
        charge(0x04BA8A, 48);
        charge(Kind[kind].blk, Kind[kind].c);
        wr32(a + O_STEP, Kind[kind].step);
        if (kind == 3)
            add16(RICOCHET_DROPS, 1);
        else {
            wr32(a + O_DX, Kind[kind].dx);
            wr32(a + O_DY, Kind[kind].dy);
        }
        if (kind == 7) {
            uint16_t frame = game_random(44);
            charge(0x04BB94, 22);
            wr16(a + O_FRAME, frame);
        }
        return;
    }
    charge(0x04BA5C, -2 + 10);
}

/* $4E5B0: one fewer. */
static void flower_gone(void)
{
    charge(0x04E5B0, 46);
    add16(FLOWER_COUNT, 0xFFFF);
    if (!rd16(FLOWER_COUNT)) {
        charge(0x04E5C0, 2 + 20);
        wr16(FLOWERS_DONE, 1);
    }
    charge(0x04E5C8, 16);
}

/* A flower that player p has just picked: points by how many they have by now. */
static void flower_picked(uint32_t p, uint32_t f)
{
    uint32_t d = p ? 0 : 0xD6, run = FLOWERS_RUN + 2 * p; /* player 1's code is $D6 on */
    charge(0x04E36C + d, 2 + 82);
    wr16(SOUND_REQUEST, (uint16_t)(0x32D + p));
    uint32_t n = rd16(run);
    if (n == 5) {
        charge(0x04E38C + d, 2 + 4);
        n = 4;
    }
    charge(0x04E38E + d, 86);
    if (rd16(GAME_ACTIVE)) {
        charge(0x04E3A2 + d, 2 + 68);
        score_add(0x04E3A2 + d, P1_SCORE + 4 * p, rd32(0x04E616 + 4 * n));
    }
    charge(0x04E3FE + d, 86);
    add16(FLOWER_SHOWN + f, 1);
    flower_gone();
    charge(0x04E40C + d, 30);
    if ((int16_t)rd16(run) < 5) {
        charge(0x04E418 + d, 2 + 20);
        add16(run, 1);
    }
    charge(0x04E41E + d, p ? 50 : 40);
    wr16(FLOWER_POINTS + f, rd16(run));
}

/* A flower's tile, on layer 2: itself, or its points for a while, then nothing. */
static void flower_draw(uint32_t at, uint32_t f, uint16_t kind)
{
    uint16_t shown = rd16(FLOWER_SHOWN + f);
    charge(0x04E502, 58);
    if (!shown) {
        uint32_t frame = 2u * (rd16(FLOWERS_FRAME) + 4u * kind);
        uint16_t tile;
        charge(0x04E524, 86);
        if (rd16(EPISODE) != 2) {
            charge(0x04E540, 2 + 44);
            tile = rd16(0x04E6AA + frame) | (kind == 4 ? 0x9000 : 0x8000);
            charge(kind == 4 ? 0x04E552 : 0x04E55A, (kind == 4 ? 2 : 0) + 18);
        } else {
            static const uint16_t Colour5[3] = {0, 1, 4};
            uint32_t i = 0;
            for (; i < 3; i++) {
                charge(i ? 0x04E56C + 8 * i : 0x04E562, i ? 2 + 18 : 44);
                if (kind == Colour5[i])
                    break;
            }
            charge(i < 3 ? 0x04E58C : 0x04E584, i < 3 ? 8 : 2 + 18);
            tile = rd16(0x04E6DA + frame) | (i < 3 ? 0x5000 : 0x6000);
        }
        charge(0x04E590, 28);
        wr16(at, tile);
        return;
    }
    charge(0x04E518, 2 + 22);
    if (shown == 0xFFFF) {
        charge(0x04E5CA, 22);
        wr16(at, 0);
    } else {
        charge(0x04E520, 2 + 10);
        charge(0x04E5D0, 156);
        wr16(at, rd16(0x04E60C + 2u * (rd16(FLOWER_POINTS + f) - 1u)) | 0x8000);
        add16(FLOWER_SHOWN + f, 1);
        if ((int16_t)rd16(FLOWER_SHOWN + f) >= 0x40) {
            charge(0x04E606, 2 + 12);
            wr16(FLOWER_SHOWN + f, 0xFFFF);
        }
        charge(0x04E60A, 10);
    }
}

/* $4E2A0: the flowers, up to 16. The clock is seen to with each one, but only the
   first can find it due. The original's return for a round without any is left out:
   its table has 16 for all of them. */
static void flowers_step(void)
{
    charge(0x04E2A0, 26);
    if (!rd16(FLOWERS_ON)) {
        charge(0x04E2AA, 2 + 20);
        add16(FLOWERS_ON, 1);
    }
    charge(0x04E2B0, 114);
    wr16(FLOWER_AT, 0);
    uint32_t round = (uint32_t)(rd16(ROUND) - 1);
    uint16_t kind = rd16(0x04E62A + 2 * round);
    uint32_t left = rd16(0x04E66A + 2 * round);
    charge(0x04E2DE, 12);
    for (uint32_t f = 0;; f += 2) {
        uint32_t at = rd32(FLOWERS + 2 * f);
        charge(0x04E2E4, 36);
        if (at == 0xFFFFFFFF) {
            charge(0x04E2F0, 2 + 10);
            break;
        }
        bool two = rd16(EPISODE) == 2, due = rd16(FLOWERS_CLOCK) & (two ? 8 : 0x20);
        charge(0x04E2F4, 46);
        charge(two ? 0x04E312 : 0x04E306, (two ? 0 : 2) + 18);
        if (due) {
            if (!two)
                charge(0x04E30E, 2 + 10);
            charge(0x04E31A, (two ? 2 : 0) + 70);
            wr16(FLOWERS_CLOCK, 0);
            add16(FLOWERS_FRAME, 1);
            if ((int16_t)rd16(FLOWERS_FRAME) >= 4) {
                charge(0x04E334, 2 + 20);
                wr16(FLOWERS_FRAME, 0);
            }
        }
        charge(0x04E33C, 58);
        uint16_t by = rd16(FLOWERS_PICKED + f);
        if (by) {
            charge(0x04E352, 2 + 22);
            wr16(FLOWERS_PICKED + f, 0);
            bool shown = rd16(FLOWER_SHOWN + f);
            if (by == 2)
                charge(0x04E35A, 2 + 54);
            if (by == 2 && !shown)
                flower_picked(1, f);
            else {
                charge(0x04E430, 54);
                if (!shown)
                    flower_picked(0, f);
            }
        }
        flower_draw(at, f, kind);
        charge(0x04E596, 34);
        add16(FLOWER_AT, 2);
        if (!--left)
            break;
        charge(0x04E5A2, 2 + 18);
    }
    charge(0x04E5A8, 36);
    add16(FLOWERS_CLOCK, 1);
}

/* Hides as many sprites from s as there are at left. */
static void hide(uint32_t blk, uint32_t s, uint32_t left)
{
    for (;; s += 16) {
        charge(blk, 26);
        if (!rd16(left))
            return;
        charge(blk + 0x0A, 2 + 94);
        wr32(s, 0);
        wr32(s + 4, 0);
        wr32(s + 8, 0x180);
        wr32(s + 12, 0x1800000);
        add16(left, 0xFFFF);
    }
}

static void copy_longs(uint32_t entry, uint32_t from, uint32_t to, uint32_t n)
{
    charge(entry, 24);
    for (uint32_t i = 0; i < n; i++) {
        charge(entry + 0x0C, 48);
        wr32(to + 4 * i, rd32(from + 4 * i));
    }
    charge(entry + 0x18, -2 + 16);
}

/* What a special round has in place of the flowers: episode 1's bosses, episode 2's tank, alarms,
   robots and brain, and in either the orbs of the last one. */
static void special_step(uint16_t special)
{
    charge(0x04B972, 2 + 54);
    if (rd16(EPISODE) == 2) {
        charge(0x04B9B6, 80);
        if (special == 0x10)
            tank_step();
        else if (special == 0x11)
            alarms_step();
        else if (special == 0x12)
            robots_step();
        else if (special == 0x13)
            brain_step();
        else
            orbs_step();
        charge(0x04B9CE, 10);
        return;
    }
    charge(0x04B98A, 2 + 46);
    if (special == 0x14) {
        charge(0x04B99E, 2 + 20);
        orbs_step();
        charge(0x04B9A4, 10);
        return;
    }
    charge(0x04B9A8, 48);
    static void (*const Boss[7])(void) = {boss1_step, boss2_step, boss3_step, boss4_step,
                                          boss5_step, boss6_step, boss7_step};
    Boss[special - 1]();
    charge(0x04B9B2, 10);
}

/* $4B968 */
void objects_step(void)
{
    uint16_t special = rd16(SPECIAL_ROUND);
    charge(0x04B968, 26);
    if (special)
        special_step(special);
    else {
        charge(0x04BA02, 18);
        flowers_step();
    }
    charge(0x04BA06, 72);
    for (uint32_t a = OBJECT_COUNTS; a <= OBJECTS_GONE; a += 2) {
        charge(0x04BA22, 28);
        wr16(a, 0);
    }
    charge(0x04BA28, -2 + 26);
    if (rd16(DROP_BY))
        drop();

    charge(0x04BB9C, 106);
    wr32(SPECIAL_NEXT, PART_SPRITES);
    wr32(PLANE_NEXT, PLANE_SPRITES);
    uint32_t i = 0, s = OBJECT_SPRITES;
    unsigned extra = 2;
    if (special == 0x13) { /* its own objects have the last slots' sprites */
        static const uint32_t Blk[4] = {0x04BBC6, 0x04BBE8, 0x04BC0A, 0x04BC2C};
        uint32_t n = 0;
        for (;; n++) {
            charge(Blk[n], 2 + (n == 3 ? 56 : 86));
            wr32(SPECIAL_NEXT, 0x0F8390 - 0x50 * n);
            i = 5 * n;
            wr16(SPECIAL_DRAWN, (uint16_t)i);
            if (n == 3 || rd16(SPECIAL_SHARE) == 3 - n)
                break;
        }
    }
    for (bool more = true; more;) {
        uint32_t a = object(i);
        bool on = rd16(a);
        charge(0x04BC42, 58);
        if (on) {
            charge(0x04BDB2, 88);
            s = object_step(a, s);
            charge(0x04BDBC, 70);
        }
        charge(0x04BC54, (on ? 0 : 2) + 34);
        i++;
        if (special == 0x13) {
            uint32_t share = rd16(SPECIAL_SHARE); /* 0 to 3 */
            for (uint32_t n = 0; n <= share; n++)
                charge(0x04BC62 + 12 * n, 2 + 30);
            charge(0x04BC96 + 10 * share, 18);
            more = i != 20 - 5 * share;
            if (!more) {
                charge(0x04BC9C + 10 * share, -2 + 10);
                extra = 0;
            }
            continue;
        }
        charge(0x04BCBE, 18);
        more = i < OBJECT_COUNT;
    }
    charge(0x04BCC6, extra + 24);
    if (s >= MOVER_SPRITES) {
        charge(0x04BCD0, 2 + 12);
        s = 0x0F81C0;
    }
    charge(0x04BCD6, 4);
    hide(0x04BCD8, s, OBJECTS_GONE);
    charge(0x04BD02, 30);
    charge(0x04BD0E, (special == 0x13 ? 2 : 0) + 58);
    s = rd32(SPECIAL_NEXT);
    if (s >= 0x0F83A0) {
        charge(0x04BD22, 2 + 12);
        s = 0x0F8390;
    }
    charge(0x04BD28, 4);
    hide(0x04BD2A, s, SPECIAL_GONE);
    charge(0x04BD54, 58);
    s = rd32(PLANE_NEXT);
    if (s >= 0x0F8480) {
        charge(0x04BD68, 2 + 12);
        s = 0x0F8470;
    }
    charge(0x04BD6E, 4);
    hide(0x04BD70, s, PLANES_GONE);
    charge(0x04BD9A, 18);
    copy_longs(0x04F578, OBJECT_SPRITES, SPRITES_WERE, 80);
    charge(0x04BD9E, 18);
    copy_longs(0x04F5AC, MOVER_SPRITES, 0x0F5BF0, 24);
    charge(0x04BDA2, 26);
    if (special) {
        charge(0x04BDAC, 2 + 18);
        copy_longs(0x04F592, PART_SPRITES, PART_SPRITES_WERE, 80);
    }
    charge(0x04BDB0, 16);
}
