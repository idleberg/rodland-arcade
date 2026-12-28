/* What episode 1's special rounds have in place of the flowers: their bosses and what comes out
   of them. Episode 2's are in bosses2.c. Charges as in game.c. */
#include "actors.h"
#include "game.h"

/* What the original has for every special round, or for several. The branches that
   only the other episode's take aren't here yet, only the tests on the way. */
static bool first(void) { return rd16(SPECIAL_ROUND) == 1; }
static bool second(void) { return rd16(SPECIAL_ROUND) == 2; }
static bool sixth(void) { return rd16(SPECIAL_ROUND) == 6; }
static bool seventh(void) { return rd16(SPECIAL_ROUND) == 7; }

#define SPAWN_DUE 0x0F5C92u /* one is to come out */
#define SPAWN_COUNT 0x0F5C90u
#define SPAWN_HIT 0x0F5C96u   /* 1 or 2 for the player who has it */
#define SPAWN_PROBE 0x0F5C98u /* a sprite of its own, to look for the ground with */
#define SPAWN_X 0x0F592Au
#define SPAWN_Y 0x0F592Cu
#define BALL_ON 0x0F5D24u /* one of those that turn into a ball, or a ricochet, is out */
#define WAY_OFF 0x0F5940u /* as TOUCHED for the sides, but out of sight */

#define BLOW 0x0F594Au /* the last one, as in SPECIAL_HIT */
#define BOSS_ON 0x0F5CBCu
#define BOSS_BEATEN 0x0F6014u
#define BOSS_BEATEN_TOO 0x0F3054u
#define END_STEP 0x0F6012u  /* from 1 once it's beaten; 4 waits for one last spawn to go */
#define END_TICKS 0x0F5926u /* a long, in BLAST_SPOTS */

#define SHAPE 0x0F5C86u /* of four, how the boss's time goes: it spawns in every other one */
#define SHAPE_ON 0x0F5C84u
#define SHAPE_LEN 0x0F5C8Au
#define SHAPE_NEXT 0x0F5C8Cu /* which of the times to spawn at */
#define SHAPE_CLOCK 0x0F5C8Eu
#define SPAWNED 0x0F5C82u

/* The first boss: six parts, two to a floor, on layer 2, which goes up and down. */
#define PART_COUNT 6u
#define PARTS 0x0F5CD4u /* of 10 bytes: */
#define PART_ON 0x0     /* 0 once it's gone */
#define PART_DOING 0x2
#define PART_CLOCK 0x4
#define PART_DAMAGE 0x0F5CBEu /* a word a part; 8 are enough */
#define PART_NOW 0x0F5CD0u    /* the one to draw this tick */
#define PART_LIT 0x0F5D10u    /* 1: in the blow's colours. For the last two forms: boss6_flashes */
#define PART_STRUCK 0x0F5D12u /* the last one with a blow from an object */
#define PART_GONE 0x0F5D1Au   /* 1: one is, since boss_rests last looked */
#define PARTS_LEFT 0x0F5D18u
#define BOSS_LATE 0x0F5D14u /* 1 once it has all its parts again, 2 once they've all gone */
#define BOSS_TICKS 0x0F5D16u
#define BOSS_MOVE 0x0F5CD2u /* 1 down, 2 up, 0 at a stop; and $10 if it went up last */
#define BOSS_RESTED 0x0F5C78u
#define BOSS_MOVED 0x0F5C7Au
#define HURRY 0x0F5924u

enum part_doing { SHUT, OPEN, HURT, BREAKING };

static uint32_t part(uint32_t i) { return PARTS + 10 * i; }

static void part_does(uint32_t b, enum part_doing doing)
{
    wr16(b + PART_DOING, (uint16_t)doing);
    wr16(b + PART_CLOCK, 0);
}

/* Points for player p, in a copy of $5031C's code for them: blk is where that tests if a
   game is on. */
static void points(uint32_t blk, uint32_t p, uint32_t n)
{
    if (!rd16(GAME_ACTIVE))
        return;
    charge(blk, 2 + 68);
    score_add(blk, P1_SCORE + 4 * p, n);
}

/* $5031C: points for whose blow it was. Or from $50310, which sets the 100. */
static void blow_points(uint32_t entry, uint16_t blow, uint32_t n)
{
    uint32_t p = (blow & 0xFF00) == 0x200, blk = p ? 0x050398 : 0x050328;
    charge(entry, entry == 0x050310 ? 54 : 26);
    charge(blk, (p ? 0 : 2) + 58);
    points(blk + 0x0E, p, n);
    charge(blk + 0x6A, 52);
}

/* $4F09A, and $582FC for what bursts out in the seventh round: to is 1 past one side of a frame,
   and 2 past its top or its bottom. */
static void touch_frame(uint32_t entry, uint32_t a, uint32_t to)
{
    static const int16_t Frame[2][4] = {{-8, 0x100, -0x20, 0x100}, {4, 0xF4, 4, 0xE0}};
    const int16_t *edge = Frame[entry == 0x0582FC];
    int16_t x = (int16_t)rd16(a + O_X), y = (int16_t)rd16(a + O_Y);
    unsigned at = 0;
    charge(entry, 110);
    if (x < edge[0])
        at = 1;
    else {
        charge(entry + 0x16, 2 + 26);
        if (x >= edge[1])
            at = 1;
        else {
            charge(entry + 0x20, 2 + 26);
            if (y < edge[2])
                at = 2;
            else {
                charge(entry + 0x2A, 2 + 26);
                if (y >= edge[3])
                    at = 2;
                else
                    charge(entry + 0x34, 2 + 10);
            }
        }
    }
    if (at)
        charge(entry + (at == 1 ? 0x38 : 0x44), at == 1 ? 30 : 20);
    wr16(to, (uint16_t)at);
    charge(entry + 0x4C, 84);
}

/* $51B0C: SPAWN_HIT, by what its sprite of the last tick touched. The original's check
   that it's there at all is left out. */
static void touch_spawn(uint32_t a)
{
    uint16_t n = rd16(a), by = 0;
    charge(0x051B0C, 134);
    charge(0x051B22, 22);
    if (n != 0xFFFF) {
        charge(0x051B2A, 2 + 72);
        uint16_t hit = rd16(PART_SPRITES_WERE + (uint32_t)(int16_t)((n - 1) << 4) + HIT);
        if (hit) {
            charge(0x051B42, 2 + 26);
            if (hit == 0x8021)
                by = 1;
            else {
                charge(0x051B4C, 2 + 26);
                if (hit == 0x8041)
                    by = 2;
                else
                    charge(0x051B56, 2 + 10);
            }
            if (by)
                charge(by == 1 ? 0x051B5A : 0x051B66, 30);
        }
    }
    wr16(SPAWN_HIT, by);
    charge(0x051B72, 116);
}

/* A spawn's sprite, which touches nothing at the round's end. */
static void spawn_look(uint32_t blk, uint32_t s)
{
    charge(blk, 66);
    wr16(s + TYPE, 0x8061);
    wr32(s + BOXES, 0x020834);
    if (rd16(END_STEP) == 4) {
        charge(blk + 0x18, 2 + 12);
        wr16(s + TYPE, 0);
    }
}

/* Whether it's one that turns into a ball, or a ricochet, once a player has it. */
static bool is_ball(uint32_t a) { return rd16(a + O_TICKS) == 1; }

/* That one has colours of its own. blk is where the original tests for it. $50FA6 doesn't
   look at the round here. */
static void spawn_colours(uint32_t blk, uint32_t a, uint32_t s)
{
    uint16_t colours = is_ball(a) ? 0xF : 4;
    if (is_ball(a))
        charge(blk + 0x0A, 2 + 26);
    else if (blk == 0x050FD4)
        charge(blk + 0x14, 16);
    else {
        charge(blk + 0x14, 30);
        charge(blk + (sixth() ? 0x20 : 0x2A), sixth() ? 2 + 26 : 16);
        if (sixth())
            colours = 5;
    }
    wr16(s + FLAGS, colours);
}

/* What it moves by, from blk. */
static uint32_t spawn_heading(uint32_t blk, uint32_t a, uint32_t s)
{
    uint32_t d = rd32(a + O_DX);
    charge(blk, 42);
    if (rd16(a + O_WHO) != 3)
        return d;
    charge(blk + 0x0E, 2 + 26);
    wr16(s + FLAGS, rd16(s + FLAGS) | 0x40);
    return (uint32_t)-(int32_t)d;
}

/* On the ground: on top of the tile that at is in. */
static void spawn_land(uint32_t a, uint32_t s, uint32_t at)
{
    uint16_t y = (uint16_t)((rd16(at + Y) & 0xF0) + 1);
    wr16(s + Y, y);
    wr16(a + O_Y, y);
}

/* The original's tests from blk for the round, for what isn't a ball, and then its code for
   that, which charges c. Returns which of the first three it is, from 0, or 3 for the sixth. */
static uint32_t which_round(uint32_t blk, unsigned c)
{
    static const uint8_t At[4] = {0x2E, 0x38, 0x24, 0x42};
    uint32_t n = sixth() ? 3 : rd16(SPECIAL_ROUND) - 1u;
    charge(blk, 30);
    if (n < 3)
        charge(blk + 0x0C, 2 + 30);
    if (n == 1 || n == 2)
        charge(blk + 0x18, 2 + 30);
    charge(blk + At[n], (n == 2 ? 2 : 0) + c);
    return n;
}

/* Its tile while it isn't walking. test is where the original looks for the ball. */
static void spawn_tile(uint32_t test, uint32_t a, uint32_t s)
{
    static const uint16_t Tile[4] = {0x7FA, 0x7FC, 0x681, 0x320};
    if (is_ball(a)) {
        charge(test + 0x0A, 2 + 26);
        wr16(s + TILE, 0x296);
        return;
    }
    wr16(s + TILE, Tile[which_round(test + 0x14, 26)]);
}

/* How $50FA6, $51260, $515DA and $541D0 end: a spawn that's out of sight leaves, and one that a
   player has goes in a puff. */
static const struct spawn_end {
    uint32_t off;
    unsigned off_c;
    uint32_t hit, puff;
    unsigned puff_c;
    uint32_t points, done;
    unsigned done_c;
    uint32_t next, end;
} Fall = {0x0510EA, 98, 0x05112A, 0x051134, 2 + 102, 0x05115A, 0x05124A, 20, 0x051250, 0x05125A},
  Hop = {0x05144A, 98, 0x05149A, 0x0514A2, -2 + 102, 0x0514C8, 0x0515B8, 30, 0x05148A, 0x051494},
  Walk = {0x0517D8, 114, 0x051834, 0x05183E, 2 + 86, 0x05185E, 0x05194E, 20, 0x051954, 0x05195E},
  Arc = {0x0543EE, 98, 0x05443E, 0x054446, -2 + 102, 0x05446C, 0x05455C, 30, 0x05442E, 0x054438};

static void spawn_end(const struct spawn_end *e, uint32_t a, uint32_t s)
{
    touch_frame(0x04F09A, a, WAY_OFF);
    charge(e->off, 26);
    if (rd16(WAY_OFF)) {
        charge(e->off + 0x0A, 2 + 26);
        if (is_ball(a)) {
            charge(e->off + 0x14, 2 + 20);
            wr16(BALL_ON, 0);
        }
        charge(e->off + 0x1A, 18);
        object_leave(a, s);
        charge(e->off + 0x1E, e->off_c);
        start_over(a);
        add16(SPECIAL_GONE, 1);
        add16(SPECIAL_DRAWN, 0xFFFF);
        if (e == &Walk) {
            charge(0x05181E, 2 + 30);
            if (rd16(END_STEP) == 4) {
                charge(0x05182A, 2 + 30);
                add16(END_STEP, 1);
            }
        }
        charge(e->end, 116);
        return;
    }
    charge(e->hit, 26);
    if (rd16(SPAWN_HIT)) {
        uint32_t p = rd16(SPAWN_HIT) == 2, blk = e->points + 0x78 * p;
        charge(e->puff, e->puff_c);
        wr32(a + O_STEP, 0x051964);
        wr16(a + O_N, 0);
        if (e != &Walk) /* whose puff is shorter */
            wr16(a + O_CLOCK, 0);
        wr16(a + O_FRAME, 0);
        charge(blk, (p ? 0 : 2) + 70);
        points(blk + 0x14, p, 0x100);
        charge(blk + 0x70, 46);
        charge(e->done, e->done_c);
        wr16(SPAWN_HIT, 0);
    }
    charge(e->next, 36);
    add32(SPECIAL_NEXT, 16);
    charge(e->end, 116);
}

/* What each of a spawn's steps starts with. Returns its sprite. */
static uint32_t spawn_start(uint32_t entry, unsigned c)
{
    charge(entry, c);
    add16(SPECIAL_DRAWN, 1);
    return rd32(SPECIAL_NEXT);
}

/* $50FA6: straight down, to the ground. In the sixth round it's thrown, and spins. */
static void fall_step(uint32_t a)
{
    uint32_t s = spawn_start(0x050FA6, 154);
    touch_spawn(a);
    spawn_look(0x050FBA, s);
    charge(0x050FD4, 26);
    spawn_colours(0x050FD4, a, s);
    charge(0x050FEE, 26);
    if (rd16(a + O_WHO) == 3) {
        charge(0x050FF8, 2 + 20);
        wr16(s + FLAGS, rd16(s + FLAGS) | 0x40);
    }
    charge(0x050FFE, 30);
    if (sixth()) {
        charge(0x05100A, 2 + 90);
        add32(a + O_Y, rd32(a + O_DY));
        add32(a + O_X, rd32(a + O_DX));
    } else {
        charge(0x05101E, 56);
        wr32(a + O_DY, 0x20000);
        add32(a + O_Y, 0x20000);
    }
    charge(0x05102E, 72);
    place(a, s);
    bool ground = ground_find(s, false) & 1;
    charge(0x051046, 20);
    if (ground) {
        charge(0x05104E, 2 + 72);
        spawn_land(a, s, s);
        wr32(a + O_STEP, 0x051260);
    }
    charge(0x051068, 26);
    if (is_ball(a)) { /* the original doesn't note which sprite this is */
        charge(0x051072, 2 + 26);
        wr16(s + TILE, 0x296);
    } else {
        charge(0x05107C, 30);
        if (!first())
            charge(0x051088, 2 + 30);
        if (sixth()) {
            bool turned = (rd16(SHAPE_CLOCK) & 15) >= 8;
            charge(0x0510B4, 58);
            wr16(s + FLAGS, 5);
            charge(turned ? 0x0510D6 : 0x0510CC, turned ? 16 : 2 + 26);
            wr16(s + TILE, turned ? 0x31F : 0x31E);
            charge(0x0510DC, 30);
        } else {
            charge(first() ? 0x0510A4 : 0x051094, (first() ? 0 : 2) + 46);
            wr16(s + TILE, first() ? 0x7FA : 0x681);
        }
        wr16(a, rd16(SPECIAL_DRAWN));
    }
    charge(0x0510E6, 18);
    spawn_end(&Fall, a, s);
}

/* $51260: a hop, along half a turn of the cosine table, and on down from there. Where it
   lands it walks, or hops again once the boss is late. */
static void hop_step(uint32_t a)
{
    uint32_t s = spawn_start(0x051260, 178);
    wr32(a + O_DX, 0xFFFF5000);
    touch_spawn(a);
    spawn_look(0x05127C, s);
    charge(0x051296, 26);
    spawn_colours(0x051296, a, s);
    uint32_t d = spawn_heading(0x0512C6, a, s);
    charge(0x0512DC, 54);
    add32(a + O_X, d);
    wr16(s + X, rd16(a + O_X));

    charge(0x0512EA, 186);
    uint16_t angle = rd16(a + O_N) & 0xFF, i = (uint16_t)(angle - 0x40);
    if (angle < 0x40) {
        charge(0x051312, -2 + 4);
        i = 0x40 - angle;
    }
    charge(0x051314, 18); /* and the turn's last quarter, which it never comes to */
    charge(0x051322, 100);
    if (!sixth())
        charge(0x05133A, 2 + 30);
    bool late = rd16(BOSS_LATE), high = sixth() || (late && first());
    if (first())
        charge(0x051346, 2 + 26);
    charge(high ? 0x051350 : 0x051356, high ? (first() ? 2 : 0) + 28 : 16);
    uint32_t up = (0u - rd32(0x002F10 + 4u * i)) << (high ? 5 : 4);
    charge(0x051358, 82);
    wr16(s + Y, (uint16_t)((up >> 16) + rd16(a + O_Y)) & 0xFF);
    bool down = (int16_t)rd16(a + O_N) >= 0x80;
    if (!down) {
        charge(0x051374, 2 + 42);
        add16(a + O_N, 4);
        down = (int16_t)rd16(a + O_N) >= 0x80;
        if (down) {
            charge(0x051382, 2 + 16);
            wr16(a + O_N, 0x80);
        }
    }
    if (down) {
        charge(0x051388, 48);
        bool ground = ground_find(s, false) & 1;
        charge(0x051398, 40);
        if (ground) {
            charge(0x0513A4, 2 + 90);
            wr16(a + O_N, 0);
            spawn_land(a, s, s);
            if (!late) {
                charge(0x0513C6, 2 + 24);
                wr32(a + O_STEP, 0x0515DA);
            }
        }
        charge(0x0513CE, 26);
        if ((int16_t)rd16(a + O_N) >= 0x81) {
            charge(0x0515C2, 82);
            add32(a + O_Y, 0x20000);
            wr16(a + O_Y, rd16(a + O_Y) & 0xFF);
            wr16(s + Y, rd16(a + O_Y));
        } else {
            charge(0x0513D8, 2 + 16);
            add16(a + O_N, 1);
        }
    }
    charge(0x0513DC, 26);
    spawn_tile(0x0513DC, a, s);
    charge(0x05143C, 114);
    wr16(a, rd16(SPECIAL_DRAWN));
    spawn_end(&Hop, a, s);
}

/* $515DA: along the ground, and down where there's none. */
static void walk_step(uint32_t a)
{
    uint32_t s = spawn_start(0x0515DA, 154);
    touch_spawn(a);
    spawn_look(0x0515EE, s);
    charge(0x051608, 74);
    wr32(a + O_DX, 0xFFFF5000);
    wr32(a + O_DY, 0x20000);
    spawn_colours(0x051618, a, s);
    uint32_t d = spawn_heading(0x051648, a, s);
    charge(0x05165E, 120);
    add32(a + O_Y, rd32(a + O_DY));
    place(a, SPAWN_PROBE);
    bool ground = ground_find(SPAWN_PROBE, false) & 1;
    charge(0x051682, 20);
    if (ground) {
        charge(0x05168A, 2 + 102);
        spawn_land(a, s, SPAWN_PROBE);
        add32(a + O_X, d);
        wr16(s + X, rd16(a + O_X));
        charge(0x051716, 46);
        animate(0x051726, a, 8, 4);
        charge(0x051740, 46);
        uint32_t tiles = 0x05175A;
        if (is_ball(a))
            charge(0x051750, 2 + 32);
        else {
            static const uint32_t Tiles[4] = {0x05176A, 0x051772, 0x051762, 0x05177A};
            tiles = Tiles[which_round(0x051782, 32)];
        }
        wr16(s + TILE, frame_tile(tiles, a));
    } else {
        charge(0x0516AA, 66);
        place(a, s);
        spawn_tile(0x0516B6, a, s);
    }
    charge(0x0517CE, 38);
    wr16(a, rd16(SPECIAL_DRAWN));
    spawn_end(&Walk, a, s);
}

/* $51964: the puff it goes in, and then the ball, the ricochet or the rocket, if it's one that
   turns into it. */
static void spawn_puff_step(uint32_t a)
{
    uint32_t s = spawn_start(0x051964, 262);
    wr32(s + TYPE, 0);
    wr32(s + BOXES, 0);
    place(a, s);
    spawn_colours(0x051996, a, s);
    charge(0x0519C6, 26);
    if (rd16(a + O_WHO) == 3) {
        charge(0x0519D0, 2 + 20);
        wr16(s + FLAGS, rd16(s + FLAGS) | 0x40);
    }
    charge(0x0519D6, 46);
    add16(a + O_CLOCK, 1);
    if ((int16_t)rd16(a + O_CLOCK) < 8) {
        static const uint16_t Tile[4] = {0x7F9, 0x7FD, 0x698, 0x323};
        charge(0x051A9A, 26);
        if (is_ball(a)) {
            charge(0x051AA4, 2 + 26);
            wr16(s + TILE, 0x297);
        } else
            wr16(s + TILE, Tile[which_round(0x051AAE, 26)]);
        charge(0x051AFA, 66);
        add32(SPECIAL_NEXT, 16);
        wr16(a, rd16(SPECIAL_DRAWN));
    } else {
        charge(0x0519E6, 2 + 22);
        if (!rd16(a + O_TICKS)) {
            charge(0x0519EE, 2 + 18);
            object_leave(a, s);
            charge(0x0519F2, 30);
        } else {
            charge(0x0519FC, 62);
            wr16(s + X, 0x180);
            wr16(s + Y, 0x180);
            if (first()) {
                charge(0x051A14, 2 + 82);
                wr32(a + O_STEP, 0x04C5A4);
                wr32(a + O_DX, 0xFFFF0000);
                wr32(a + O_DY, 0);
            } else {
                charge(0x051A30, 30);
                if (second()) {
                    charge(0x051A3C, 2 + 74);
                    wr32(a + O_STEP, 0x04CB16);
                    add16(RICOCHET_DROPS, 1);
                    wr16(BALL_ON, 0);
                } else {
                    charge(0x051A54, 72);
                    wr32(a + O_STEP, 0x051B78);
                    wr32(a + O_DX, 0);
                    wr32(a + O_DY, 0xFFFD0000);
                }
            }
            charge(0x051A6C, 112);
            wr16(a, 0xFFFF);
            start_over(a);
            wr16(a + O_WHO, 0);
        }
        add16(SPECIAL_GONE, 1);
    }
    charge(0x051A94, 116);
}

/* $523F6: the blasts after the one at a, from the same frame. Its own slot and the next
   three have the four around the first of five; and the next slot is the first of the next
   five, back at the first slot after the last. */
static void blast_next(uint32_t a, uint16_t frame)
{
    uint16_t was = rd16(a + O_FRAME);
    uint32_t o = a;
    charge(0x0523F6, 100);
    if (a == object(OBJECT_COUNT - 1)) {
        charge(0x052406, 2 + 28);
        o = OBJECTS - 0x20;
    }
    charge(0x052412, 26);
    if (rd16(o + O_FRAME) != 1) {
        charge(0x05241C, 2 + 16);
        o += 0x20;
    }
    charge(0x052422, 78);
    if (was == 2)
        charge(0x05243E, 2 + 16);
    charge(0x052444, 70);
    if (was != 2)
        charge(0x05245E, 2 + 336);
    for (uint32_t n = was == 2 ? 0 : 1; n < 5; n++, o += 0x20) {
        wr16(o, 0xFFFF);
        wr32(o + O_STEP, 0x05218E);
        start_over(o);
        wr16(o + O_N, (uint16_t)n);
        wr16(o + O_FRAME, frame);
        if (!n)
            break;
    }
    charge(0x0524D6, 92);
}

/* $5218E: one of the blasts a beaten boss goes in, five to each of five places. Returns
   where the next sprite goes. */
static uint32_t end_blast_step(uint32_t a, uint32_t s)
{
    /* by fours of the slots: the original's code for each, with its places and flags */
    static const uint32_t Lot[5] = {0x0521C0, 0x0521FE, 0x05223C, 0x05227A, 0x0522B8};
    uint32_t slot = (a - OBJECTS) / 0x20, lot = Lot[slot / 4];
    charge(0x05218E, 108);
    add16(OBJECTS_DRAWN, 1);
    for (uint32_t l = 0; l < 3 && l < 4 - slot / 4; l++)
        charge(0x0521A2 + 10 * l, 2 + 24);
    charge(lot, (slot < 4 ? 2 : 0) + 116);
    uint32_t n = 2u * rd16(a + O_N);
    wr16(a + O_X, rd16(lot + 0x22 + n));
    wr16(a + O_Y, rd16(lot + 0x2C + n));
    wr16(s + FLAGS, frame_tile(lot + 0x36, a));
    charge(0x05231E, 156);
    wr16(s + TILE, frame_tile(0x0522F6 + 4 * n, a));
    place(a, s);
    add16(a + O_CLOCK, 1);
    if (rd16(a + O_CLOCK) & 8) {
        charge(0x05234E, 2 + 58);
        wr16(a + O_CLOCK, 0);
        add16(a + O_FRAME, 1);
        uint16_t frame = rd16(a + O_FRAME);
        bool more = frame == 1;
        if (!more) {
            charge(0x052362, 2 + 26);
            if (frame == 2) {
                wr16(SOUND_REQUEST, 0x225);
                charge(0x05236C, 2 + 44);
                for (uint32_t l = 4; l-- && slot != 4 * l + 7;)
                    charge(0x05237E + 10 * (3 - l), 2 + 24);
                more = slot % 4 == 3;
                if (more)
                    charge(0x0523A6, (slot == 3 ? 2 : 0) + 14);
            }
        } else
            charge(0x0523AC, 12);
        if (more) {
            charge(0x0523B0, 24);
            if (slot == OBJECT_COUNT - 1) {
                charge(0x0523BA, 2 + 38);
                more = (int32_t)rd32(END_TICKS) <= 0xA0;
            }
            if (more) {
                charge(0x0523C8, (slot == OBJECT_COUNT - 1 ? 2 : 0) + 18);
                blast_next(a, frame == 1);
            }
        }
        charge(0x0523CC, 26);
        if ((int16_t)rd16(a + O_FRAME) >= 4) {
            charge(0x0523D6, 2 + 42);
            wr16(a, 0);
            add16(OBJECTS_GONE, 1);
            charge(0x0523F0, 84);
            return s;
        }
    }
    charge(0x0523E4, 36);
    wr16(a, rd16(OBJECTS_DRAWN));
    charge(0x0523F0, 84);
    return s + 16;
}

static void boss2_leaves(void); /* the second boss's own */
static void boss2_spawn(uint32_t a);

/* $51FB2: the boss leaves, up and out of sight. */
static void boss_leaves(void)
{
    charge(0x051FB2, 30);
    if (second()) {
        boss2_leaves();
        return;
    }
    charge(0x051FBE, 2 + 90);
    add32(BOSS_Y, 0x10000);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    if (rd16(BOSS_Y) == 0xF0) {
        charge(0x051FDC, 2 + 18);
        objects_hide_2();
        charge(0x051FE0, 18);
        objects_hide_1();
        charge(0x051FE4, 30);
        add16(END_STEP, 1);
    }
}

/* $51F82: what comes once a boss is beaten: blasts, then one last spawn, and the round is
   over when it's gone. The other rounds start a step earlier, with their boss leaving, and
   the second has no last spawn. */
static void boss_end_step(void)
{
    uint32_t a = object(0);
    charge(0x051F82, 160);
    switch (rd16(END_STEP)) {
    case 0:
        boss_leaves();
        charge(0x052086, 116);
        break;
    case 1:
        charge(0x05208C, 206);
        wr16(BOSS_LATE, 0);
        wr16(a, 0xFFFF);
        wr32(a + O_STEP, 0x05218E);
        start_over(a);
        wr32(END_TICKS, 0);
        add16(END_STEP, 1);
        if (rd16(SPECIAL_TIME)) { /* in time, which the original does nothing with */
            charge(0x0520D6, 2 + 34);
            charge(0x0520E4, (rd16(PLAYER_SPRITES + TILE) ? 2 : 0) + 34);
            charge(0x0520F2, (rd16(PLAYER_SPRITES + 0x10 + TILE) ? 2 : 0) + 116);
        } else
            charge(0x0520F2, 116);
        break;
    case 2:
        charge(0x0520F8, 66);
        add32(END_TICKS, 1);
        if ((int32_t)rd32(END_TICKS) >= 0xC0) {
            charge(0x05210C, 2 + 50);
            add16(END_STEP, 1);
            if (second()) {
                charge(0x05211C, -2 + 40);
                add16(END_STEP, 2);
            }
            charge(second() ? 0x052128 : 0x0520F2, 116);
        } else
            charge(0x052128, 116);
        break;
    case 3:
        charge(0x05212E, 162);
        wr16(a, 0xFFFF);
        wr16(a + O_X, 0x80);
        wr16(a + O_Y, 0x10);
        wr32(a + O_STEP, 0x050FA6);
        wr32(a + O_DX, 0);
        wr32(a + O_DY, 0x20000);
        object_clear(a);
        charge(0x052162, 152);
        wr16(a + O_WHO, 3);
        add16(END_STEP, 1);
        break;
    case 4:
        charge(0x052174, 116);
        break;
    default:
        charge(0x05217A, 40);
        wr16(SPECIAL_OVER, 1);
        clear_scroll2();
        charge(0x052188, 116);
    }
}

static void spawn_place(void); /* the first boss's own */
static void boss6_throws(uint32_t a);
static void boss7_pieces(uint32_t a);

/* $50822: a spawn, from the middle of the boss, that falls. It's to go to a player, each in
   turn, or to the other one if that one isn't there. With neither there the original looks for
   them forever, and so does this, but the round is over before that comes up. */
static void spawn_drop(uint32_t a)
{
    charge(0x0506C2, 30);
    charge(0x0507B0, 30);
    charge(0x0507F4, 30);
    charge(0x050822, 142);
    wr16(a, 0xFFFF);
    wr16(a + O_X, (uint16_t)(0x78 - rd16(BOSS_X)) & 0xFF);
    wr16(a + O_Y, (uint16_t)(0xA0 - rd16(BOSS_Y)) & 0xFF);
    wr32(a + O_STEP, 0x050FA6);
    wr32(a + O_DX, 0);
    wr32(a + O_DY, 0x20000);
    object_clear(a);
    charge(0x05084C, 54);
    add16(SPAWN_COUNT, 1);
    uint32_t p = ~rd16(SPAWN_COUNT) & 1;
    charge(p ? 0x050860 : 0x050890, (p ? 2 : 0) + 30);
    charge(p ? 0x05086C : 0x05089C, 2 + 34);
    while (!rd16(player(p) + TILE)) {
        p ^= 1;
        if (!p)
            charge(0x050890, 30);
        charge(p ? 0x05086C : 0x05089C, (p ? 0 : 2) + 34);
    }
    charge(p ? 0x05087A : 0x0508A8, p ? 2 + 34 : -2 + 58);
    bool left = (int16_t)rd16(a + O_X) >= (int16_t)rd16(player(p) + X);
    charge(!left ? 0x0508C8 : p ? 0x050886 : 0x0508BE, left ? 2 + 26 : 16);
    wr16(a + O_WHO, left ? 4 : 3);
}

/* $5061A: a spawn, in the first free slot. */
static void spawn(void)
{
    charge(0x05061A, 30);
    if (!sixth()) /* the last two clear it themselves, after their last one */
        charge(0x050626, 2 + 30);
    if (!sixth() && !seventh()) {
        charge(0x050632, 2 + 20);
        wr16(SPAWN_DUE, 0);
    }
    charge(0x050638, 166);
    uint32_t i = 0;
    for (;;) {
        charge(0x05065A, 58);
        if (!rd16(object(i)))
            break;
        charge(0x05066C, 2 + 22);
        if (i == OBJECT_COUNT - 1) {
            charge(0x050674, -2 + 10);
            break;
        }
        i++;
    }
    uint32_t a = object(i);
    if (!rd16(a)) {
        charge(0x050678, 30);
        if (second())
            boss2_spawn(a);
        else if (sixth())
            boss6_throws(a);
        else if (seventh())
            boss7_pieces(a);
        else if (!first())
            spawn_drop(a);
        else {
            charge(0x050684, 2 + 18);
            spawn_place();
            charge(0x050688, 174);
            wr16(a, 0xFFFF);
            wr16(a + O_X, rd16(SPAWN_X));
            wr16(a + O_Y, rd16(SPAWN_Y));
            wr32(a + O_STEP, 0x051260);
            wr32(a + O_DX, 0);
            wr32(a + O_DY, 0x20000);
            object_clear(a);
            charge(0x0506BE, 10);
            charge(0x05084C, 54);
            add16(SPAWN_COUNT, 1);
            bool left = rd16(SPAWN_COUNT) & 1;
            charge(left ? 0x050890 : 0x050860, (left ? 0 : 2) + 30);
            charge(left ? 0x0508BE : 0x0508C8, left ? 26 : 16);
            wr16(a + O_WHO, left ? 4 : 3);
        }
    }
    /* with every slot taken, the last one's object may still turn into a ball or the like */
    charge(0x0508CE, 44);
    wr16(a + O_TICKS, 0);
    uint16_t n = game_random(10);
    charge(0x0508DE, 30);
    bool ball;
    if (second()) { /* one at a time. The original looks at n, but goes on whatever it is */
        charge(0x0508EA, 2 + 26);
        ball = !rd16(BALL_ON);
        if (ball) {
            charge(0x0508F4, 2 + 30);
            ball = (int16_t)rd16(RICOCHET_DROPS) < 1;
        }
        if (ball)
            charge(0x050900, 2 + 18);
    } else {
        charge(0x050908, 18);
        if (n)
            charge(0x050910, 2 + 18);
        ball = !n || n == 7;
        if (!ball)
            charge(0x050918, 2 + 10);
    }
    if (ball) {
        charge(0x05091C, 46);
        wr16(a + O_TICKS, 1);
        wr16(BALL_ON, 1);
    }
    charge(0x05092E, 116);
}

/* The first boss's own. */

/* $50F4C: which of the boss's floors a player is by, from the top, or 3 below them all. */
static uint16_t player_floor(uint32_t p)
{
    static const int16_t Below[3] = {0x50, 0x80, 0xB0};
    uint32_t blk = p ? 0x050F8A : 0x050F60;
    int16_t y = (int16_t)rd16(PLAYER_SPRITES + 0x10 * p + Y);
    uint16_t n = 0;
    charge(p ? 0x050F7A : 0x050F4C, p ? 38 : 46);
    for (; n < 3 && y >= Below[n]; n++)
        charge(blk + 12 * n, 2 + (n == 2 ? 4 : 30));
    return n;
}

/* $50C94: where the next spawn comes out: by a player, from the part that's there, which
   opens, on each side in turn. Or far off, with no such part. */
static void spawn_place(void)
{
    /* the scroll at each of the boss's stops; the code that tests for it, and that looks
       for the part; and the first floor with one, and which of the boss's rows that is */
    static const struct {
        uint16_t y;
        uint32_t test, look, next;
        unsigned look_c;
        int next_extra;
        uint8_t floor, row;
    } Stop[6] = {{0, 0x050D40, 0x050D5A, 0x050D68, 30, 2, 0, 0},
                 {0x30, 0x050DD6, 0x050DF2, 0x050E0A, 62, -2, 0, 1},
                 {0x60, 0x050E78, 0x050E94, 0, 94, 0, 0, 2},
                 {0xFD0, 0x050E22, 0x050E3E, 0x050E4C, 30, 2, 1, 0},
                 {0xFA0, 0x050EBE, 0x050EDA, 0x050EE8, 30, 2, 2, 0},
                 {0xF70, 0x050F00, 0x050F1C, 0, 30, 0, 3, 0}};
    charge(0x050C94, 114);
    uint16_t floor = player_floor(0), floor2 = player_floor(1);
    charge(0x050FA4, 16);
    charge(0x050C9C, 18);
    bool left = rd16(SPAWN_COUNT) & 1;
    charge(0x050F2E, 50);
    if (!left)
        charge(0x050F42, 2 + 20);
    wr16(SPAWN_X, left ? 0x20 : 0xD0);
    charge(0x050F4A, 16);

    charge(0x050CA0, 38);
    if (!rd16(player(0) + TILE)) {
        charge(0x050CB0, 2 + 14);
        floor = floor2;
    } else {
        charge(0x050CB6, 38);
        if (rd16(player(1) + TILE)) {
            charge(0x050CC6, 2 + 30);
            if (!(rd16(SPAWN_COUNT) & 2)) {
                charge(0x050CD2, 2 + 4);
                floor = floor2;
            }
        }
    }
    charge(0x050CD4, 64);
    wr16(SPAWN_Y, rd16(0x050CEA + 2u * floor));

    uint32_t i = 0;
    for (; i < 6; i++) {
        charge(0x050CF2 + 12 * i, (i ? 2 : 0) + 30);
        if (rd16(BOSS_Y) == Stop[i].y)
            break;
    }
    if (i == 6) {
        charge(0x050D3A, 2 + 116);
        return;
    }
    charge(Stop[i].test, 18);
    int k = floor - Stop[i].floor;
    bool found = k >= 0 && k + Stop[i].row < 3;
    uint32_t none = Stop[i].test + 8;
    if (found) {
        charge(Stop[i].look, Stop[i].look_c);
        for (int n = 0; n < k; n++)
            charge(Stop[i].next + 0x14u * (unsigned)n, (unsigned)(Stop[i].next_extra + 50));
        uint32_t b = part(2u * (unsigned)(k + Stop[i].row) + !left);
        charge(0x050D92, 30);
        if (!left)
            charge(0x050D9E, 2 + 16);
        charge(0x050DA4, 18);
        found = rd16(b + PART_ON);
        none = 0x050DAA;
        if (found) {
            charge(0x050DBE, 26);
            if (rd16(b + PART_DOING) != BREAKING) {
                charge(0x050DC6, -2 + 42);
                part_does(b, OPEN);
                charge(0x050D3A, 116);
                return;
            }
        }
    }
    charge(none, (found ? 0 : 2) + 50);
    wr16(SPAWN_Y, 0xFFF);
    wr16(SPAWN_X, 0xFFF);
    charge(0x050D3A, 116);
}

/* $5312E: the blows since the last tick, to each part's SPECIAL_HIT, which stays at -1
   once the part breaks. */
static void parts_hit(void)
{
    bool any = false;
    charge(0x05312E, 136);
    for (uint32_t i = 0; i < PART_COUNT; i++) {
        uint32_t b = part(i), at = SPECIAL_HIT + 2 * i, damage = PART_DAMAGE + 2 * i;
        uint16_t blow = rd16(at);
        bool taken = false;
        charge(0x053146, 18);
        if (blow)
            charge(0x05314C, 2 + 22);
        if (blow && blow != 0xFFFF) {
            charge(0x053154, 2 + 62);
            wr16(BLOW, blow);
            wr16(BLOW_LANDED, 1);
            uint16_t doing = rd16(b + PART_DOING);
            if (rd16(b + PART_ON)) {
                charge(0x05316A, 2 + 26);
                if (doing != BREAKING) {
                    charge(0x053174, 2 + 26);
                    taken = true;
                }
            }
            if (taken && doing != HURT) {
                charge(0x05317E, 2 + 50);
                add16(damage, blow & 0xFF);
                if ((int16_t)rd16(damage) >= 8) {
                    charge(0x0531B4, 54);
                    part_does(b, BREAKING);
                    wr16(at, 0xFFFF);
                    taken = false;
                } else {
                    charge(0x05318E, 2 + 26);
                    if (blow & 0xFF00) {
                        charge(0x053198, 2 + 70);
                        part_does(b, HURT);
                        wr16(SOUND_REQUEST, 0x221);
                        charge(0x0532AA, 38);
                        blow_points(0x05031C, blow, 0x100);
                        charge(0x0532B6, 16);
                        charge(0x0531B0, 10);
                    } else {
                        charge(0x053246, 18);
                        charge(0x05324C, 2 + 72);
                        for (uint32_t n = 1; n <= i; n++)
                            charge(0x053268 + 12 * (n - 1), 2 + (n == 5 ? 18 : 28));
                        charge(0x0532A0, 26);
                        wr16(PART_STRUCK, (uint16_t)i);
                    }
                }
            }
            if (taken) {
                charge(0x0531C8, 12);
                wr16(at, 0);
            }
        }
        charge(0x0531CA, 54);
        any |= rd16(b + PART_ON) != 0;
    }
    charge(0x0531DE, 2 + 94);
    if (!any) {
        charge(0x053200, 2 + 166);
        wr16(BOSS_BEATEN, 1);
        wr16(BOSS_BEATEN_TOO, 1);
        wr16(END_STEP, 1);
        for (uint32_t i = 0; i < PART_COUNT; i++)
            wr16(SPECIAL_HIT + 2 * i, 0xFFFF);
        objects_hide_2();
        charge(0x05323C, 18);
        objects_hide_1();
    }
    charge(0x053240, 116);
}

/* $52952: when to spawn. */
static void shape_step(void)
{
    charge(0x052952, 26);
    if (!rd16(SHAPE_ON)) {
        charge(0x05295C, 2 + 40);
        wr16(SPAWN_COUNT, 0);
        add16(SHAPE_ON, 1);
    }
    uint32_t shape = rd16(SHAPE);
    charge(0x052968, 118);
    wr16(SHAPE_LEN, rd16(0x05294A + 2 * shape));
    if (shape & 1)
        charge(0x0529C2, 42);
    else {
        charge(0x05298E, 76);
        if (rd16(0x0529FC + 2u * rd16(SHAPE_NEXT)) != rd16(SHAPE_CLOCK)) {
            charge(0x0529AA, 2 + 16);
            return;
        }
        charge(0x0529AC, 102);
        wr16(SPAWNED, 1);
        wr16(SPAWN_DUE, 1);
        add16(SHAPE_NEXT, 1);
    }
    if (rd16(SHAPE_CLOCK) != rd16(SHAPE_LEN)) {
        charge(0x0529D2, 2 + 16);
        return;
    }
    charge(0x0529D4, 50);
    add16(SHAPE, 1);
    if (rd16(SHAPE) == 4) {
        charge(0x0529E6, 2 + 20);
        wr16(SHAPE, 0);
    }
    charge(0x0529EC, 56);
    wr16(SHAPE_CLOCK, 0xFFFF);
    wr16(SHAPE_NEXT, 0);
}

/* $5279E, $527FC: whether the boss turns back at this stop, having come down or up to it:
   while it has either of the two parts it would take out of reach, and always at the
   last. */
static bool boss_turns(bool down)
{
    static const struct {
        uint16_t y;
        uint32_t test;
        int extra;
    } At[2][3] = {{{0, 0x0527FC, 4}, {0x30, 0x05280A, 2}, {0x60, 0x052814, -2}},
                  {{0xFD0, 0x05279E, 4}, {0xFA0, 0x0527AC, 2}, {0xF70, 0x0527B8, 2}}};
    uint32_t i = 0;
    for (; i < 3; i++) {
        charge(At[down][i].test, (unsigned)(At[down][i].extra + 30));
        if (rd16(BOSS_Y) == At[down][i].y)
            break;
    }
    if (i == 3) {
        charge(down ? 0x0527C4 : 0x05281E, (down ? 2 : -2) + 16);
        return false;
    }
    if (i == 2) {
        charge(0x0527F6, 24);
        return true;
    }
    uint32_t row = i ? 1 : down ? 2 : 0, blk = i ? 0x0527DE : down ? 0x0527C6 : 0x052820;
    uint32_t past = blk + (blk == 0x052820 ? 0x10 : 0x12);
    bool on = rd16(part(2 * row) + PART_ON) | rd16(part(2 * row + 1) + PART_ON);
    charge(blk, blk == 0x052820 ? 42 : 46);
    if (on)
        charge(past, 2 + 8);
    charge(past + 4, 16);
    return on;
}

/* All six parts at once. */
static void parts_all(enum part_doing doing, uint16_t damage)
{
    for (uint32_t i = 0; i < PART_COUNT; i++) {
        wr16(part(i) + PART_ON, 0xFF);
        wr16(part(i) + PART_DOING, (uint16_t)doing);
        wr16(PART_DAMAGE + 2 * i, damage);
    }
}

/* The boss at a stop. After a while it moves on, or back. If it takes too long, it has all its
   parts back, and later loses them all, with no bonus. */
static void boss_rests(void)
{
    charge(0x0525BC, 26);
    if (rd16(PART_GONE)) {
        charge(0x0525C6, 2 + 40);
        add16(PARTS_LEFT, 0xFFFF);
        wr16(PART_GONE, 0);
    }
    charge(0x0525D2, 30);
    if ((int16_t)rd16(BOSS_RESTED) >= 300) {
        charge(0x05273E, 54);
        wr16(BOSS_RESTED, 0);
        bool down = !(rd16(BOSS_MOVE) & 0xF0);
        uint32_t blk = down ? 0x052752 : 0x052774;
        charge(blk, (down ? 2 : 0) + 18);
        bool turn = boss_turns(down);
        charge(blk + 4, 14);
        charge(blk + (turn ? 0x16 : 0x0A), (turn ? 0 : 2) + 30);
        wr16(BOSS_MOVE, down == turn ? 0x12 : 1);
        charge(0x052796, 36);
        wr16(BOSS_MOVED, 0);
        return;
    }
    charge(0x0525DE, 2 + 26);
    if (rd16(SPAWN_DUE)) {
        charge(0x0525E8, 2 + 18);
        spawn();
    }
    charge(0x0525EC, 26);
    int16_t ticks = (int16_t)rd16(BOSS_TICKS);
    if (!rd16(BOSS_LATE)) {
        charge(0x0525F6, 2 + 30);
        if (ticks >= 0x1ED4) {
            charge(0x052602, 2 + 20);
            wr16(HURRY, 0xFFFF);
        }
        charge(0x05260A, 30);
        if (ticks >= 0x2000) {
            charge(0x052616, 2 + 508);
            wr16(BOSS_LATE, 1);
            parts_all(OPEN, 0);
            for (uint32_t i = 0; i < PART_COUNT; i++) {
                wr16(part(i) + PART_CLOCK, 0);
                wr16(SPECIAL_HIT + 2 * i, 0);
            }
        }
    }
    charge(0x0526B2, 30);
    if (ticks >= 0x2300) {
        charge(0x0526BE, 2 + 30);
        if ((int16_t)rd16(BOSS_LATE) < 2) {
            charge(0x0526CA, 2 + 312);
            parts_all(BREAKING, 0xFF);
            add16(BOSS_LATE, 1);
            wr16(SPECIAL_TIME, 0);
        }
    }
    charge(0x05273C, 16);
}

/* $52590: the boss moves a floor, faster with fewer parts left. */
static void boss_move(void)
{
    static const struct {
        uint8_t by, ticks;
        uint32_t blk;
    } Pace[3] = {{3, 0x10, 0x32}, {2, 0x18, 0x4C}, {1, 0x30, 0x18}};
    uint16_t way = rd16(BOSS_MOVE) & 0xF;
    charge(0x052590, 66);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    if (!way) {
        boss_rests();
        return;
    }
    charge(0x0525AA, 2 + 18);
    if (way == 2)
        charge(0x0525B2, 2 + 18);
    uint32_t entry = way == 1 ? 0x052836 : 0x0528B4;
    int16_t left = (int16_t)rd16(PARTS_LEFT);
    uint32_t pace = left <= 2 ? 0 : left <= 4 ? 1 : 2, blk = entry + Pace[pace].blk;
    charge(entry, 30);
    if (pace)
        charge(entry + 0x0C, 2 + 30);
    charge(blk, (pace == 2 ? 2 : 0) + 66);
    add16(BOSS_Y, way == 1 ? (uint16_t)-Pace[pace].by : Pace[pace].by);
    if (rd16(BOSS_MOVED) == Pace[pace].ticks) {
        charge(blk + 0x16, 2 + 10);
        charge(entry + 0x66, 60);
        wr16(BOSS_MOVE, rd16(BOSS_MOVE) & 0xF0);
        wr16(BOSS_RESTED, 0);
    }
    charge(entry + 0x7C, 16);
}

/* The original's choice at blk between a part's left and right tiles: c is what the test
   charges, and right_at how far on the code for the right ones is. */
static uint32_t part_side(uint32_t blk, unsigned c, uint32_t right_at, uint32_t tiles)
{
    bool right = rd16(PART_NOW) & 1;
    uint32_t pick = blk + (right ? right_at : 0x0C);
    charge(blk, c);
    charge(pick, (right ? 0 : 2) + 30);
    charge(0x052BC4, 72);
    charge(pick + 0x0A, 10);
    return tiles + (right ? 0x18 : 0);
}

/* $52B16: the part's 3 by 4 tiles. look is 1 for as it is at rest, another for each of
   what else it does, and 5 to 9 as it breaks. */
static void part_draw(enum part_doing doing, uint32_t look)
{
    uint32_t tiles;
    charge(0x052B16, 162);
    for (uint32_t i = 0; i < doing; i++)
        charge(0x052B32 + 8 * i, 2 + 18);
    if (doing == BREAKING) {
        uint32_t n = look - 5;
        for (uint32_t i = 0; i <= n; i++)
            charge(0x052CD6 + 8 * i, (i ? 2 : 0) + 18);
        tiles = part_side(n ? 0x052CFE + 0x2C * n : 0x052D02, 30, 0x1A, 0x052EA0 + 0x30 * n);
    } else if (doing == SHUT) {
        bool moving = rd16(BOSS_MOVE) & 0xF, rest = !moving || look == 1;
        charge(0x052B5E, 34);
        if (moving)
            charge(0x052B6C, 2 + 18);
        tiles = part_side(rest ? 0x052B74 : 0x052B9C, (moving && rest ? 2 : 0) + 30, 0x1A,
                          rest ? 0x052DE0 : 0x052E10);
    } else {
        bool open = doing == OPEN, rest = look == 1;
        uint32_t blk = open ? 0x052C2C : 0x052C7E;
        charge(blk, 18);
        tiles = part_side(rest ? blk + 8 : blk + (open ? 0x2C : 0x30), (rest ? 2 : 0) + 30,
                          open ? 0x18 : 0x1A,
                          rest   ? 0x052DE0
                          : open ? 0x052E40
                                 : 0x052E70);
    }
    uint32_t dst = rd32(0x052BD8 + 4u * rd16(PART_NOW));
    bool lit = rd16(PART_LIT);
    charge(0x052BF0, 8);
    for (uint32_t i = 0; i < 12; i++) {
        charge(0x052BF4, 34);
        charge(lit ? 0x052C08 : 0x052C00, lit ? 8 : 2 + 18);
        charge(0x052C0C, 34);
        wr16(dst + 0x20 * (i / 3) + 2 * (i % 3), rd16(tiles + 2 * i) | (lit ? 0x8000 : 0x5000));
        if (i % 3 == 2)
            charge(0x052C1A, 2 + 20);
        charge(0x052C22, 18);
    }
    charge(0x052C28, -2 + 10);
    charge(0x052DDA, 116);
}

/* $52A1A: the next of the parts, if it isn't gone: one a tick, and none in the seventh. */
static void part_step(void)
{
    add16(PART_NOW, 1);
    uint16_t now = rd16(PART_NOW);
    uint32_t i = 0;
    for (; i < PART_COUNT; i++) {
        charge(i ? 0x052A20 + 0x12 * i : 0x052A1A, i ? 2 + 46 : 62);
        if (now == i)
            break;
    }
    if (i == PART_COUNT) {
        charge(0x052A8C, 2 + 36);
        wr16(PART_NOW, 0xFFFF);
        return;
    }
    uint32_t b = part(i);
    charge(0x052A96, 18);
    if (!rd16(b + PART_ON)) {
        charge(0x052A9C, 2 + 16);
        return;
    }
    charge(0x052ABA, 60);
    enum part_doing doing = (enum part_doing)rd16(b + PART_DOING);
    add16(b + PART_CLOCK, 1);
    uint16_t clock = rd16(b + PART_CLOCK);
    switch (doing) {
    case SHUT:
        charge(0x052ADC, 46);
        if (clock != 1)
            charge(0x052AEC, 2 + 18);
        if (clock == 1) {
            charge(0x052AF6, 38);
            part_draw(SHUT, 2);
            charge(0x052B02, 16);
        } else if (clock == 2) {
            charge(0x052B04, 38);
            part_draw(SHUT, 1);
            charge(0x052B10, 32);
            wr16(b + PART_CLOCK, 0);
        } else
            charge(0x052AF4, 2 + 16);
        break;
    case OPEN:
        charge(0x052F90, 46);
        if (clock != 1)
            charge(0x052FA0, 2 + 18);
        if (clock == 1) {
            charge(0x052FB8, 38);
            part_draw(OPEN, 3);
            charge(0x052FC4, 16);
        } else if (clock == 8) {
            charge(0x052FC6, 38);
            part_draw(OPEN, 1);
            charge(0x052FD2, 48);
            part_does(b, SHUT);
        } else
            charge(0x052FA8, 2 + 16);
        break;
    case HURT:
        charge(0x052FDC, 66);
        wr16(PART_LIT, 1);
        if (clock != 1)
            charge(0x052FF4, 2 + 18);
        if (clock == 1) {
            charge(0x053018, 38);
            part_draw(HURT, 4);
            charge(0x053024, 36);
        } else if (clock == 2) {
            charge(0x05302C, 38);
            part_draw(HURT, 1);
            charge(0x053038, 68);
            part_does(b, SHUT);
        } else
            charge(0x052FFC, 2 + 36);
        wr16(PART_LIT, 0);
        break;
    case BREAKING:
        charge(0x053048, 62);
        wr16(PART_LIT, clock & 1);
        if (clock & 1)
            charge(0x05305C, 2 + 20);
        charge(0x053064, 30);
        for (uint32_t n = 3; n < 12 && clock != n - 1; n++)
            charge(0x053070 + 8 * (n - 3), 2 + 18);
        if (clock >= 2 && clock < 12) {
            uint32_t n = clock / 2 - 1, blk = 0x0530C0 + 0x14 * n;
            charge(blk, 38);
            part_draw(BREAKING, 5 + n);
            charge(blk + 0x0C, n == 4 ? 68 : 36);
            if (n == 4) {
                wr16(b + PART_ON, 0);
                wr16(PART_GONE, 1);
            }
        } else
            charge(0x0530B8, 2 + 36);
        wr16(PART_LIT, 0);
    }
}

/* $4C850, past the points, which ball_step sees to: a ball has struck the part that parts_hit
   found, for twice the blow. */
void ball_strikes_part(void)
{
    uint32_t i = rd16(PART_STRUCK);
    charge(0x04C854, 90);
    wr16(SOUND_REQUEST, 0x221);
    for (uint32_t n = 1; n <= i && n < PART_COUNT; n++)
        charge(0x04C870 + 0x50 * n, 18);
    if (i < PART_COUNT) {
        uint32_t blk = 0x04C878 + 0x50 * i, b = part(i), at = SPECIAL_HIT + 2 * i;
        charge(blk, 2 + 50);
        add16(PART_DAMAGE + 2 * i, (uint16_t)(2 * (rd16(BLOW) & 0xFF)));
        if (rd16(at) != 0xFFFF) {
            charge(blk + 0x12, 2 + 20);
            wr16(at, 0);
        }
        charge(blk + 0x18, 58);
        wr16(BLOW_LANDED, 0);
        uint16_t doing = rd16(b + PART_DOING);
        if (doing != BREAKING)
            charge(blk + 0x2E, 2 + 26);
        if (doing != BREAKING && doing != HURT) {
            charge(blk + 0x38, 2 + 42);
            part_does(b, HURT);
        }
    }
    charge(0x04CA50, 10);
}

/* $524DC: the first special round's, once a tick. */
void boss1_step(void)
{
    charge(0x0524DC, 26);
    if (rd16(BOSS_BEATEN)) {
        charge(0x0524E6, 2 + 10);
        boss_end_step();
        return;
    }
    charge(0x0524EA, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x0524F8, 2 + 18);
        objects_hide_1();
        charge(0x0524FC, 18);
        objects_hide_2();
        charge(0x052500, 184);
        for (uint32_t i = 0; i < PART_COUNT; i++)
            wr16(part(i) + PART_ON, 0xFF);
        draw_map16_2(0x01AEE6, SCROLL2_RAM, 0xC00);
        charge(0x052540, 96);
        wr16(BOSS_Y, 0);
        wr16(BOSS_X, 0);
        wr16(PARTS_LEFT, PART_COUNT);
        add16(BOSS_ON, 1);
    }
    charge(0x052562, 18);
    parts_hit();
    charge(0x052566, 18);
    shape_step();
    charge(0x05256A, 18);
    boss_move();
    charge(0x05256E, 18);
    part_step();
    charge(0x052572, 196);
    add16(BOSS_RESTED, 1);
    add16(BOSS_MOVED, 1);
    add16(SHAPE_CLOCK, 1);
    add16(BOSS_TICKS, 1);
}

/* The second boss, on layer 2 too: a whale, which comes up from below in five places and goes
   down again. Its spawns come out of its spout. */
#define BOSS_STAYS 0x0F5C54u  /* 1 while it's up */
#define BOSS_STAYED 0x0F5C72u /* for how long */
#define BOSS_SINKS 0x0F5C74u  /* 1 once it's beaten and on its way down */
#define BOSS_ACTS 0x0F5C7Eu   /* 1 while what it's doing goes on */
#define BOSS_LEG 0x0F5C66u    /* which of its ways it's on, here of $F: up, staying, down */
#define BOSS_LEG_X 0x0F5C68u  /* where the last one ended */
#define BOSS_LEG_Y 0x0F5C6Au
#define BOSS_CLOCK 0x0F5C7Cu /* a third one, with BOSS_RESTED and BOSS_MOVED */
#define BOSS2_FACE 0x0F5D1Eu /* of three: to the left, to the right, ahead */
#define BOSS2_FACE_WAS 0x0F5D20u
#define BOSS_DOING 0x0F5CD4u
#define BOSS2_DAMAGE (PART_DAMAGE + 4)
#define BOSS2_SPAWN_N 0x0F5D1Cu /* how many times to spawn there have been in this shape */

/* What there is to draw besides its spout. */
enum boss2_doing { AT_REST, SPOUTS, STRUCK, DAZED, BEATEN, RECOVERS };

/* $1AC34: how many blows it takes, by the difficulty. Round $14's test isn't here yet. */
uint16_t boss_limit(void)
{
    uint32_t round = rd16(SPECIAL_ROUND), limits = 0x01AC7E;
    charge(0x01AC34, 66);
    charge(0x01AC4E, 42);
    if (rd16(EPISODE) != 1) {
        charge(0x01AC5E, -2 + 20);
        limits = 0x01ACBE;
        round -= 0x10;
    }
    charge(0x01AC68, 106);
    return rd16(limits + 8 * round + 2u * rd16(DIFFICULTY));
}

/* $53F70: a blow, or the time is up. */
static void boss2_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT), doing = rd16(BOSS_DOING);
    bool beaten = !rd16(SPECIAL_TIME), clear = true;
    charge(0x053F70, 122);
    if (!beaten)
        charge(0x053F7E, 2 + 26);
    if (!beaten && hit) {
        charge(0x053F88, 2 + 82);
        wr16(BLOW, hit);
        wr16(BLOW_LANDED, 1);
        if (doing != BEATEN)
            charge(0x053FA8, 2 + 30);
        if (doing != BEATEN && doing != STRUCK)
            charge(0x053FB4, 2 + 30);
        if (doing != BEATEN && doing != STRUCK && doing != DAZED) {
            charge(0x053FC0, 2 + 64);
            add16(BOSS2_DAMAGE, hit & 0xFF);
            uint16_t limit = boss_limit();
            charge(0x053FD6, 26);
            beaten = (int16_t)limit <= (int16_t)rd16(BOSS2_DAMAGE);
            if (!beaten) {
                charge(0x053FE0, 2 + 34);
                clear = hit & 0xFF00; /* an object's stays, for its own step to find */
                if (clear) {
                    charge(0x053FEE, 2 + 58);
                    wr16(BOSS_DOING, STRUCK);
                    wr16(SOUND_REQUEST, 0x222);
                    blow_points(0x050310, hit, 0x100);
                    charge(0x054002, 10);
                }
            }
        }
    }
    if (beaten) {
        charge(0x054006, 50);
        wr16(BOSS_DOING, BEATEN);
        wr16(SPECIAL_HIT, 0xFFFF);
    } else if (clear) {
        charge(0x05401A, 20);
        wr16(SPECIAL_HIT, 0);
    }
    charge(0x054020, 116);
}

/* $4CD46, past the points, which ricochet_step sees to: twice the blow. */
void ricochet_strikes_boss(void)
{
    charge(0x04CD52, 122);
    add16(BOSS2_DAMAGE, (uint16_t)(2 * (rd16(BLOW) & 0xFF)));
    wr16(SPECIAL_HIT, 0);
    wr16(BLOW_LANDED, 0);
    wr16(BOSS_DOING, STRUCK);
}

/* $505D4 */
static void boss_shape_next(void)
{
    charge(0x0505D4, 50);
    add16(SHAPE, 1);
    if (rd16(SHAPE) == 6) {
        charge(0x0505E6, 2 + 20);
        wr16(SHAPE, 0);
    }
    charge(0x0505EC, 56);
    wr16(SHAPE_CLOCK, 0xFFFF);
    wr16(SHAPE_NEXT, 0);
}

/* $54068: when to spawn, as in shape_step, but only from high enough up, while it stays. */
static void boss2_shape(void)
{
    charge(0x054068, 26);
    if (!rd16(SHAPE_ON)) {
        charge(0x054072, 2 + 60);
        wr16(SPAWN_COUNT, 0);
        wr16(SHAPE_CLOCK, 0);
        add16(SHAPE_ON, 1);
    }
    uint32_t shape = rd16(SHAPE);
    charge(0x054084, 118);
    wr16(SHAPE_LEN, rd16(0x054052 + 2 * shape));
    if (rd32(0x054026 + 4 * shape) == 0x0540AA) {
        charge(0x0540AA, 76);
        if (rd16(0x0541B2 + 2u * rd16(SHAPE_NEXT)) != rd16(SHAPE_CLOCK)) {
            charge(0x0540C6, 2 + 16);
            return;
        }
        charge(0x0540C8, 50);
        wr16(SPAWNED, 1);
        uint16_t doing = rd16(BOSS_DOING);
        if (doing != STRUCK)
            charge(0x0540DC, 2 + 30);
        if (doing != STRUCK && doing != BEATEN)
            charge(0x0540E8, 2 + 30);
        if (doing != STRUCK && doing != BEATEN && doing != DAZED) {
            charge(0x0540F4, 2 + 20);
            wr16(BOSS_DOING, SPOUTS);
        }
        charge(0x0540FC, 70);
        add16(BOSS2_SPAWN_N, 1);
        add16(SHAPE_NEXT, 1);
        if ((int16_t)rd16(BOSS_Y) >= 0xF50) {
            uint32_t leg = rd16(BOSS_LEG), i = 0;
            for (; i < 5; i++) {
                charge(0x054114 + 12 * i, 2 + 30);
                if (leg == 3 * i + 1)
                    break;
            }
            charge(i < 5 ? 0x054154 : 0x054150, i < 5 ? 20 : 2 + 10);
            if (i < 5)
                wr16(SPAWN_DUE, 1);
        }
    } else {
        charge(0x0541AA, 30);
        wr16(BOSS2_SPAWN_N, 0);
    }
    charge(0x05415C, 42);
    if ((int16_t)rd16(SHAPE_CLOCK) < (int16_t)rd16(SHAPE_LEN)) {
        charge(0x05416C, 2 + 16);
        return;
    }
    boss_shape_next();
}

/* $5342C: which way it's to face next: by where the player is, or each in turn with two. */
static void boss2_turn(void)
{
    bool on = rd16(PLAYER_SPRITES + TILE), on2 = rd16(PLAYER_SPRITES + 0x10 + TILE);
    uint16_t face;
    charge(0x05342C, 34);
    if (on)
        charge(0x05343A, 2 + 34);
    if (on && on2) {
        charge(0x053448, 2 + 50);
        face = rd16(BOSS2_FACE) + 1;
        if (face == 3) {
            charge(0x05345A, 2 + 30);
            face = 0;
        }
    } else {
        int16_t x = (int16_t)rd16(PLAYER_SPRITES + (on ? 0 : 0x10) + X);
        charge(0x053466, 34);
        if (!on)
            charge(0x053474, 2 + 12);
        charge(0x05347A, 26);
        if (x < 0xAA)
            charge(0x053484, 2 + 26);
        face = x >= 0xAA ? 2 : x >= 0x55 ? 1 : 0;
        charge(face == 2 ? 0x05349A : face ? 0x0534A6 : 0x05348E, (face ? 0 : 2) + 30);
    }
    wr16(BOSS2_FACE, face);
    charge(0x0534B2, 70);
    if (!face)
        charge(0x0534CA, 2 + 30);
    else {
        charge(0x0534D4, 30);
        if (face == 1)
            charge(0x0534E0, 2 + 30);
        else {
            charge(0x0534EA, 30);
            charge(0x0534F6, 2 + 20);
        }
    }
    charge(0x0534FC, 20);
    draw_map16_2(0x01B0E6 + 0x200u * face, SCROLL2_RAM, 0xC00);
    charge(0x053502, 72);
    wr16(BOSS2_FACE_WAS, face);
    wr16(BOSS_FRAME, face);
    charge(0x05351C, 16);
}

static void boss_keep_place(void)
{
    wr16(BOSS_LEG_X, rd16(BOSS_X));
    wr16(BOSS_LEG_Y, rd16(BOSS_Y));
}

/* $5351E, and $535E2 and the three like it: up from below, in the n'th place. */
static void boss2_rises(uint32_t n)
{
    static const uint16_t At[5] = {0, 0xFF0, 0, 0xFC0, 0xFE0};
    uint32_t blk = n ? 0x0535E2 + 0x80 * (n - 1) : 0x05351E, done = blk + (n ? 0x26 : 0x1E);
    charge(blk, n ? 110 : 90);
    if (n)
        wr16(BOSS_X, At[n]);
    add32(BOSS_Y, 0x20000);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    if (rd16(BOSS_Y) >= 0xFB0 + 0x10 * n) {
        charge(done, 2 + 76);
        add16(BOSS_LEG, 1);
        boss_keep_place();
    }
    charge(done + 0x1A, 16);
}

/* $53558, and $53624 and the three like it: it stays there. */
static void boss2_stays(uint32_t n)
{
    static const uint8_t Ticks[5] = {0xF0, 0xD2, 0xD4, 0x96, 0x78};
    uint32_t blk = n ? 0x053624 + 0x80 * (n - 1) : 0x053558;
    charge(blk, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(blk + 0x0A, 2 + 40);
        wr16(BOSS_STAYED, 0);
        wr16(BOSS_STAYS, 1);
    }
    charge(blk + 0x18, 50);
    add16(BOSS_STAYED, 1);
    if ((int16_t)rd16(BOSS_STAYED) >= Ticks[n]) {
        charge(blk + 0x2A, 2 + 40);
        add16(BOSS_LEG, 1);
        wr16(BOSS_STAYS, 0);
    }
    charge(blk + 0x36, 16);
}

/* $53590, which the other four call: down again, and the next face. */
static void boss2_goes_down(uint32_t n)
{
    uint32_t call = 0x05365C + 0x80 * (n - 1);
    if (n)
        charge(call, 18);
    charge(0x053590, 90);
    add32(BOSS_Y, (uint32_t)-0x20000);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    bool over = false;
    if (rd16(BOSS_Y) <= 0xF40) {
        charge(0x0535AE, 2 + 18);
        boss2_turn();
        charge(0x0535B2, 50);
        add16(BOSS_LEG, 1);
        over = rd16(BOSS_LEG) == 0xF;
        if (over) {
            charge(0x0535C4, 2 + 36);
            wr16(BOSS_LEG, 0);
        } else {
            charge(0x0535CC, 56);
            boss_keep_place();
        }
    }
    if (!over)
        charge(0x0535E0, 16);
    if (n)
        charge(call + 4, 16);
}

/* $533DC: the way it's on. */
static void boss2_move(void)
{
    static void (*const Way[3])(uint32_t) = {boss2_rises, boss2_stays, boss2_goes_down};
    uint32_t leg = rd16(BOSS_LEG);
    charge(0x0533DC, 64);
    Way[leg % 3](leg / 3);
}

/* $51FEE: once beaten it goes up a little, shaking, and then down and out. */
static void boss2_leaves(void)
{
    charge(0x051FEE, 26);
    if (!rd16(BOSS_SINKS)) {
        uint16_t clock = rd16(BOSS_CLOCK);
        charge(0x051FF8, 2 + 94);
        add32(BOSS_Y, 0x4000);
        wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
        if (clock == 4) {
            charge(0x052018, 2 + 46);
            add32(BOSS_X, (uint32_t)-0x80000);
        } else {
            charge(0x052026, 18);
            if (clock == 8) {
                charge(0x05202E, 2 + 56);
                add32(BOSS_X, 0x80000);
                wr16(BOSS_CLOCK, 0);
            }
        }
        charge(0x05203E, 30);
        if (rd16(BOSS_Y) >= 0xFF0) {
            charge(0x05204A, 2 + 30);
            wr16(BOSS_SINKS, 1);
        }
        return;
    }
    charge(0x052056, 90);
    add32(BOSS_Y, (uint32_t)-0x40000);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    if (rd16(BOSS_Y) == 0xF00) {
        charge(0x052074, 2 + 18);
        objects_hide_2();
        charge(0x052078, 18);
        objects_hide_1();
        charge(0x05207C, 30);
        add16(END_STEP, 1);
    }
}

/* Which of six paces a spawn has, by n. test is where the original first tests for it, the
   next tests are size on from each other, and what sets the last one's is reached by a bra. */
static uint32_t spawn_pace(uint32_t test, uint32_t size, uint16_t n)
{
    uint32_t k = 0;
    while (k < 5 && (int16_t)n > (int16_t)(2 * k + 2)) {
        k++;
        charge(test + size * k, 2 + (k == 5 ? 10 : size == 12 ? 30 : 26));
    }
    return k;
}

/* $506C2: a spawn, out of its spout. The more there have been, the faster they are. */
static void boss2_spawn(uint32_t a)
{
    static const struct {
        uint16_t x;
        uint32_t blk;
        unsigned c;
    } From[3] = {{0x60, 0x050C42, 2 + 26}, {0x90, 0x050C5A, 2 + 26}, {0x78, 0x050C66, 26}};
    uint32_t face = rd16(BOSS2_FACE);
    charge(0x0506C2, 30);
    charge(0x0506CE, 2 + 18);
    charge(0x050C36, 30); /* $50C36: where that is */
    if (face)
        charge(0x050C4E, 30);
    charge(From[face].blk, From[face].c);
    charge(0x050C72, 96);
    wr16(SPAWN_X, (uint16_t)(From[face].x - rd16(BOSS_X)) & 0xFF);
    wr16(SPAWN_Y, (uint16_t)(0x30 - rd16(BOSS_Y)) & 0xFF);

    charge(0x0506D2, 162);
    wr16(a, 0xFFFF);
    wr16(a + O_X, rd16(SPAWN_X));
    wr16(a + O_Y, rd16(SPAWN_Y));
    wr32(a + O_STEP, 0x0541D0);
    uint32_t pace = spawn_pace(0x0506FC, 12, rd16(BOSS2_SPAWN_N));
    charge(0x05073C + 12 * pace, 34);
    wr32(a + O_DX, 0x6000 + 0x2000 * pace);
    charge(0x050784, 18);
    object_clear(a);
    charge(0x050788, 54);
    wr16(a + O_CLOCK, rd16(BOSS2_SPAWN_N));
    bool left = rd16(BOSS2_SPAWN_N) & 1;
    charge(left ? 0x0507A6 : 0x05079C, (left ? 0 : 2) + 26);
    wr16(a + O_WHO, left ? 4 : 3);
}

/* $541D0: out of its spout, along half a turn of the cosine table, and on down from there to
   the ground, where it hops. O_CLOCK is its pace. */
static void arc_step(uint32_t a)
{
    static const uint32_t Drop[6] = {0x13000, 0x15000, 0x17000, 0x1C000, 0x30000, 0x38000};
    uint32_t s = spawn_start(0x0541D0, 154), d = rd32(a + O_DX);
    uint16_t n = rd16(a + O_CLOCK);
    touch_spawn(a);
    charge(0x0541E4, 90);
    wr16(s + TYPE, 0x8061);
    wr32(s + BOXES, 0x020834);
    if ((rd16(a + O_WHO) & 0xF) == 3) {
        charge(0x054204, 2 + 6);
        d = (uint32_t)-(int32_t)d;
    }
    charge(0x054206, 42);
    bool turned = (rd16(BOSS_RESTED) & 7) > 4;
    charge(turned ? 0x054222 : 0x054218, turned ? 16 : 2 + 26);
    wr16(s + FLAGS, turned ? 0x44 : 4);

    charge(0x054228, 230);
    add32(a + O_X, d);
    wr16(s + X, rd16(a + O_X));
    uint16_t angle = rd16(a + O_N) & 0xFF, i = (uint16_t)(angle - 0x40);
    if (angle < 0x40) {
        charge(0x05425A, -2 + 4);
        i = 0x40 - angle;
    }
    charge(0x05425C, 18); /* and the turn's last quarter, which it never comes to */
    charge(0x05426A, 96);
    uint32_t pace = spawn_pace(0x054276, 10, n);
    charge(0x0542AC + 6 * pace, pace < 4 ? 28 : pace == 4 ? 30 : 32);
    uint32_t up = (0u - rd32(0x002F10 + 4u * i)) << (pace < 4 ? 5 : pace + 2);
    charge(0x0542D0, 74);
    wr16(s + Y, (uint16_t)((up >> 16) + rd16(a + O_Y)));

    bool down = (int16_t)rd16(a + O_N) >= 0x80;
    if (!down) {
        charge(0x0542E8, 2 + 26);
        charge(0x05431E + 10 * spawn_pace(0x0542E8, 10, n), 30);
        add16(a + O_N, 1);
        charge(0x05435A, 26);
        down = (int16_t)rd16(a + O_N) >= 0x80;
        if (down) {
            charge(0x054364, 2 + 16);
            wr16(a + O_N, 0x80);
        }
    }
    if (down) {
        charge(0x05436A, 48);
        bool ground = ground_find(s, true) & 1;
        charge(0x05437A, 40);
        if (ground) { /* O_Y stays where it came out, so it hops from there */
            charge(0x054386, 2 + 82);
            wr16(a + O_N, 0);
            wr16(s + Y, (uint16_t)((rd16(s + Y) & 0xF0) + 1));
            charge(0x0543A6, 2 + 34);
            wr32(a + O_STEP, 0x051260);
        } else {
            charge(0x0543B2, 26);
            if ((int16_t)rd16(a + O_N) >= 0x81) {
                charge(0x054566, 26);
                pace = spawn_pace(0x054566, 10, n);
                charge(0x05459C + 12 * pace, 42);
                add32(a + O_Y, Drop[pace]);
                charge(0x0545E4, 30);
                wr16(s + Y, rd16(a + O_Y));
            } else {
                charge(0x0543BC, 2 + 16);
                add16(a + O_N, 1);
            }
        }
    }
    charge(0x0543C0, 26);
    if (is_ball(a)) {
        charge(0x0543CA, 2 + 46);
        wr16(s + FLAGS, rd16(s + FLAGS) | 0xF);
    } else
        charge(0x0543DA, 16);
    wr16(s + TILE, is_ball(a) ? 0x296 : 0x7FC);
    charge(0x0543E0, 114);
    wr16(a, rd16(SPECIAL_DRAWN));
    spawn_end(&Arc, a, s);
}

/* $537F6: one of three pictures of its spout, every eight ticks, and round again. */
static void boss2_spout(void)
{
    uint32_t face = rd16(BOSS2_FACE), to = rd32(0x05380C + 4 * face);
    uint16_t clock = rd16(BOSS_RESTED);
    charge(0x0537F6, 66);
    charge(0x053818, 30);
    if (clock)
        charge(0x053844, 18);
    if (clock && clock != 8)
        charge(0x05386C, 18);
    if (clock != 0 && clock != 8 && clock != 0x10) {
        charge(0x053894, 18);
        if ((int16_t)clock >= 0x18) {
            charge(0x05389C, 2 + 20);
            wr16(BOSS_RESTED, 0xFFFF);
        }
        charge(0x0538A4, 16);
        return;
    }
    uint32_t n = clock / 8, blk = 0x053824 + 0x28 * n;
    charge(blk, 2 + 30);
    charge(blk + (face == 2 ? 0x16 : 0x0C), face == 2 ? 22 : 2 + 22);
    uint32_t tiles = (face == 2 ? 0x0538F2 : 0x0538CE) + 0xC * n;
    charge(0x0538A6, 8);
    for (uint32_t i = 0; i < 6; i++) {
        charge(0x0538AA, 50);
        wr16(to + 0x20 * (i / 2) + 2 * (i & 1), rd16(tiles + 2 * i) | 0x6000);
        if (i & 1)
            charge(0x0538BE, 2 + 20);
        charge(0x0538C6, 18);
    }
    charge(0x0538CC, -2 + 16);
}

/* $53A3C: 2 by 2 tiles. The fourth boss's have its own colours, or the blow's. */
static void boss_tiles(uint32_t dst, uint32_t tiles)
{
    bool fourth = rd16(SPECIAL_ROUND) == 4, lit = fourth && rd16(PART_LIT);
    uint16_t colour = !fourth ? 0x6000 : lit ? 0xC000 : 0xB000;
    charge(0x053A3C, 4);
    for (uint32_t i = 0; i < 4; i++) {
        charge(0x053A3E, 38);
        if (fourth) {
            charge(0x053A4C, 2 + 26);
            charge(lit ? 0x053A56 : 0x053A5E, (lit ? 2 : 0) + 18);
        } else
            charge(0x053A66, 8);
        charge(0x053A6A, 30);
        wr16(dst + 0x20 * (i / 2) + 2 * (i & 1), rd16(tiles + 2 * i) | colour);
        if (i == 1)
            charge(0x053A76, 2 + 16);
        charge(0x053A7C, 18);
    }
    charge(0x053A82, -2 + 16);
}

/* Its eyes, from the four lots of tiles at tiles: one from each side, and two from ahead.
   The original has this code eight times. blk is where it tests for the face, which the
   caller charges the first test of, size is how long its code for a face is, and c what the
   last of that charges. Returns where the original goes on. */
static uint32_t boss2_eyes(uint32_t blk, uint32_t size, uint32_t tiles, unsigned c)
{
    uint32_t face = rd16(BOSS2_FACE), at = blk + 0x24 + size * face;
    for (uint32_t i = 1; i <= face; i++)
        charge(blk + 12 * i, 2 + 30);
    if (face == 2) {
        charge(at, 42);
        boss_tiles(SCROLL2_RAM + 0xB0, tiles + 0x10);
        at += 0x10;
    }
    charge(at, c);
    if (blk == 0x053944 && face < 2)
        charge(0x0539AC, 18);
    boss_tiles(SCROLL2_RAM + (face == 2 ? 0x130
                              : face    ? 0x150
                                        : 0x90),
               tiles + (face == 2 ? 0x18 : 8 * face));
    return at + 0x10;
}

/* $53E84: all of it in its own colours, or in the blow's. */
static void boss2_colour(void)
{
    bool lit = rd16(PART_LIT);
    uint32_t at = SCROLL2_RAM + 0x48;
    charge(0x053E84, 20);
    for (uint32_t i = 0; i < 12 * 9; i++, at += 2) {
        charge(0x053E8E, 42);
        charge(lit ? 0x053E9E : 0x053EA6, lit ? 2 + 18 : 8);
        charge(0x053EAA, 34);
        wr16(at, (rd16(at) & 0xFFF) | (lit ? 0x9000 : 0x6000));
        if (i % 9 == 8) {
            charge(0x053EB8, 2 + 20);
            at += 14;
        }
        charge(0x053EC0, 18);
    }
    charge(0x053EC6, -2 + 16);
}

/* $53CE8: struck, it flashes twice. */
static void boss2_struck(void)
{
    charge(0x053CE8, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(0x053CF2, 2 + 40);
        wr16(BOSS_MOVED, 0);
        wr16(BOSS_ACTS, 1);
    }
    charge(0x053D00, 54);
    wr16(PART_LIT, 1);
    uint16_t clock = rd16(BOSS_MOVED);
    static const uint8_t At[5] = {1, 8, 0x10, 0x18, 0x20};
    uint32_t i = 0;
    for (; i < 5 && clock != At[i]; i++)
        if (i < 4)
            charge(0x053D16 + 8 * i, 2 + 18);
    if (i < 4) {
        bool lit = !(i & 1);
        charge(lit ? 0x053D52 : 0x053DE8, lit ? 30 : 50);
        wr16(PART_LIT, lit);
        uint32_t on = boss2_eyes(lit ? 0x053D52 : 0x053DEE, 0x16, lit ? 0x053DC8 : 0x053E64, 42);
        charge(on, 18);
        boss2_colour();
        charge(on + 4, 16);
        return;
    }
    if (i == 4) {
        charge(0x053D36, 2 + 80);
        wr16(PART_LIT, 0);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_MOVED, 0);
        wr16(BOSS_DOING, DAZED);
    }
    charge(0x053D50, 16);
}

/* $53AA4: and then it blinks, in three pictures. */
static void boss2_dazed(void)
{
    static const uint8_t Picture[9] = {0, 1, 2, 1, 0, 1, 2, 1, 0};
    charge(0x053AA4, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(0x053AAE, 2 + 40);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_ACTS, 1);
    }
    uint16_t clock = rd16(BOSS_CLOCK);
    uint32_t i = 0;
    for (; i < 10; i++) {
        charge(0x053ABC + 12 * i, (i ? 2 : 0) + 30);
        if (clock == 2 * i + 2)
            break;
    }
    if (i < 9) {
        uint32_t blk = 0x053B4A + 0x8A * Picture[i];
        charge(blk, 30);
        charge(boss2_eyes(blk, 0x12, blk + 0x6A, 42), 16);
        return;
    }
    if (i == 9) {
        charge(0x053B34, 2 + 60);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, RECOVERS);
    }
    charge(0x053B48, 16);
}

/* $537E2 */
static void boss2_draw(void)
{
    charge(0x0537E2, 18);
    boss2_spout();
    charge(0x0537E6, 26);
    if (!rd16(BOSS_BEATEN)) {
        charge(0x0537F0, 2 + 18);
        charge(0x053916, 64);
        switch ((enum boss2_doing)rd16(BOSS_DOING)) {
        case AT_REST:
            charge(0x053942, 16);
            break;
        case SPOUTS:
            charge(0x0539D8, 30);
            boss2_eyes(0x0539D8, 0x10, 0x053A84, 34);
            break;
        case STRUCK:
            boss2_struck();
            break;
        case DAZED:
            boss2_dazed();
            break;
        case BEATEN:
            charge(0x053EC8, 30);
            charge(boss2_eyes(0x053EC8, 0x14, 0x053F50, 42), 10);
            charge(0x053F38, 76);
            wr16(BOSS_BEATEN, 1);
            wr16(BOSS_BEATEN_TOO, 1);
            wr16(BOSS_CLOCK, 0);
            break;
        case RECOVERS: {
            bool two = rd16(BOSS2_FACE) == 2;
            charge(0x053944, 30);
            boss2_eyes(0x053944, 0x10, 0x0539B8, two ? 42 : 34);
            if (two)
                charge(0x0539A8, 10);
            charge(0x0539B0, 36);
            wr16(BOSS_DOING, AT_REST);
        }
        }
    }
    charge(0x0537F4, 16);
}

/* $532B8: the second special round's, once a tick. */
void boss2_step(void)
{
    charge(0x0532B8, 26);
    if (rd16(BOSS_BEATEN)) {
        charge(0x0532C2, 2 + 18);
        boss_end_step();
        charge(0x0532C6, 106);
    } else {
        charge(0x0532CE, 122);
        if (!rd16(BOSS_ON)) {
            charge(0x0532DC, 2 + 18);
            objects_hide_1();
            charge(0x0532E0, 18);
            objects_hide_2();
            charge(0x0532E4, 80);
            draw_map16_2(0x01B0E6, SCROLL2_RAM, 0xC00);
            charge(0x0532FC, 96);
            wr16(BOSS_Y, 0xF10);
            wr16(BOSS_X, 0xFD0);
            wr16(OBJECT_COUNTS, 0);
            add16(BOSS_ON, 1);
        }
        charge(0x05331E, 18);
        boss2_hit();
        charge(0x053322, 18);
        boss2_shape();
        charge(0x053326, 18);
        boss2_move();
        charge(0x05332A, 26);
        if (rd16(SPAWN_DUE)) {
            charge(0x053334, 2 + 18);
            spawn();
        }
    }
    charge(0x053338, 18);
    boss2_draw();
    charge(0x05333C, 196);
    add16(BOSS_RESTED, 1);
    add16(BOSS_MOVED, 1);
    add16(BOSS_CLOCK, 1);
    add16(SHAPE_CLOCK, 1);
}

/* The third boss, on layer 2 too: an elephant on two chains. It comes down, swings, and stamps
   in between. Its spawns come out from under its trunk. Of the second one's words, BOSS_LEG
   goes through $1C legs here, BOSS_STAYS is 1 once one is under way, and BOSS_STAYED counts a
   stamp's ticks. */
#define BOSS3_DAMAGE PART_DAMAGE
#define BOSS3_STRUCK 0x0F5C80u /* a blow: 1 just now, 2 while it shows */
#define BOSS3_LANDED BOSS_SINKS
#define BOSS3_DROPS 0x0F5C76u /* 1 once it has hung there for a while */
#define SCROLL1_X 0x0F0018u
#define SCROLL1_Y 0x0F001Cu
#define SWING_AT 0x0F5C56u /* a long, 16.16: the angle, 256 to the circle */
#define SWING_TO 0x0F5C5Au
#define SWING_BACK 0x0F5C5Eu /* 1: the angle goes down */
#define SWING_X 0x0F5C60u    /* the middle of the circle */
#define SWING_Y 0x0F5C62u
#define SWING_DONE 0x0F5C64u
#define SWING_SIZE 0x0F5C6Cu  /* 5 or 6: how far to shift the sine */
#define SWING_SPEED 0x0F5C6Eu /* 16.16 a tick */
#define SWING_OVER 0x0F5D2Au  /* 1 once a jump of the fourth boss's has come to its end */
#define LEAP_SIZE 0x0F5D26u   /* of its leaps', which SWING_SIZE isn't for: 1-6, in eights */

#define EARS (SCROLL2_RAM + 0x8C) /* the left one, and its top left corner */
#define EYES (SCROLL2_RAM + 0xEE)
#define TRUNK (SCROLL2_RAM + 0xF2)
#define BOSS3_EYES_BEATEN 0x051DFEu

/* $50200, $50234: all of it in the blow's colours, or in its own. */
static void boss3_colour(bool lit)
{
    uint32_t blk = lit ? 0x050200 : 0x050234, at = EARS;
    charge(blk, 60);
    for (uint32_t i = 0; i < 8; i++, at += 0x12) {
        for (uint32_t n = 0; n < 7; n++, at += 2) {
            charge(blk + 0x0E, 58);
            wr16(at, (rd16(at) & 0xFFF) | (lit ? 0x7000 : 0x4000));
        }
        charge(blk + 0x20, -2 + 38);
    }
    charge(blk + 0x2E, -2 + 60);
}

static void boss3_beaten(void)
{
    wr16(BOSS_BEATEN, 1);
    wr16(BOSS_BEATEN_TOO, 1);
    wr16(SPECIAL_HIT, 0xFFFF);
}

/* $50408: a blow, or the time is up. */
static void boss3_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT);
    bool beaten = !rd16(SPECIAL_TIME);
    charge(0x050408, 26);
    if (beaten) {
        charge(0x050496, 30);
        wr16(BOSS3_STRUCK, 1);
    } else {
        bool struck = rd16(BOSS3_STRUCK);
        charge(0x050412, 2 + 26);
        if (!struck) {
            charge(0x05041C, 2 + 26);
            if (hit)
                charge(0x050426, 2 + 34);
        }
        if (!struck && hit & 0xFF00) {
            charge(0x050434, 2 + 18);
            blow_points(0x050310, hit, 0x100);
            charge(0x050438, 160);
            wr16(BOSS3_STRUCK, 1);
            wr16(BLOW, hit & 0xFF);
            wr16(SPECIAL_HIT, 0);
            add16(BOSS3_DAMAGE, hit & 0xFF);
            wr16(BLOW_LANDED, 1);
            wr16(SOUND_REQUEST, 0x220);
            uint16_t limit = boss_limit();
            charge(0x050472, 26);
            beaten = (int16_t)limit <= (int16_t)rd16(BOSS3_DAMAGE);
        } else if (struck || hit) {
            charge(0x0504A0, 34);
            if (hit & 0xFF00) {
                charge(0x0504AE, 2 + 50);
                wr16(SPECIAL_HIT, 0);
                wr16(BLOW_LANDED, 0);
            } else {
                charge(0x0504BC, 26);
                if (hit) { /* an object's stays, for its own step to find */
                    charge(0x0504C4, -2 + 70);
                    wr16(BLOW_LANDED, 1);
                    wr16(BLOW, hit & 0xFF);
                }
            }
        }
    }
    if (beaten) {
        charge(0x05047C, (rd16(SPECIAL_TIME) ? 2 : 0) + 60);
        boss3_beaten();
    }
    charge(0x050494, 16);
}

/* $51CCE: a rocket has struck it, for twice the blow. */
void rocket_strikes_boss(uint32_t a)
{
    charge(0x051CCE, 2 + 38);
    wr16(SOUND_REQUEST, 0x220);
    charge(0x051DD6, 68);
    add16(BOSS3_DAMAGE, (uint16_t)(2 * (rd16(BLOW) & 0xF)));
    charge(0x051CDA, 26);
    if (!rd16(BOSS3_STRUCK)) {
        charge(0x051CE4, 2 + 20);
        wr16(BOSS3_STRUCK, 1);
    }
    charge(0x051CEC, 18);
    charge(0x04D882, 22);
    object_points(a, 0x100);
    charge(0x051CF0, 40);
    wr16(BLOW_LANDED, 0);
    uint16_t limit = boss_limit();
    charge(0x051CFC, 26);
    if ((int16_t)limit <= (int16_t)rd16(BOSS3_DAMAGE)) {
        charge(0x051D06, 2 + 74);
        boss_tiles(EYES, BOSS3_EYES_BEATEN);
        charge(0x051D1A, 54);
        boss3_colour(true);
        charge(0x051D22, 60);
        boss3_beaten();
    }
    charge(0x051D3A, 30);
    if (rd16(SPECIAL_HIT) != 0xFFFF) {
        charge(0x051D46, 2 + 30);
        wr16(SPECIAL_HIT, 0);
    }
}

static void boss_next_leg(void)
{
    add16(BOSS_LEG, 1);
    wr16(BOSS_STAYS, 0);
}

/* $4F726: it comes down for the first time. */
static void boss3_enters(void)
{
    charge(0x04F726, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(0x04F730, 2 + 80);
        draw_map16_2(0x01ACE6, SCROLL2_RAM, 0xC00);
        charge(0x04F748, 76);
        wr16(BOSS_Y, 0xF0);
        wr16(BOSS_X, 0);
        wr16(BOSS_STAYS, 1);
    }
    charge(0x04F764, 90);
    add32(BOSS_Y, (uint32_t)-0x4000);
    wr16(BOSS_Y, rd16(BOSS_Y) & 0xFFF);
    if (rd16(BOSS_Y) <= 0x50) {
        charge(0x04F782, 2 + 96);
        boss_next_leg();
        boss_keep_place();
    }
    charge(0x04F7A2, 16);
}

/* The fourth boss's hops and leaps are half circles, which end on the ground. blk is where the
   original, having found the round, tests for the leg. What comes next charges 2 more after the
   second test. */
static bool swing_jumps(uint32_t blk)
{
    uint16_t leg = rd16(BOSS_LEG);
    if (rd16(SPECIAL_ROUND) != 4)
        return false;
    charge(blk, 2 + 30);
    if (leg)
        charge(blk + 0x0C, 2 + 30);
    return !leg || leg == 2;
}

/* $4FF70: where it is on the circle. */
static uint16_t swing_angle(void)
{
    int16_t angle = (int16_t)rd16(SWING_AT);
    charge(0x04FF70, 30);
    if (swing_jumps(0x04FF7C)) {
        bool back = rd16(SWING_BACK);
        charge(0x04FF94, (rd16(BOSS_LEG) ? 2 : 0) + 26);
        charge(back ? 0x04FFAE : 0x04FF9E, (back ? 0 : 2) + 18);
        if (back && angle < 0) {
            charge(0x04FFB6, 2 + 8);
            angle = 0;
        } else if (!back && angle >= 0x80) {
            charge(0x04FFA6, 2 + 18);
            angle = 0x80;
        }
    }
    charge(0x04FFBA, 16);
    return angle & 0xFF;
}

/* $4FD46: n times d, n from 2 on. */
uint32_t swing_times(uint32_t d, uint32_t n)
{
    charge(0x04FD46, 14);
    charge(0x04FD50, 22);
    for (uint32_t i = 1; i < n; i++)
        charge(0x04FD5C, 26);
    charge(0x04FD64, -2 + 16);
    return d * n;
}

/* $4FD66: a tick along the circle. */
static void swing_step(void)
{
    uint16_t leg = rd16(BOSS_LEG);
    unsigned size = rd16(SWING_SIZE), extra = leg ? 2 : 0;
    bool fourth = rd16(SPECIAL_ROUND) == 4;
    charge(0x04FD66, 50);
    wr16(SWING_DONE, 0);
    if (swing_jumps(0x04FD7A)) {
        charge(0x04FD92, extra + 50);
        if ((rd16(SWING_AT) & 0xFF) == rd16(SWING_TO)) {
            charge(0x04FDA6, 2 + 20);
            wr16(SWING_OVER, 1);
        }
    }
    charge(0x04FDAE, 34);
    uint16_t angle = swing_angle();
    charge(0x04FDB8, 82);
    if (angle >= 0x80)
        charge(0x04FDD2, -2 + 16);
    charge(0x04FDDA, 110);
    uint32_t off = cosine(angle < 0x80 ? angle : 0x100u - angle);
    if (fourth)
        charge(0x04FDF6, 2 + 30);
    if (fourth && leg == 2) {
        uint32_t n = rd16(0x04FE28 + 2u * (rd16(LEAP_SIZE) - 1u));
        charge(0x04FE02, 2 + 108);
        off = swing_times(off, n);
        charge(0x04FE20, 46);
        charge(0x04FE38, 46);
    } else {
        charge(0x04FE36, 54 + 2 * size);
        off <<= size;
    }
    uint16_t x = (uint16_t)((off >> 16) + rd16(SWING_X)) & 0xFFF;
    if (x >= 0x80) {
        charge(0x04FE4C, 2 + 18);
        if (x <= 0x200) {
            charge(0x04FE54, 2 + 8);
            x = 0x80;
        }
    }
    charge(0x04FE58, 50);
    wr16(BOSS_X, x);

    angle = swing_angle();
    charge(0x04FE68, 86);
    off = sine(0x04FE84, angle);
    charge(0x04FE94, 110);
    if (fourth) { /* its jumps are higher than they're long */
        charge(0x04FED2, 30);
        if (leg == 2) {
            charge(0x04FEDE, 2 + 4);
            size++;
        }
        charge(0x04FEE0, 14);
        size++;
    } else {
        charge(0x04FEB0, 2 + 30);
        if (leg != 1)
            charge(0x04FEBC, 2 + 30);
        if (leg == 1 || leg == 0xF) { /* the third's big circle is half as high as it is wide */
            charge(0x04FECC, 14);
            size--;
        } else
            charge(0x04FEC8, 2 + 10);
    }
    charge(0x04FEE6, 98 + 2 * size);
    wr16(BOSS_Y, (uint16_t)((off << size >> 16) + rd16(SWING_Y)) & 0xFFF);

    bool back = rd16(SWING_BACK), over;
    uint32_t speed = rd32(SWING_SPEED);
    charge(back ? 0x04FF14 : 0x04FF0A, back ? 28 : 2 + 38);
    add32(SWING_AT, back ? 0u - speed : speed);
    charge(0x04FF1A, 30);
    if (swing_jumps(0x04FF26)) {
        charge(0x04FF3E, extra + 26);
        over = rd16(SWING_OVER);
        charge(over ? 0x04FF60 : 0x04FF48, over ? 40 : 2 + 10);
    } else {
        charge(0x04FF4C, 50);
        over = (rd16(SWING_AT) & 0xFF) == rd16(SWING_TO);
        if (over)
            charge(0x04FF60, 2 + 40);
    }
    if (over) {
        wr16(SWING_OVER, 0);
        wr16(SWING_DONE, 1);
    }
    charge(0x04FF6E, 16);
}

/* A leg that is a swing: x and y are how far the middle of its circle is from where the last leg
   ended. */
static void swing_set(uint16_t from, uint16_t to, int x, int y, bool back)
{
    wr16(SWING_AT, from);
    wr16(SWING_TO, to);
    wr16(SWING_X, (uint16_t)(rd16(BOSS_LEG_X) + x));
    wr16(SWING_Y, (uint16_t)(rd16(BOSS_LEG_Y) + y));
    wr16(SWING_BACK, back);
    wr16(BOSS_STAYS, 1);
}

/* $4F7FC: on with it, and at its end the next leg. */
static void swing_go(void)
{
    charge(0x04F7FC, 18);
    swing_step();
    charge(0x04F800, 26);
    if (rd16(SWING_DONE)) {
        charge(0x04F80A, 2 + 40);
        boss_next_leg();
    }
    charge(0x04F816, 16);
}

/* $4F7A4 and the nine like it: the n'th of its swings, two of them whole circles, from where
   the last leg ended. */
static void boss3_swings(uint32_t n)
{
    static const struct {
        uint32_t entry, on; /* where the original has its code, and the branch to what they share */
        uint8_t from, to;
        int8_t x, y;
        uint8_t back;
    } Swing[10] = {
        {0x04F7A4, 0, 0x40, 0x40, 0, -0x20, 0},       {0x04F818, 0x04F86E, 0, 0x80, -0x20, 0, 1},
        {0x04F870, 0x04F8C4, 0, 0x80, -0x60, 0, 0},   {0x04FA60, 0x04FAB4, 0x80, 0, -0x60, 0, 0},
        {0x04FAB8, 0x04FB0E, 0x80, 0, -0x20, 0, 1},   {0x04FB1E, 0x04FB72, 0x80, 0, 0x20, 0, 0},
        {0x04FB76, 0x04FBD0, 0x80, 0x80, 0x60, 0, 1}, {0x04FBE0, 0x04FC34, 0, 0x80, 0x20, 0, 0},
        {0x04FC68, 0x04FCBE, 0x80, 0, 0x60, 0, 1},    {0x04FCCE, 0x04FD24, 0, 0x80, 0x60, 0, 1}};
    uint32_t entry = Swing[n].entry;
    charge(entry, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(entry + 0x0A, 2 + (Swing[n].from == Swing[n].to ? 216 : 208));
        swing_set(Swing[n].from, Swing[n].to, Swing[n].x, Swing[n].y, Swing[n].back);
        wr16(SWING_SIZE, n ? 5 : 6);
        wr32(SWING_SPEED, 0x10000);
    }
    if (Swing[n].on)
        charge(Swing[n].on, 10);
    swing_go();
}

/* $4F8CA: it hangs there for a while, then drops, and the round shakes. */
static void boss3_stamps(void)
{
    static const struct {
        uint8_t until;
        uint32_t test, blk;
        unsigned test_c, c;
        int8_t y, shake;
    } Shake[4] = {{0x10, 0x04F956, 0x04F972, 70, 58, 1, -1},
                  {0x20, 0x04F986, 0x04F992, 30, 58, -1, 1},
                  {0x28, 0x04F9A6, 0x04F9B2, 30, 34, 0, -1},
                  {0x30, 0x04F9BE, 0x04F9CA, 30, 34, 0, 1}};
    unsigned extra = 0;
    charge(0x04F8CA, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(0x04F8D4, 2 + 80);
        wr16(BOSS_STAYED, 0);
        wr16(BOSS3_LANDED, 0);
        wr16(BOSS3_DROPS, 0);
        wr16(BOSS_STAYS, 1);
    }
    int16_t clock = (int16_t)rd16(BOSS_STAYED);
    charge(0x04F8EE, 26);
    if (!rd16(BOSS3_DROPS)) {
        charge(0x04F8F8, 2 + 30);
        if (clock >= 0x20) {
            charge(0x04F908, 56);
            wr16(BOSS_STAYED, 0);
            add16(BOSS3_DROPS, 1);
            return;
        }
        charge(0x04F904, 2 + 10);
    } else {
        charge(0x04F916, 46);
        wr16(BOSS_RESTED, 4); /* its ears up */
        if (!rd16(BOSS3_LANDED)) {
            uint16_t y = rd16(BOSS_Y) & 0xFFF;
            bool below = y & 0xF00;
            charge(0x04F928, 2 + 58);
            wr16(BOSS_Y, y);
            if (below)
                charge(0x04F93E, 2 + 30);
            if (!below || y > 0xFF2) {
                charge(0x04F94A, (below ? 2 : 0) + 52);
                add32(BOSS_Y, (uint32_t)-0x40000);
                return;
            }
        }
        wr16(BOSS3_LANDED, 1);
        wr16(BOSS_RESTED, 0);
        uint32_t i = 0;
        for (; i < 4; i++) {
            charge(Shake[i].test, Shake[i].test_c);
            if (clock < Shake[i].until)
                break;
        }
        if (i < 4) {
            charge(Shake[i].blk, 2 + Shake[i].c);
            add16(BOSS_Y, (uint16_t)Shake[i].y);
            add16(SCROLL1_Y, (uint16_t)Shake[i].shake);
        } else {
            charge(0x04F9D6, 30);
            if (clock > 0x78) {
                charge(0x04F9EA, 84);
                boss_next_leg();
                wr16(BOSS_LEG_Y, rd16(BOSS_Y));
                return;
            }
            extra = 2;
        }
    }
    charge(0x04F9E2, extra + 36);
    add16(BOSS_STAYED, 1);
}

/* $4FA02: and up again. */
static void boss3_rises(void)
{
    charge(0x04FA02, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(0x04FA0C, 2 + 40);
        wr16(BOSS_STAYED, 0);
        wr16(BOSS_STAYS, 1);
    }
    uint16_t y = rd16(BOSS_Y) & 0xFFF;
    bool below = y & 0xF00;
    charge(0x04FA1A, 58);
    wr16(BOSS_Y, y);
    if (!below)
        charge(0x04FA30, 2 + 30);
    if (!below && y >= 0x50) {
        charge(0x04FA48, 84);
        boss_next_leg();
        wr16(BOSS_LEG_Y, y);
    } else {
        charge(0x04FA3C, (below ? 0 : 2) + 52);
        add32(BOSS_Y, 0x20000);
    }
}

/* $4F6A2: the leg it's on. After the last it goes on from the second. */
static void boss3_move(void)
{
    enum { STAMPS = 10, RISES, ENTERS, LAST = 0x1B };
    static const struct {
        uint8_t does;  /* one of these, or which of its swings */
        uint32_t call; /* the original's bsr to it, if its table doesn't have it itself */
    } Leg[LAST + 1] = {{ENTERS, 0},
                       {0, 0},
                       {1, 0},
                       {2, 0},
                       {STAMPS, 0},
                       {RISES, 0},
                       {3, 0},
                       {4, 0},
                       {STAMPS, 0},
                       {RISES, 0x04FB18},
                       {5, 0},
                       {6, 0},
                       {STAMPS, 0},
                       {RISES, 0x04FBDA},
                       {7, 0},
                       {0, 0x04FC38},
                       {1, 0x04FC3E},
                       {STAMPS, 0},
                       {RISES, 0x04FC4A},
                       {2, 0x04FC50},
                       {3, 0x04FC56},
                       {4, 0x04FC5C},
                       {5, 0x04FC62},
                       {8, 0},
                       {STAMPS, 0},
                       {RISES, 0x04FCC8},
                       {9, 0},
                       {7, 0x04FD28}};
    uint32_t leg = rd16(BOSS_LEG), call = Leg[leg].call;
    charge(0x04F6A2, 64);
    if (call)
        charge(call, 18);
    switch (Leg[leg].does) {
    case ENTERS:
        boss3_enters();
        break;
    case STAMPS:
        boss3_stamps();
        break;
    case RISES:
        boss3_rises();
        break;
    default:
        boss3_swings(Leg[leg].does);
    }
    if (leg == LAST) {
        charge(0x04FD2C, 26);
        if (rd16(SWING_DONE)) {
            charge(0x04FD36, 2 + 40);
            wr16(BOSS_LEG, 1);
            wr16(BOSS_STAYS, 0);
        }
        charge(0x04FD44, 16);
    } else if (call)
        charge(call + 4, 16);
}

/* A tile, in the colours that are there. */
static void boss3_tile(uint32_t at, uint32_t tile) { wr16(at, (rd16(at) & 0xF000) | rd16(tile)); }

/* Two columns of n of them. blk is where the original's loop starts. */
static void boss3_tiles(uint32_t blk, uint32_t dst, uint32_t tiles, uint32_t n)
{
    charge(blk, 4);
    for (uint32_t i = 0; i < 2 * n; i++) {
        charge(blk + 0x02, 58);
        boss3_tile(dst + 0x20 * (i / n) + 2 * (i % n), tiles + 2 * i);
        if (i == n - 1)
            charge(blk + 0x18, 2 + 16);
        charge(blk + 0x1E, 18);
    }
}

/* $4FFBC: its ears, up or down, every four ticks. */
static void boss3_ears(void)
{
    uint16_t clock = rd16(BOSS_RESTED);
    charge(0x04FFBC, 54);
    if (!clock)
        charge(0x04FFD4, 2 + 34);
    else {
        charge(0x04FFE4, 18);
        if (clock != 4) {
            charge(0x04FFEC, 2 + 18);
            if (clock == 8) {
                charge(0x04FFF4, 2 + 20);
                wr16(BOSS_RESTED, 0xFFFF);
            }
            charge(0x04FFFC, 16);
            return;
        }
        charge(0x04FFFE, 24);
    }
    uint32_t tiles = clock ? 0x05006A : 0x050042;
    charge(0x05000A, 4);
    for (uint32_t i = 0; i < 10; i++) {
        uint32_t at = EARS + 0x20 * (i / 5) + 2 * (i % 5);
        charge(0x05000C, 94);
        boss3_tile(at, tiles + 2 * i);
        boss3_tile(at + 0xC0, tiles + 0x14 + 2 * i);
        if (i == 4)
            charge(0x05002E, 2 + 32);
        charge(0x05003A, 18);
    }
    charge(0x050040, -2 + 16);
}

/* $50502: when to spawn, as in shape_step, but its time stands still while it comes down and
   stamps. */
static void boss3_shape(void)
{
    static const uint8_t Still[6] = {0, 4, 8, 0xC, 0x11, 0x18};
    charge(0x050502, 26);
    if (!rd16(SHAPE_ON)) {
        charge(0x05050C, 2 + 40);
        wr16(SPAWN_COUNT, 0);
        add16(SHAPE_ON, 1);
    }
    uint32_t shape = rd16(SHAPE), leg = rd16(BOSS_LEG), i = 0;
    charge(0x050518, 84);
    wr16(SHAPE_LEN, rd16(0x0504F6 + 2 * shape));
    while (leg != Still[i] && ++i < 6)
        charge(0x05052A + 12 * i, 2 + 30);
    if (i < 6) {
        charge(0x050572, (i == 5 ? 2 : 0) + 30);
        add16(SHAPE_CLOCK, 0xFFFF);
    } else {
        charge(0x05057C, 60);
        if (!(shape & 1)) {
            charge(0x05058E, 76);
            if (rd16(0x0505FC + 2u * rd16(SHAPE_NEXT)) != rd16(SHAPE_CLOCK)) {
                charge(0x0505AA, 2 + 16);
                return;
            }
            charge(0x0505AC, 60);
            wr16(SPAWNED, 1);
            wr16(SPAWN_DUE, 1);
            add16(SHAPE_NEXT, 1);
        }
    }
    charge(0x0505C2, 42);
    if (rd16(SHAPE_CLOCK) != rd16(SHAPE_LEN)) {
        charge(0x0505D2, 2 + 16);
        return;
    }
    boss_shape_next();
}

/* $50268: its trunk goes up for a spawn, and down again after $10 ticks. */
static void boss3_trunk(void)
{
    charge(0x050268, 38);
    if (!rd16(SPAWNED)) {
        charge(0x050278, 2 + 16);
        return;
    }
    charge(0x05027A, 30);
    if (rd16(SPAWNED) != 2) {
        charge(0x050286, 2 + 40);
        wr16(BOSS_CLOCK, 0);
        add16(SPAWNED, 1);
    }
    charge(0x050292, 30);
    bool down = rd16(BOSS_CLOCK) == 0x10;
    charge(down ? 0x0502A8 : 0x05029E, down ? 32 : 2 + 22);
    if (down)
        wr16(SPAWNED, 0);
    boss3_tiles(0x0502B4, TRUNK, down ? 0x0502E8 : 0x0502FC, 5);
    charge(0x0502D8, -2 + 26);
    if (rd16(SPAWN_DUE)) {
        charge(0x0502E2, 2 + 18);
        spawn();
    }
    charge(0x0502E6, 16);
}

/* $50092: its eyes, which blink every so often, or show a blow while it flashes. What the
   original has for the other rounds' BOSS_ACTS is left out: it's 0 here. So is what comes $10
   ticks into a blow, as that's over by then. */
static void boss3_eyes(void)
{
    uint32_t tiles;
    charge(0x050092, 38);
    if (rd16(BOSS3_STRUCK)) {
        charge(0x0500A2, 2 + 30);
        if (rd16(BOSS3_STRUCK) != 2) {
            charge(0x0500AE, 2 + 40);
            wr16(BOSS_MOVED, 0);
            add16(BOSS3_STRUCK, 1);
        }
        charge(0x0500BA, 30);
        if ((int16_t)rd16(BOSS_MOVED) >= 0x10) {
            charge(0x0500C6, 2 + 40);
            wr16(BOSS3_STRUCK, 0);
            wr16(BOSS_MOVED, 0xFFFF);
        }
        charge(0x0500D4, 30);
        charge(0x0500EA, 30);
        bool late = (int16_t)rd16(BOSS_MOVED) >= 8;
        charge(late ? 0x0500F6 : 0x050100, (late ? 2 : 0) + 22);
        tiles = late ? 0x0501F8 : 0x0501F0;
    } else {
        static const uint8_t At[5] = {0, 8, 0x10, 0x18, 0xB0};
        uint16_t clock = rd16(BOSS_MOVED);
        uint32_t i = 0;
        charge(0x05010A, 26);
        charge(0x050128, 30);
        while (clock != At[i] && ++i < 5)
            charge(0x05012C + 8 * i, 2 + 18);
        if (i == 5) {
            charge(0x050154, 2 + 16);
            return;
        }
        if (i == 4) {
            charge(0x050156, 36);
            wr16(BOSS_MOVED, 0xFFFF);
            return;
        }
        charge(i & 1 ? 0x05016A : 0x050160, i & 1 ? 12 : 22);
        tiles = i & 1 ? 0x0501D8 : 0x0501E0;
    }
    boss3_tiles(0x050170, EYES, tiles, 2);
    charge(0x050194, -2 + 30);
    bool beaten = false, lit = false;
    if (rd16(BOSS3_STRUCK) == 2) {
        charge(0x0501A0, 2 + 26);
        beaten = rd16(BOSS_BEATEN);
        if (beaten) {
            charge(0x0501C6, 42);
            boss_tiles(EYES, BOSS3_EYES_BEATEN);
            charge(0x0501D6, 10);
        } else
            charge(0x0501AA, 2 + 34);
        lit = beaten || !(rd16(BOSS_MOVED) & 2);
    }
    charge(lit ? 0x0501B8 : 0x0501C0, (lit && !beaten ? 2 : 0) + 18);
    boss3_colour(lit);
    if (lit)
        charge(0x0501BC, 10);
    charge(0x0501C4, 16);
}

/* $4F644: the third special round's, once a tick. */
void boss3_step(void)
{
    charge(0x04F644, 26);
    if (rd16(BOSS_BEATEN)) {
        charge(0x04F64E, 2 + 10);
        boss_end_step();
        return;
    }
    charge(0x04F652, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x04F660, 2 + 18);
        objects_hide_1();
        charge(0x04F664, 18);
        objects_hide_2();
        charge(0x04F666, 20);
        add16(BOSS_ON, 1);
    }
    charge(0x04F66C, 18);
    boss3_hit();
    charge(0x04F670, 18);
    boss3_move();
    charge(0x04F674, 18);
    boss3_ears();
    charge(0x04F678, 18);
    boss3_shape();
    charge(0x04F67C, 18);
    boss3_trunk();
    charge(0x04F680, 18);
    boss3_eyes();
    charge(0x04F684, 196);
    add16(BOSS_RESTED, 1);
    add16(BOSS_MOVED, 1);
    add16(BOSS_CLOCK, 1);
    add16(SHAPE_CLOCK, 1);
}

/* The last boss, a horned demon, in the fourth special round to the seventh: a form in each,
   which turns into the next one. On layer 2 too. The first two send nothing out. What the
   original has here for a case that never comes up is left out: BOSS_BEATEN, 4 in BOSS_DOING, and
   the first one's legs above 8. */
#define FORM_CLOCK 0x0F5D28u            /* a fifth one, with BOSS_RESTED to SHAPE_CLOCK */
#define FORM_DAMAGE (PART_DAMAGE + 6)   /* a word a form */
#define FORM_FACE (SCROLL2_RAM + 0xF8)  /* the first one's, 2 by 2 tiles */
#define FORM_BODY (SCROLL2_RAM + 0xC4)  /* the middle of the second one's, 4 by 4 */
#define FORM_PAGE (SCROLL2_RAM + 0x800) /* a picture to turn from, or into, below BOSS_Y $100 */
#define FACES_DRAWN 0x0F5D2Cu           /* three words: 1 for the face that's there */
#define LEAPS 0x0F5D32u        /* so far: with two players there, it's after each in turn */
#define AFTER_PLAYER 0x0F5D34u /* the one it's after, 1 or 2 */

/* What there is to draw. Below FORM_STRUCK it's a face or a move of the form's own. */
enum form_doing { FORM_STRUCK = 3, FORM_DRAWN = 5 };

/* $54B42, $54FBC: a blow. The one that's enough has the form leave. The first one's points for
   that go to the first player, whoever's it was, as SPECIAL_HIT is -1 by then; the second one
   gives none. */
static void form_hit(bool form2)
{
    uint32_t blk = form2 ? 0x054FBC : 0x054B42, damage = FORM_DAMAGE + 2u * form2;
    uint16_t hit = rd16(SPECIAL_HIT);
    charge(blk, 122);
    if (hit)
        charge(blk + 0x0E, 2 + 30);
    if (hit && hit != 0xFFFF) {
        charge(blk + 0x1A, 2 + 30);
        charge(blk + 0x26, 2 + 30);
    }
    if (!hit || (hit != 0xFFFF && rd16(BOSS_DOING) == FORM_STRUCK)) {
        charge(blk + (form2 ? 0x80 : 0x7A), 20);
        wr16(SPECIAL_HIT, 0);
    } else if (hit != 0xFFFF) {
        charge(blk + 0x32, 2 + 64);
        add16(damage, hit & 0xF);
        uint16_t limit = boss_limit();
        charge(blk + 0x48, 26);
        wr16(BOSS_DOING, FORM_STRUCK);
        if ((int16_t)limit > (int16_t)rd16(damage)) {
            charge(blk + 0x52, 2 + (form2 ? 50 : 30));
            if (form2) {
                wr16(BOSS_ACTS, 0);
                blk = 0x054B42; /* it ends in the first one's code */
                form2 = false;
            }
        } else {
            charge(blk + (form2 ? 0x64 : 0x5E), 70);
            wr16(BOSS_LEG, form2 ? 0x1F : 4);
            wr16(SPECIAL_HIT, 0xFFFF);
        }
    }
    charge(blk + (form2 ? 0x86 : 0x80), 116);
}

/* $54E74: 4 by 4 tiles, in the last boss's own colours or the blow's. */
static void form_tiles(uint32_t dst, uint32_t tiles)
{
    bool lit = rd16(PART_LIT);
    charge(0x054E74, 8);
    for (uint32_t i = 0; i < 16; i++) {
        charge(0x054E78, 34);
        charge(lit ? 0x054E84 : 0x054E8C, (lit ? 2 : 0) + 18);
        charge(0x054E94, 34);
        wr16(dst + 0x20 * (i / 4) + 2 * (i % 4), rd16(tiles + 2 * i) | (lit ? 0xC000 : 0xB000));
        if (i % 4 == 3)
            charge(0x054EA2, 2 + 20);
        charge(0x054EAA, 18);
    }
    charge(0x054EB0, -2 + 16);
}

/* $54D4A, $55F3A: struck, it flashes for $20 ticks. */
static void form_struck(bool form2)
{
    uint32_t entry = form2 ? 0x055F3A : 0x054D4A, blk = form2 ? 0x055F70 : 0x054D7A;
    uint16_t leg = rd16(BOSS_LEG);
    charge(entry, 30);
    if (leg >= (form2 ? 0x1F : 6)) {
        charge(blk + 0x5A, 16);
        return;
    }
    charge(entry + 0x0C, 2 + 26);
    if (!rd16(BOSS_ACTS)) {
        charge(entry + 0x16, 2 + 58);
        wr16(BOSS_MOVED, 0);
        wr16(SOUND_REQUEST, 0x223);
        blow_points(0x050310, rd16(SPECIAL_HIT), 0x100);
        charge(form2 ? 0x055F62 : 0x054D72, form2 ? 40 : 20);
        if (form2)
            wr16(SPECIAL_HIT, 0);
        wr16(BOSS_ACTS, 1);
    }
    uint16_t clock = rd16(BOSS_MOVED);
    charge(blk, 54);
    if (!(clock & 2))
        charge(blk + 0x16, 2 + 20);
    wr16(PART_LIT, !(clock & 2));
    charge(blk + 0x1E, 34);
    if (clock != 1)
        charge(blk + 0x2C, 2 + 18);
    if (clock == 0x20) {
        charge(blk + 0x34, 2 + 90);
        wr16(PART_LIT, 0);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_MOVED, 0);
        if (form2 || leg != 4) { /* the first one beaten, it flashes till it's out of sight */
            charge(blk + 0x52, 2 + 20);
            wr16(BOSS_DOING, form2 ? 0 : FORM_DRAWN);
        }
        charge(blk + 0x5A, 16);
        return;
    }
    charge(blk + 0x5C, 42);
    if (form2)
        form_tiles(FORM_BODY, 0x055FDE);
    else
        boss_tiles(FORM_FACE, 0x054DE8);
    charge(blk + 0x6C, 16);
}

/* It turns into the next form: the picture at the top of layer 2 and the one at y take turns, for
   so many ticks each. */
static void form_turns(uint32_t blk, uint16_t ticks, uint16_t y, int16_t until)
{
    if (!rd16(BOSS_STAYS)) {
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_RESTED, 0);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_STAYS, 1);
    }
    charge(blk, 34);
    if (rd16(BOSS_CLOCK) == ticks) {
        bool other = rd16(BOSS_ACTS);
        charge(blk + 0x0E, 2 + 46);
        wr16(BOSS_CLOCK, 0);
        charge(blk + (other ? 0x32 : 0x1E), (other ? 0 : 2) + 58);
        wr32(BOSS_Y, other ? (uint32_t)y << 16 : 0);
        wr16(BOSS_ACTS, !other);
        charge(blk + 0x46, 30);
        if ((int16_t)rd16(BOSS_RESTED) >= until) {
            charge(blk + 0x52, 2 + 80);
            boss_next_leg();
            wr16(BOSS_ACTS, 0);
            wr16(BOSS_DOING, 0);
        }
    }
    charge(blk + 0x6A, 16);
}

/* On to the next form, and its round. */
static void form_over(uint32_t blk)
{
    charge(blk, 76);
    add16(SPECIAL_ROUND, 1);
    wr16(BOSS_ON, 0);
    wr16(BOSS_LEG, 0);
}

/* What a form's move starts with, at blk: BOSS_CLOCK from 0. */
static void form_acts(uint32_t blk)
{
    charge(blk, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(blk + 0x0A, 2 + 40);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_ACTS, 1);
    }
}

/* What each form's step ends with, in a block that charges c. */
static void form_clocks(uint32_t blk, unsigned c)
{
    charge(blk, c);
    add16(BOSS_RESTED, 1);
    add16(BOSS_MOVED, 1);
    add16(BOSS_CLOCK, 1);
    add16(SHAPE_CLOCK, 1);
    add16(FORM_CLOCK, 1);
}

/* The first form: it hops along after a player, and now and then leaps at one. */

/* $549EC, and then the original's test, at blk, for who it is: whether it's to the left of the
   player it's after, and how far off. */
static bool boss4_aims(uint32_t blk, uint16_t *away)
{
    bool on = rd16(PLAYER_SPRITES + TILE), on2 = rd16(PLAYER_SPRITES + 0x10 + TILE);
    uint16_t x = (uint16_t)(0x80 - rd16(BOSS_X)) & 0xFFF;
    charge(0x0549EC, 34);
    if (on)
        charge(0x0549FA, 2 + 34);
    if (on && on2)
        charge(0x054A08, 2 + 30);
    bool player2 = !on || (on2 && !(rd16(LEAPS) & 1));
    charge(player2 ? 0x054A14 : 0x054A1E, (on && player2 ? 2 : 0) + 36);
    wr16(AFTER_PLAYER, player2 ? 2 : 1);

    uint16_t to = rd16(PLAYER_SPRITES + 0x10u * player2 + X);
    bool left = (int16_t)x < (int16_t)to;
    charge(blk, 30);
    charge(blk + (player2 ? 0x1E : 0x0C), (player2 ? 0 : 2) + 34);
    if (!left)
        charge(blk + (player2 ? 0x2C : 0x1A), 2 + 10);
    *away = (uint16_t)(left ? to - x : x - to);
    return left;
}

/* $54BC8: its face, by how far on in the jump it is. */
static void boss4_looks(void)
{
    static const uint32_t Look[3] = {0x054BF6, 0x054C30, 0x054C5E};
    int16_t at = (int16_t)rd16(SWING_AT);
    uint32_t n;
    unsigned extra = 0;
    charge(0x054BC8, 30);
    if (rd16(BOSS_DOING) != FORM_STRUCK) {
        charge(0x054BD4, 2 + 30);
        charge(0x054BE0, 2 + 26);
        if (rd16(SWING_BACK)) {
            n = at >= 0x50 ? 0 : at >= 0x30 ? 1 : 2;
            charge(0x054C8C, 30);
            if (n)
                charge(0x054C98, 2 + 30);
            if (n == 2)
                charge(0x054CA2, -2 + 10);
        } else {
            n = at < 0x30 ? 0 : at < 0x50 ? 1 : 2;
            charge(0x054BEA, 2 + 30);
            if (n)
                charge(0x054C24, 30);
            extra = n < 2 ? 2 : 0;
        }
        charge(Look[n], extra + 26);
        if (!rd16(FACES_DRAWN + 2 * n)) {
            charge(Look[n] + 0x0A, 2 + 90);
            wr16(BOSS_DOING, (uint16_t)n);
            for (uint32_t i = 0; i < 3; i++)
                wr16(FACES_DRAWN + 2 * i, i == n);
        }
    }
    charge(0x054CA4, 16);
}

/* $546DC: a hop towards the player. */
static void boss4_hops(void)
{
    uint16_t away;
    charge(0x0546DC, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(0x0546E6, 2 + 122);
        wr16(SWING_SIZE, 5);
        wr32(SWING_SPEED, 0x30000);
        charge(0x054A28, 66);
        bool left = boss4_aims(0x054A3C, &away);
        charge(left ? 0x054A90 : 0x054A6C, left ? 84 : 94);
        swing_set(left ? 0 : 0x80, left ? 0x81 : 0xFF, left ? -0x20 : 0x20, 0, !left);
        charge(0x054AB0, 36);
        charge(0x054710, 20);
    }
    charge(0x054718, 18);
    boss4_looks();
    charge(0x05471C, 10);
    swing_go();
}

/* $54782: a leap, long enough to come down on the player, or nearly. */
static void boss4_leaps(void)
{
    uint16_t away;
    charge(0x054782, 18);
    charge(0x0548DC, 98);
    if (!rd16(BOSS_STAYS)) {
        charge(0x0548EA, 2 + 50);
        bool left = boss4_aims(0x0548FC, &away);
        charge(left ? 0x054934 : 0x05492C, left ? 30 : 22);
        charge(0x054940, 102);
        wr32(SWING_SPEED, 0x20000);
        charge(0x054AB6, 74);
        boss4_aims(0x054ACC, &away);
        charge(left ? 0x054B20 : 0x054AFC, 106);

        int n = 1; /* $5497E: 8 to its circle's radius for each $10 of the way */
        charge(0x05497E, 38);
        for (;; n++) {
            uint32_t blk = 0x05497C + 0xC * (uint32_t)n;
            charge(0x0549C6, 26);
            charge(left ? 0x0549DC : 0x0549D0, left ? 24 : 2 + 34);
            charge(0x0549E4, 36);
            if (n == 6)
                break;
            charge(blk, 18);
            if ((int16_t)away <= 0x10 * n)
                break;
            charge(blk + 0x08, 2 + 18);
        }
        charge(0x0549C4, 16);
        swing_set(left ? 0 : 0x80, left ? 0x80 : 0, left ? -8 * n : 8 * n, 0, !left);
        wr16(LEAP_SIZE, (uint16_t)n);
        if (!left)
            charge(0x054B1C, 10);
        charge(0x054B40, 16);
        charge(0x054962, 40);
        add16(LEAPS, 1);
    }
    charge(0x054970, 18);
    boss4_looks();
    charge(0x054974, 18);
    swing_go();
    charge(0x054978, 92);
    charge(0x054786, 16);
}

/* $54720: on the ground, every other tick. For 300 ticks it hops, then for 60 it leaps. */
static void boss4_rests(void)
{
    int16_t clock = (int16_t)rd16(FORM_CLOCK);
    charge(0x054720, 42);
    if (!(rd16(BOSS_RESTED) & 1)) {
        charge(0x054732, 2 + 16);
        return;
    }
    charge(0x054734, 86);
    boss_keep_place();
    if (clock < 300) {
        charge(0x054754, 2 + 30);
        wr16(BOSS_LEG, 0);
    } else {
        charge(0x054760, 30);
        if (clock != 360)
            charge(0x05476C, 2 + 10);
        if (clock > 360)
            charge(0x054770, 2 + 10);
        else {
            if (clock == 360) {
                charge(0x054774, 20);
                wr16(FORM_CLOCK, 0);
            }
            charge(0x05477A, 20);
            add16(BOSS_LEG, 1);
        }
    }
    charge(0x054780, 16);
}

/* $5469C: the leg it's on: a jump, a rest, and from 4 on what comes once it's beaten. It goes
   up out of sight, comes down again, and turns into the second form. */
static void boss4_move(void)
{
    charge(0x05469C, 64);
    switch (rd16(BOSS_LEG)) {
    case 0:
        boss4_hops();
        break;
    case 1:
        boss4_rests();
        break;
    case 2:
        boss4_leaps();
        break;
    case 3:
        charge(0x054788, 50);
        wr16(BOSS_LEG, 1);
        if ((int16_t)rd16(FORM_CLOCK) >= 360) {
            charge(0x05479C, 2 + 20);
            wr16(FORM_CLOCK, 0);
        }
        charge(0x0547A2, 16);
        break;
    case 4:
        charge(0x0547A4, 66);
        add32(BOSS_Y, 0x50000);
        if ((int16_t)rd16(BOSS_Y) >= 0xF0) {
            charge(0x0547BA, 2 + 40);
            boss_next_leg();
        }
        charge(0x0547C6, 16);
        break;
    case 5: /* both forms' pictures as they're to be, one a page from the other */
        charge(0x0547C8, 38);
        wr16(BOSS_X, 0);
        charge(0x054E0A, 42);
        boss_tiles(FORM_FACE, 0x054E1C);
        charge(0x054E1A, 16);
        charge(0x0547D4, 18);
        charge(0x054E24, 38);
        boss_tiles(FORM_PAGE + 0xE6, 0x054D40);
        charge(0x054E32, 16);
        charge(0x0547D8, 38);
        wr16(PART_LIT, 0);
        charge(0x054E68, 24);
        form_tiles(FORM_BODY, 0x054ED2);
        charge(0x0547E2, 104);
        wr32(BOSS_Y, 0x2300000);
        wr16(BOSS_FRAME, 0);
        boss_next_leg();
        break;
    case 6:
        charge(0x054802, 66);
        add32(BOSS_Y, (uint32_t)-0x8000);
        if ((int16_t)rd16(BOSS_Y) <= 0x200) {
            charge(0x054818, 2 + 68);
            wr32(BOSS_Y, 0x200); /* the original means $200, but has the next form's at once */
            boss_next_leg();
        }
        charge(0x05482E, 16);
        break;
    case 7:
        charge(0x054830, 26);
        if (!rd16(BOSS_STAYS))
            charge(0x05483A, 2 + 80);
        form_turns(0x054854, 4, 0x200, 0x74);
        break;
    default:
        charge(0x0548C0, 18);
        charge(0x054E34, 38);
        boss_tiles(FORM_PAGE + 0xE6, 0x054E1C);
        charge(0x054E42, 16);
        charge(0x0548C4, 18);
        charge(0x054E0A, 42);
        boss_tiles(FORM_FACE, 0x054E1C);
        charge(0x054E1A, 16);
        form_over(0x0548C8);
    }
}

/* $54CA6 */
static void boss4_draw(void)
{
    uint16_t doing = rd16(BOSS_DOING);
    charge(0x054CA6, 30);
    charge(0x054CB4, 64);
    if (doing == FORM_STRUCK)
        form_struck(false);
    else if (doing == FORM_DRAWN)
        charge(0x054CE0, 16);
    else {
        uint32_t blk = 0x054CE2 + 0x22u * doing;
        charge(blk, 42);
        boss_tiles(FORM_FACE, blk + 0x1A);
        charge(blk + 0x10, 36);
        wr16(BOSS_DOING, FORM_DRAWN);
    }
}

/* $545EE: the fourth special round's, once a tick. */
void boss4_step(void)
{
    charge(0x0545EE, 26);
    charge(0x054604, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x054612, 2 + 18);
        objects_hide_1();
        charge(0x054616, 18);
        objects_hide_2();
        charge(0x05461A, 80);
        draw_map16_2(0x01B6E6, SCROLL2_RAM, 0xC00);
        charge(0x054632, 132);
        wr16(BOSS_Y, 0);
        wr16(BOSS_X, 0);
        boss_keep_place();
        add16(BOSS_ON, 1);
    }
    charge(0x054662, 18);
    form_hit(false);
    charge(0x054666, 18);
    boss4_move();
    charge(0x05466A, 26); /* a spawn that's due, for which it does nothing */
    charge(0x054674, (rd16(SPAWN_DUE) ? 2 : 0) + 18);
    boss4_draw();
    form_clocks(0x054678, 216);
}

/* The second form: it flies a round of 31 legs, every other one on a circle, and dives from the
   last few where it comes by above a player. */
#define FLOWN_DOWN 0x0F5D36u /* ticks into a leg that's straight up or down */
#define FLOWN_ALONG 0x0F5D38u
#define DIVE 0x0F5D3Au       /* 1 to start, 2 on the way down, 3 on the way up */
#define DIVE_SPEED 0x0F6006u /* 16.16 a tick */
#define BACK_UP 0x0F600Au    /* 1: it came from below, on its way back to the middle */
#define BACK_LEFT 0x0F600Eu  /* 1: ...and from the right */
#define BOSS5_LEAVES 0x1Fu   /* the leg it's on once it's beaten */
#define BOSS5_GLIDES 0x1Au   /* this leg and every other one after it: when it can dive */
#define BOSS5_BODY_OFF 0x055B36u

enum boss5_doing { FLIES, DIVES, FALLS };

/* $550F8 and the ten like it: a leg on a circle. */
static bool boss5_swings(uint32_t entry)
{
    static const struct {
        uint32_t entry;
        uint8_t from, to;
        int8_t x, y;
        uint8_t back, size;
    } Swing[] = {{0x0550F8, 0, 0x80, -0x10, 0, 0, 4},    {0x0551E8, 0x80, 0xC0, 0x10, 0, 0, 4},
                 {0x05529A, 0xC0, 0, 0, 0x10, 0, 4},     {0x05534C, 0x80, 0x40, 0x10, 0, 1, 4},
                 {0x0553A8, 0x40, 0, 0, -0x10, 1, 4},    {0x05545C, 0, 0xC0, -0x10, 0, 1, 4},
                 {0x055510, 0xC0, 0x80, 0, 0x10, 1, 4},  {0x05556C, 0, 0x40, -0x10, 0, 0, 4},
                 {0x055620, 0x40, 0x80, 0, -0x10, 0, 4}, {0x05579E, 0x40, 0xC0, 0, -8, 1, 3},
                 {0x055864, 0xC0, 0x40, 0, 8, 1, 3}};
    uint32_t i = 0, count = sizeof Swing / sizeof *Swing;
    while (i < count && Swing[i].entry != entry)
        i++;
    if (i == count)
        return false;
    charge(entry, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(entry + 0x0A, 2 + (i ? 208 : 324));
        if (!i) {
            wr16(BOSS_Y, 0);
            wr16(BOSS_X, 0);
            boss_keep_place();
            wr16(SPECIAL_HIT, 0);
        }
        swing_set(Swing[i].from, Swing[i].to, Swing[i].x, Swing[i].y, Swing[i].back);
        wr16(SWING_SIZE, Swing[i].size);
        wr32(SWING_SPEED, i ? 0x40000 : 0x80000);
    }
    charge(entry + (!i ? 0x80 : i < 3 ? 0x56 : 0x58), 10);
    swing_go();
    return true;
}

/* $55B56: whether it's above a player, within 8 pixels, and so dives. */
static void boss5_looks_down(void)
{
    int16_t at = (int16_t)((0x80 - rd16(BOSS_X)) & 0xFF);
    charge(0x055B56, 154);
    for (uint32_t p = 0; p < 2; p++) {
        int16_t x = (int16_t)rd16(PLAYER_SPRITES + 0x10 * p + X);
        bool left = at < x;
        uint32_t blk = p ? left ? 0x055BBA : 0x055BDA : left ? 0x055B7A : 0x055B94;
        if (p)
            charge(0x055BAC, 34);
        charge(blk, left ? 2 + 34 : 30);
        if ((left ? x - at : at - x) <= 8) {
            charge(blk + (left ? 0x0E : 0x0C), 2 + (!p ? 30 : left ? 50 : 40));
            wr16(DIVE, 1);
            if (p)
                wr16(BOSS_ACTS, 0);
            break;
        }
    }
    charge(0x055BF4, 100);
}

/* $55242 and the eight like it: a straight leg, x or y a tick for so many ticks. */
static bool boss5_slides(uint32_t entry)
{
    static const struct {
        uint32_t entry;
        int8_t x, y;
        uint8_t ticks;
    } Slide[] = {{0x055242, 1, 0, 0x30},  {0x0552F4, 0, 2, 0xC},   {0x055404, 0, -2, 0xC},
                 {0x0554B8, -1, 0, 0x28}, {0x0555C8, -1, 0, 0x48}, {0x05567C, 1, 0, 0x5E},
                 {0x055734, 2, 0, 0x38},  {0x0557FA, -2, 0, 0x70}, {0x0558C0, 2, 0, 0x38}};
    uint32_t i = 0, count = sizeof Slide / sizeof *Slide;
    while (i < count && Slide[i].entry != entry)
        i++;
    if (i == count)
        return false;
    uint16_t leg = rd16(BOSS_LEG);
    bool glides = leg >= BOSS5_GLIDES, last = leg == BOSS5_LEAVES - 1;
    uint32_t flown = Slide[i].y ? FLOWN_DOWN : FLOWN_ALONG;
    charge(entry, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(entry + 0x0A, 2 + 40);
        wr16(flown, 0);
        wr16(BOSS_STAYS, 1);
    }
    charge(entry + 0x18, 30);
    if ((int16_t)rd16(flown) < Slide[i].ticks) {
        charge(entry + 0x24, 2 + (glides ? 66 : 72));
        add32(BOSS_X, (uint32_t)Slide[i].x << 16);
        add32(BOSS_Y, (uint32_t)Slide[i].y << 16);
        add16(flown, 1);
    } else {
        charge(entry + (glides ? 0x38 : 0x36), !glides ? 112 : last ? 116 : 96);
        boss_keep_place();
        boss_next_leg();
        if (last)
            wr16(BOSS_LEG, 0);
    }
    if (glides) {
        uint32_t blk = entry + (last ? 0x5E : 0x58);
        charge(blk, 30);
        if (rd16(BOSS_LEG) == leg) {
            charge(blk + 0x0C, 2 + 18);
            boss5_looks_down();
        }
        charge(blk + 0x10, 16);
    }
    return true;
}

/* $5517C, $556D4: down to $F90, and up again to the top of its round. */
static void boss5_crosses(bool up)
{
    uint32_t entry = up ? 0x0556D4 : 0x05517C;
    charge(entry, 26);
    if (!rd16(BOSS_STAYS)) {
        charge(entry + 0x0A, 2 + 20);
        wr16(BOSS_STAYS, 1);
    }
    uint16_t y = rd16(BOSS_Y) & 0xFFF;
    bool below = y & 0xF00;
    charge(entry + 0x12, 58);
    wr16(BOSS_Y, y);
    if (below && !up)
        charge(entry + 0x28, 2 + 30);
    if (up ? below : !below || y > 0xF90) {
        charge(entry + (up ? 0x28 : 0x34), (below ? 2 : 0) + 52);
        add32(BOSS_Y, up ? 0x20000 : (uint32_t)-0x40000);
        return;
    }
    charge(entry + (up ? 0x34 : 0x40), 140);
    wr32(BOSS_Y, up ? 0 : 0xF900000);
    boss_keep_place();
    boss_next_leg();
}

/* A coordinate's part of $55930: 2 a tick to where it's to be, which it doesn't go past. back is
   set where it comes from below or the right, for the test to know. */
static void boss5_nears(uint32_t at, uint32_t back, uint16_t to, bool below)
{
    bool y = at == BOSS_Y;
    uint32_t blk = y ? 0x055940 : 0x0559B0;
    charge(blk + (below ? 0 : 0x12), below ? 2 + 50 : y ? 20 : 46);
    add16(at, below ? 2 : 0xFFFE);
    if (below)
        wr16(back, 1);
    if (y)
        charge(0x055958, 26);
    else if (below)
        return;
    int16_t now = (int16_t)rd16(at);
    bool was = rd16(back), past = was ? now >= (int16_t)to : now <= (int16_t)to;
    uint32_t test = blk + (was ? 0x3C : 0x22);
    charge(test, (was ? 0 : 2) + 30);
    if (past) {
        charge(test + 0x0C, 2 + 38);
        wr32(at, (uint32_t)to << 16);
    }
}

/* $55930: beaten, it goes back to the middle. */
static void boss5_leaves(void)
{
    uint16_t y = rd16(BOSS_Y), x = rd16(BOSS_X);
    charge(0x055930, 30);
    if (y != 0xFA0) {
        charge(0x05593C, 2 + 10);
        boss5_nears(BOSS_Y, BACK_UP, 0xFA0, (int16_t)y < 0xFA0);
    }
    charge(0x055996, 30);
    if (x) {
        charge(0x0559A2, 2 + 34);
        boss5_nears(BOSS_X, BACK_LEFT, 0, x & 0xF00);
    }
    charge(0x055A06, 30);
    if (rd16(BOSS_Y) == 0xFA0) {
        charge(0x055A12, 2 + 30);
        if (!rd16(BOSS_X)) {
            charge(0x055A1E, 2 + 60);
            boss_next_leg();
            wr16(BOSS_DOING, FORM_DRAWN);
        }
    }
    charge(0x055A34, 16);
}

/* $55BFA: a dive, faster and faster, to $F80, and up again to where it left its leg. */
static void boss5_dives(void)
{
    uint16_t leg = rd16(BOSS_LEG);
    bool struck = rd16(BOSS_DOING) == FORM_STRUCK;
    charge(0x055BFA, 30);
    if (leg >= BOSS5_LEAVES) {
        charge(0x055C06, 2 + 36);
        wr16(DIVE, 0);
        return;
    }
    charge(0x055C0E, 30);
    if (rd16(DIVE) == 1) {
        charge(0x055C1A, 2 + 68);
        wr32(DIVE_SPEED, 0x10000);
        wr16(BOSS_ACTS, 0);
        add16(DIVE, 1);
    }
    charge(0x055C30, 30);
    if (rd16(DIVE) != 3) {
        uint16_t y = rd16(BOSS_Y) & 0xFFF;
        bool below = y & 0xF00;
        charge(0x055C3C, 2 + 30);
        if (!struck) {
            charge(0x055C48, 2 + 20);
            wr16(BOSS_DOING, DIVES);
        }
        charge(0x055C50, 58);
        wr16(BOSS_Y, y);
        if (below)
            charge(0x055C66, 2 + 30);
        if (!below || y > 0xF80) {
            charge(0x055C72, (below ? 2 : 0) + 122);
            add32(BOSS_Y, 0u - rd32(DIVE_SPEED));
            add32(DIVE_SPEED, 0x1000);
            if ((int32_t)rd32(DIVE_SPEED) >= 0x2C000) {
                charge(0x055C96, 2 + 30);
                if (!struck) {
                    charge(0x055CA2, 2 + 20);
                    wr16(BOSS_DOING, FALLS);
                }
            }
            charge(0x055CAA, 16);
        } else {
            charge(0x055CAC, 78);
            wr32(BOSS_Y, 0xF800000);
            add16(DIVE, 1);
            if (!struck) {
                charge(0x055CC8, 2 + 40);
                wr16(BOSS_DOING, FLIES);
                wr16(BOSS_ACTS, 0);
            }
            charge(0x055CD6, 16);
        }
        return;
    }
    static const struct {
        uint32_t test, there;
        uint16_t y;
    } Top[3] = {{0x055D12, 0x055D1C, 0}, {0x055D28, 0x055D32, 0xFF0}, {0x055D3E, 0x055D50, 0xFFF}};
    uint32_t i = (leg - BOSS5_GLIDES) / 2u; /* it dives from three legs only */
    charge(0x055CD8, 90);
    add32(BOSS_Y, 0x10000);
    uint16_t y = rd16(BOSS_Y) & 0xFFF;
    if (i)
        charge(0x055CF8, 2 + 30);
    if (i == 2)
        charge(0x055D04, 2 + 30);
    charge(Top[i].test, 18);
    bool there = i == 0 ? y < 0xE00 : i == 1 ? y >= 0xFF0 : y == 0xFFF;
    if (i == 2 && !there) {
        charge(0x055D46, 2 + 18);
        there = !y;
    }
    if (!there) {
        charge(Top[i].there - 2, 2 + 16);
        return;
    }
    charge(Top[i].there, 30);
    wr16(BOSS_Y, Top[i].y);
    charge(0x055D5C, 36);
    wr16(DIVE, 0);
}

/* $55048: a dive, or the leg it's on. */
static void boss5_move(void)
{
    charge(0x055048, 26);
    if (rd16(DIVE)) {
        charge(0x055052, 2 + 10);
        boss5_dives();
        return;
    }
    uint32_t entry = rd32(0x05506C + 4u * rd16(BOSS_LEG));
    charge(0x055058, 64);
    if (boss5_swings(entry) || boss5_slides(entry))
        return;
    switch (entry) {
    case 0x05517C:
    case 0x0556D4:
        boss5_crosses(entry == 0x0556D4);
        break;
    case 0x055930:
        boss5_leaves();
        break;
    case 0x055A36: /* its own picture, lit, a page from where the third form's goes */
        charge(0x055A36, 58);
        wr16(BOSS_X, 0);
        wr16(PART_LIT, 1);
        charge(0x054E44, 42);
        form_tiles(FORM_PAGE + 0xCC, 0x055FDE);
        charge(0x054E54, 16);
        charge(0x055A4A, 124);
        wr16(PART_LIT, 0);
        wr32(BOSS_Y, 0x1E00000);
        wr16(BOSS_FRAME, 2);
        boss_next_leg();
        break;
    case 0x055A70:
        charge(0x055A70, 26);
        if (!rd16(BOSS_STAYS)) {
            charge(0x055A7A, 2 + 80);
            draw_map16_2(0x01BAE6, SCROLL2_RAM, 0xC00);
            charge(0x055A92, 96);
        }
        form_turns(0x055AB2, 0x10, 0x1E0, 0xD0);
        break;
    default:
        charge(0x055B1E, 18);
        charge(0x054E56, 42);
        form_tiles(FORM_PAGE + 0xCC, BOSS5_BODY_OFF);
        charge(0x054E66, 16);
        form_over(0x055B22);
    }
}

/* $55D94, $55E2A: four pictures of its middle, in turn, as it flies and as it dives. */
static void boss5_flaps(bool dives)
{
    static const struct {
        uint32_t entry, size; /* the original's code for each picture is so long */
        uint32_t tiles[4];
        uint8_t at[4];
    } Flap[2] = {{0x055D94, 0x10, {0x054EB2, 0x054ED2, 0x054EF2, 0x054ED2}, {8, 0x10, 0x18, 0x20}},
                 {0x055E2A, 0x12, {0x055EC0, 0x055EE0, 0x055EC0, 0x054EB2}, {4, 8, 0x10, 0x18}}};
    uint32_t entry = Flap[dives].entry, i = 0;
    form_acts(entry);
    for (; i < 4; i++) {
        charge(entry + 0x18 + 12 * i, (i ? 2 : 0) + 30);
        if (rd16(BOSS_CLOCK) == Flap[dives].at[i])
            break;
    }
    if (i == 4) {
        charge(entry + 0x48, 2 + 16);
        return;
    }
    uint32_t blk = entry + 0x4A + Flap[dives].size * i;
    charge(blk, dives && i < 3 ? 42 : 38);
    form_tiles(FORM_BODY, Flap[dives].tiles[i]);
    if (i < 3)
        charge(blk + Flap[dives].size - 2, 16);
    else {
        charge(blk + 0x0E, dives ? 36 : 56);
        wr16(BOSS_CLOCK, 0);
        if (!dives)
            wr16(BOSS_ACTS, 0);
    }
}

/* $55D64 */
static void boss5_draw(void)
{
    uint16_t doing = rd16(BOSS_DOING);
    charge(0x055D64, 64);
    switch (doing) {
    case FLIES:
    case DIVES:
        boss5_flaps(doing == DIVES);
        break;
    case FALLS:
        charge(0x055F00, 42);
        form_tiles(FORM_BODY, 0x055F1A);
        charge(0x055F10, 36);
        wr16(BOSS_DOING, FORM_DRAWN);
        break;
    case FORM_STRUCK:
        form_struck(true);
        break;
    default:
        charge(0x055D90, 16);
    }
}

/* $54F12: the fifth special round's, once a tick. */
void boss5_step(void)
{
    charge(0x054F12, 26);
    charge(0x054F28, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x054F36, 2 + 18);
        objects_hide_1();
        charge(0x054F3A, 18);
        objects_hide_2();
        charge(0x054F3E, 196);
        wr16(BOSS_FRAME, 1);
        wr16(BOSS_Y, 0);
        wr16(BOSS_X, 0);
        boss_keep_place();
        wr16(BOSS_STAYS, 0);
        wr16(BOSS_DOING, 0);
        wr16(BOSS_ACTS, 0);
        add16(BOSS_ON, 1);
    }
    charge(0x054F82, 18);
    form_hit(true);
    charge(0x054F86, 18);
    boss5_move();
    charge(0x054F8A, 26); /* as in boss4_step */
    charge(0x054F94, (rd16(SPAWN_DUE) ? 2 : 0) + 18);
    boss5_draw();
    form_clocks(0x054F98, 216);
}

/* The third form: it blinks from place to place, ten of them in turn, and at each throws spawns
   from both hands, or at the sides of the screen from the one that's up. They're the third round's,
   but go the way they're thrown, hop twice as high and look different. Left out, as nothing gets
   there: BOSS_BEATEN, a blow in BODY_BEATEN with BOSS6_BEATEN still clear, and round $13's colours
   for the face, which are the other episode's. */
#define BOSS6_DAMAGE (FORM_DAMAGE + 4)
#define BOSS6_STARTED 0x0F5D3Cu /* 1 once its stage is under way */
#define BOSS6_CLOCK 0x0F5D3Eu
#define BOSS6_STAGE 0x0F5D40u
#define CAPE_ON 0x0F5D42u
#define CAPE_CLOCK 0x0F5D44u
#define THROWN 0x0F5D46u /* how many spawns from this place */
#define BOSS6_BEATEN 0x0F5D48u
#define BOSS6_PLACES 0x056246u /* ten X and Y */
#define BOSS6_CAPES 0x056604u  /* two of six tiles, for its hem */
#define BOSS6_FACE_WHOLE 0x056924u
#define BOSS6_FACE_STRUCK 0x056936u
#define BOSS6_ARMS 0x05665Cu  /* three of 2 by 3: up, back, and throwing */
#define BOSS6_HANDS 0x056680u /* ...and for its other hand, 2 by 2 */
#define BOSS6_BODY_BEATEN 0x056A46u

enum boss6_stage { APPEARS, STAYS, VANISHES, AWAY, RISES, TURNS, NEXT_COMES, NEXT_LANDS };
enum boss6_doing { BODY_WHOLE, BODY_THROWS, BODY_STRUCK, BODY_BEATEN, BODY_DRAWN };

/* $56848, and the two like it: whether the place it's at is by a side of the screen. The first of
   the four tests is at blk and charges c, and the others are from next on. */
static bool boss6_aside(uint32_t blk, unsigned c, uint32_t next)
{
    static const uint8_t Aside[4] = {2, 3, 6, 9};
    uint16_t leg = rd16(BOSS_LEG);
    for (uint32_t i = 0; i < 4; i++) {
        charge(i ? next + 12 * (i - 1) : blk, i ? 2 + 30 : c);
        if (leg == Aside[i])
            return true;
    }
    return false;
}

/* $507BC, for spawn(): one from the hand whose turn it is, in a direction of its own. */
static void boss6_throws(uint32_t a)
{
    charge(0x0506C2, 30);
    charge(0x0507B0, 30);
    charge(0x0507BC, 2 + 38);
    add16(THROWN, 1);
    uint16_t n = rd16(THROWN);

    bool aside = boss6_aside(0x050BBE, 30, 0x050BCA), up = aside; /* $50BBE: where that is */
    charge(aside ? 0x050C18 : 0x050BEE, (aside ? 0 : 2) + 30);
    if (n == (aside ? 3 : 8)) {
        charge(aside ? 0x050C24 : 0x050BFA, 2 + 20);
        wr16(SPAWN_DUE, 0);
    }
    if (!aside) {
        charge(0x050C00, 30);
        up = n >= 5;
    }
    charge(up ? 0x050C2A : 0x050C0C, (up ? 0 : 2) + 26);
    charge(0x050C72, 96);
    wr16(SPAWN_X, (uint16_t)((up ? 0x98 : 0x68) - rd16(BOSS_X)) & 0xFF);
    wr16(SPAWN_Y, (uint16_t)((up ? 0x78 : 0x98) - rd16(BOSS_Y)) & 0xFF);

    charge(0x0507C6, 126);
    wr16(a, 0xFFFF);
    wr16(a + O_X, rd16(SPAWN_X));
    wr16(a + O_Y, rd16(SPAWN_Y));
    wr32(a + O_STEP, 0x050FA6);

    boss6_aside(0x050A1C, 126, 0x050A2C); /* $50A1C: which way */
    uint16_t leg = rd16(BOSS_LEG);
    uint32_t way;
    bool left;
    if (aside) {
        bool other = leg == 2 || leg == 6;
        charge(0x050AF8, 30);
        if (leg != 2)
            charge(0x050B04, 2 + 30);
        charge(other ? 0x050B34 : 0x050B10, (other ? 0 : 2) + 122);
        way = other ? 0x050B8E : 0x050BA6;
        left = !other;
    } else {
        charge(0x050A50, 2 + 130);
        way = 0x050AB8;
        left = false;
    }
    wr32(a + O_DX, rd32(way + 8u * (n - 1u)));
    wr32(a + O_DY, rd32(way + 8u * (n - 1u) + 4));
    if (aside)
        charge(0x050B58, 18);
    object_clear(a);
    if (aside) {
        charge(0x050B5C, 30);
        if (leg != 2)
            charge(0x050B68, 2 + 30);
        charge(left ? 0x050B74 : 0x050B7E, (left ? 2 : 0) + 26);
    } else {
        static const uint8_t Left[4] = {1, 2, 5, 6};
        for (uint32_t i = 0; i < 4 && !left; i++) {
            charge(0x050A74 + 12 * i, (i ? 2 : 0) + 30);
            left = n == Left[i];
        }
        charge(left ? 0x050AAE : 0x050AA4, (left ? 0 : 2) + 26);
    }
    wr16(a + O_WHO, left ? 4 : 3);
    charge(0x050B88, 116);
    charge(0x0507F0, 10);
}

/* A blow that's waiting: points, for all but the last. Returns whether it's over with. */
static bool boss6_takes(uint16_t hit)
{
    charge(0x0560C6, 2 + 26);
    if (rd16(BOSS6_BEATEN))
        return false;
    charge(0x0560D0, 2 + 30);
    if (hit == 0xFFFF) {
        charge(0x0560DC, 2 + 10);
        return false;
    }
    charge(0x0560E0, 82);
    wr16(BLOW, hit);
    wr16(BLOW_LANDED, 1);
    charge(0x056100, 2 + 30);
    if (rd16(BOSS_DOING) == BODY_STRUCK)
        return true;
    charge(0x05610C, 2 + 64);
    add16(BOSS6_DAMAGE, hit & 0xFF);
    uint16_t limit = boss_limit();
    charge(0x056122, 26);
    if ((int16_t)limit <= (int16_t)rd16(BOSS6_DAMAGE)) {
        charge(0x056158, 70);
        wr16(BOSS_DOING, BODY_BEATEN);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(BOSS6_BEATEN, 1);
        return false;
    }
    charge(0x05612C, 2 + 34);
    if (!(hit & 0xFF00)) /* an object's stays, for its own step to find */
        return false;
    charge(0x05613A, 2 + 78);
    wr16(BOSS_DOING, BODY_STRUCK);
    wr16(BOSS_ACTS, 0);
    wr16(SOUND_REQUEST, 0x223);
    blow_points(0x050310, hit, 0x100);
    charge(0x056154, 10);
    return true;
}

/* $560B8 */
static void boss6_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT);
    charge(0x0560B8, 122);
    if (!hit || boss6_takes(hit)) {
        charge(0x056174, 20);
        wr16(SPECIAL_HIT, 0);
    }
    charge(0x05617A, 116);
}

/* $51D52: a rocket has struck it, for twice the blow. Returns whether that's the end of it: it
   flies on through while the boss isn't to be struck. */
bool rocket_strikes_boss6(uint32_t a)
{
    charge(0x051D52, 30);
    if (rd16(SPECIAL_HIT) == 0xFFFF)
        return false;
    charge(0x051D5E, 2 + 38);
    wr16(SOUND_REQUEST, 0x223);
    charge(0x051DEA, 68);
    add16(BOSS6_DAMAGE, (uint16_t)(2 * (rd16(BLOW) & 0xF)));
    charge(0x051D6A, 30);
    if (rd16(BOSS_DOING) != BODY_STRUCK) {
        charge(0x051D76, 2 + 40);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, BODY_STRUCK);
    }
    charge(0x051D84, 18);
    charge(0x04D882, 22);
    object_points(a, 0x100);
    charge(0x051D88, 40);
    wr16(BLOW_LANDED, 0);
    uint16_t limit = boss_limit();
    charge(0x051D94, 26);
    if ((int16_t)limit <= (int16_t)rd16(BOSS6_DAMAGE)) {
        charge(0x051D9E, 2 + 80);
        wr16(BOSS_BEATEN_TOO, 1);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(BOSS6_BEATEN, 1);
        wr16(BOSS_DOING, BODY_BEATEN);
    }
    charge(0x051DBE, 30);
    if (rd16(SPECIAL_HIT) != 0xFFFF) {
        charge(0x051DCA, 2 + 30);
        wr16(SPECIAL_HIT, 0);
    }
    return true;
}

static void boss6_next_stage(void)
{
    add16(BOSS6_STAGE, 1);
    wr16(BOSS6_STARTED, 0);
}

static void boss6_place(void)
{
    uint32_t at = BOSS6_PLACES + 8u * rd16(BOSS_LEG);
    wr32(BOSS_X, rd32(at));
    wr32(BOSS_Y, rd32(at + 4));
}

/* Out of sight. */
static void boss6_hide(void)
{
    wr32(BOSS_Y, 0);
    wr32(BOSS_X, 0x1000000);
}

/* $561B8: there every other tick, and not to be struck. */
static void boss6_blinks(void)
{
    charge(0x0561B8, 26);
    if (!rd16(BOSS6_STARTED)) {
        charge(0x0561C2, 2 + 100);
        wr16(FORM_CLOCK, 0);
        wr16(BOSS6_CLOCK, 0);
        wr16(SPAWN_DUE, 0);
        wr16(THROWN, 0);
        add16(BOSS6_STARTED, 1);
    }
    uint16_t clock = rd16(FORM_CLOCK);
    charge(0x0561E0, 50);
    wr16(SPECIAL_HIT, 0xFFFF);
    if (clock == 1) {
        charge(0x056204, 66);
        boss6_hide();
    } else {
        charge(0x0561F4, 2 + 30);
        if (clock == 2) {
            charge(0x05621C, 138);
            wr16(FORM_CLOCK, 0);
            boss6_place();
        } else
            charge(0x056200, 2 + 10);
    }
    charge(0x056296, 30);
    if ((int16_t)rd16(BOSS6_CLOCK) >= 0x30) {
        charge(0x0562A2, 2 + 40);
        boss6_next_stage();
    }
    charge(0x0562AE, 16);
}

/* $562B0: there for $100 ticks, and the last $10 of them not to be struck. */
static void boss6_stays(void)
{
    charge(0x0562B0, 26);
    if (!rd16(BOSS6_STARTED)) {
        charge(0x0562BA, 2 + 70);
        wr16(BOSS6_CLOCK, 0);
        wr16(SPECIAL_HIT, 0);
        if (rd16(BOSS_DOING) == BODY_DRAWN) {
            charge(0x0562D2, 2 + 20);
            wr16(BOSS_DOING, BODY_THROWS);
        }
        charge(0x0562DA, 20);
        add16(BOSS6_STARTED, 1);
    }
    int16_t clock = (int16_t)rd16(BOSS6_CLOCK);
    charge(0x0562E0, 134);
    boss6_place();
    if (clock >= 0xF0) {
        charge(0x056308, 2 + 20);
        wr16(SPECIAL_HIT, 0xFFFF);
    }
    charge(0x056310, 30);
    if (clock >= 0x100) {
        charge(0x05631C, 2 + 60);
        boss6_next_stage();
    }
    charge(0x056330, 16);
}

/* $56338: gone for $18 ticks, and then to the next place. */
static void boss6_away(void)
{
    charge(0x056338, 26);
    if (!rd16(BOSS6_STARTED)) {
        charge(0x056342, 2 + 40);
        wr16(BOSS6_CLOCK, 0);
        add16(BOSS6_STARTED, 1);
    }
    charge(0x05634E, 106);
    wr16(SPECIAL_HIT, 0xFFFF);
    boss6_hide();
    if ((int16_t)rd16(BOSS6_CLOCK) >= 0x18) {
        charge(0x056376, 2 + 90);
        wr16(BOSS6_STAGE, APPEARS);
        wr16(BOSS6_STARTED, 0);
        add16(BOSS_LEG, 1);
        if ((int16_t)rd16(BOSS_LEG) >= 10) {
            charge(0x056394, 2 + 40);
            wr16(BOSS_LEG, 0);
        }
    }
    charge(0x0563A0, 16);
}

/* $563A2: beaten, it goes up out of sight, and to the middle, 2 a tick. */
static void boss6_rises(void)
{
    charge(0x0563A2, 30);
    if (rd16(BOSS_Y) != 0xD0) {
        charge(0x0563AE, 2 + 20);
        add16(BOSS_Y, 1);
    }
    uint16_t x = rd16(BOSS_X);
    charge(0x0563B4, 30);
    if (x) {
        charge(0x0563C0, 2 + 34);
        if (x & 0xF00) {
            charge(0x0563CE, 2 + 74);
            wr16(BACK_LEFT, 1);
            wr16(BOSS_X, (x + 2) & 0xFFF);
        } else {
            bool left = rd16(BACK_LEFT);
            charge(0x0563E8, 70);
            x = (x - 2) & 0xFFF;
            wr16(BOSS_X, x);
            charge(left ? 0x05641A : 0x056400, (left ? 0 : 2) + 30);
            if (left || !x) { /* from the right it's there once it's past */
                charge(left ? 0x056426 : 0x05640C, 2 + 38);
                wr32(BOSS_X, 0);
            }
        }
    }
    charge(0x056434, 30);
    if (rd16(BOSS_Y) == 0xD0) {
        charge(0x056440, 2 + 30);
        if (!rd16(BOSS_X)) {
            charge(0x05644C, 2 + 20);
            add16(BOSS6_STAGE, 1);
        }
    }
    charge(0x056452, 16);
}

/* The ground shakes, by BOSS6_CLOCK: layer 1 goes up and down, twice. Returns whether it still
   does. */
static bool ground_shakes(uint32_t blk)
{
    static const struct {
        uint8_t until;
        int8_t by;
    } Shake[4] = {{0x10, -1}, {0x20, 1}, {0x28, -1}, {0x30, 1}};
    for (uint32_t i = 0; i < 4; i++) {
        charge(blk + 0x16 * i, 30);
        if ((int16_t)rd16(BOSS6_CLOCK) < Shake[i].until) {
            charge(blk + 0x0C + 0x16 * i, 2 + 40);
            add16(SCROLL1_Y, (uint16_t)Shake[i].by);
            return true;
        }
    }
    return false;
}

/* $564B4: the fourth form has landed, and the ground shakes. */
static void boss6_next_lands(void)
{
    charge(0x0564B4, 26);
    if (!rd16(BOSS6_STARTED)) {
        charge(0x0564BE, 2 + 40);
        wr16(BOSS6_CLOCK, 0);
        add16(BOSS6_STARTED, 1);
    }
    if (!ground_shakes(0x0564CA)) {
        charge(0x056522, 56);
        boss6_next_stage();
    }
}

/* $56180 */
static void boss6_move(void)
{
    charge(0x056180, 64);
    switch (rd16(BOSS6_STAGE)) {
    case APPEARS:
        boss6_blinks();
        break;
    case STAYS:
        boss6_stays();
        break;
    case VANISHES:
        charge(0x056332, 18);
        boss6_blinks();
        charge(0x056336, 16);
        break;
    case AWAY:
        boss6_away();
        break;
    case RISES:
        boss6_rises();
        break;
    case TURNS: /* the fourth form's picture, still out of sight */
        charge(0x056454, 18);
        objects_hide_1();
        charge(0x056458, 18);
        objects_hide_2();
        charge(0x05645C, 80);
        draw_map16_2(0x01BCE6, SCROLL2_RAM, 0xC00);
        charge(0x056474, 72);
        wr16(BOSS_DOING, BODY_DRAWN);
        add16(BOSS6_STAGE, 1);
        break;
    case NEXT_COMES:
        charge(0x05648A, 50);
        wr16(BOSS_X, 0);
        if (rd16(BOSS_Y)) {
            charge(0x05649E, 2 + 36);
            add16(BOSS_Y, (uint16_t)-4);
        } else {
            charge(0x0564A6, 56);
            boss6_next_stage();
        }
        break;
    case NEXT_LANDS:
        boss6_next_lands();
        break;
    default:
        form_over(0x056530);
    }
}

/* $5657A: its cape's hem, in turn the one way and the other. */
static void boss6_cape(void)
{
    charge(0x05657A, 26);
    if (!rd16(CAPE_ON)) {
        charge(0x056584, 2 + 40);
        wr16(CAPE_CLOCK, 0);
        add16(CAPE_ON, 1);
    }
    uint16_t clock = rd16(CAPE_CLOCK);
    charge(0x056590, 30);
    if (clock != 5) {
        charge(0x05659C, 2 + 30);
        if (clock != 10) {
            charge(0x0565A8, 2 + 16);
            return;
        }
    }
    uint32_t n = clock == 10, blk = n ? 0x0565D4 : 0x0565AA;
    charge(blk, 16);
    for (uint32_t i = 0; i < 6; i++) {
        uint32_t at = SCROLL2_RAM + 0xB6 + 0x20 * i;
        charge(blk + 0x08, 96);
        wr16(at, rd16(BOSS6_CAPES + 12 * n + 2 * i) | (rd16(at) & 0xF000));
    }
    charge(blk + 0x28, -2 + (n ? 36 : 16));
    if (n)
        wr16(CAPE_CLOCK, 0);
}

/* The parts of its picture that change, each with code of its own for its size. */
static const struct boss6_part {
    uint32_t entry, at;
    uint8_t across, down;
    bool big; /* its code counts the tiles in two ways, not one */
} Arm = {0x056698, SCROLL2_RAM + 0x12E, 2, 3, false},
  Hand = {0x0566D2, SCROLL2_RAM + 0xD2, 2, 2, false},
  Face = {0x05670C, SCROLL2_RAM + 0xCC, 3, 3, true},
  Body = {0x056A76, SCROLL2_RAM + 0xB0, 6, 4, true};

/* In the colours that are there, or its own if it's all to be drawn. */
static void boss6_tiles(const struct boss6_part *p, uint32_t tiles)
{
    bool face = p == &Face, big = p->big, own = rd16(BOSS_DOING) == BODY_WHOLE;
    uint32_t loop = p->entry + (big ? 4 : 2), blk = loop + (face ? 0x14 : 0);
    charge(p->entry, big ? 8 : 4);
    for (uint32_t x = 0; x < p->across; x++)
        for (uint32_t y = 0; y < p->down; y++, tiles += 2) {
            uint32_t at = p->at + 0x20 * x + 2 * y;
            charge(loop, 38);
            if (own && face)
                charge(loop + 0x0E, 2 + 30);
            charge(blk + (own ? 0x0E : 0x16), !own ? 20 : face ? 18 : 2 + 18);
            charge(blk + 0x1E, big ? 34 : 30);
            wr16(at, rd16(tiles) | (own ? 0xB000 : rd16(at) & 0xF000));
            if (y == p->down - 1u && (big || x < p->across - 1u))
                charge(blk + (big ? 0x2C : 0x2A), 2 + (big ? 20 : 16));
            charge(blk + (big ? 0x34 : 0x30), 18);
        }
    charge(blk + (big ? 0x3A : 0x36), -2 + 16);
}

/* $567C8, $567F0, $56818: its arm that's up, and the other one but at the sides. */
static void boss6_arms(uint32_t n)
{
    uint32_t blk = 0x0567C8 + 0x28 * n;
    charge(blk, n == 2 ? 58 : 38);
    if (n == 2) {
        wr16(SPAWN_DUE, 1);
        blk += 8;
    }
    boss6_tiles(&Arm, BOSS6_ARMS + 12 * n);
    charge(blk + 0x0E, 18);
    bool aside = boss6_aside(0x056848, 34, 0x056856);
    charge(aside ? 0x05687C : 0x05687A, aside ? 24 : 2 + 16);
    charge(blk + 0x12, 14);
    if (!aside) {
        charge(blk + 0x18, 2 + 38);
        boss6_tiles(&Hand, BOSS6_HANDS + 8 * n);
    }
    charge(blk + 0x26, 16);
}

/* PART_LIT for this tick of a flash: 1 its own colours, 2 the blow's, 0 as they are. */
static void boss6_flashes(uint32_t blk, uint16_t clock)
{
    clock &= 15;
    charge(blk, 62);
    if (!clock)
        charge(blk + 0x18, 2 + 30);
    else {
        charge(blk + 0x24, 18);
        if (clock == 8)
            charge(blk + 0x2C, 2 + 20);
    }
    wr16(PART_LIT, !clock ? 1 : clock == 8 ? 2 : 0);
}

/* $56954, $5843C: PART_LIT's colours, all over it. */
static void boss6_colours(uint32_t entry, uint32_t from, uint32_t across, uint32_t down)
{
    uint16_t lit = rd16(PART_LIT);
    charge(entry, 26);
    if (!lit) {
        charge(entry + 0x0A, 2 + 16);
        return;
    }
    charge(entry + 0x0C, 20);
    for (uint32_t i = 0; i < across * down; i++) {
        uint32_t at = from + 0x20 * (i / down) + 2 * (i % down);
        charge(entry + 0x16, 46);
        charge(entry + (lit == 1 ? 0x28 : 0x30), (lit == 1 ? 2 : 0) + 18);
        charge(entry + 0x40, 34);
        wr16(at, (rd16(at) & 0xFFF) | (lit == 1 ? 0xB000 : 0xC000));
        if (i % down == down - 1)
            charge(entry + 0x4E, 2 + 20);
        charge(entry + 0x56, 18);
    }
    charge(entry + 0x5C, -2 + 16);
}

/* $56760: its hands back, and then what it throws, till $70. */
static void boss6_throw(void)
{
    static const struct {
        uint8_t at, arms;
    } Throw[5] = {{1, 0}, {8, 1}, {0x10, 2}, {0x70, 1}, {0x78, 0}};
    uint32_t i = 0;
    form_acts(0x056760);
    uint16_t clock = rd16(BOSS_CLOCK);
    for (; i < 5; i++) {
        charge(0x056778 + 12 * i, (i ? 2 : 0) + 30);
        if (clock == Throw[i].at)
            break;
    }
    if (i == 4)
        charge(0x0567B4, 2 + 18);
    if (i < 5)
        boss6_arms(Throw[i].arms);
    if (i == 4) {
        charge(0x0567B8, 40);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, BODY_DRAWN);
    }
    if (i >= 4)
        charge(0x0567C6, 16);
}

/* $56882: struck, for $20 ticks. */
static void boss6_struck(void)
{
    form_acts(0x056882);
    uint16_t clock = rd16(BOSS_CLOCK);
    boss6_flashes(0x05689A, clock);
    charge(0x0568CE, 30);
    if (clock != 1)
        charge(0x0568DA, 2 + 30);
    if (clock != 1 && clock != 2)
        charge(0x0568E6, 2 + 30);
    if (clock == 1) {
        charge(0x056912, 42);
        boss6_tiles(&Face, BOSS6_FACE_STRUCK);
        charge(0x056922, 10);
    } else if (clock == 2 || clock == 8) {
        charge(clock == 2 ? 0x056948 : 0x05694E, 18);
        boss6_arms(clock == 8);
        charge(clock == 2 ? 0x05694C : 0x056952, 10);
    } else {
        charge(0x0568F2, 2 + 30);
        if (clock == 0x20) {
            charge(0x0568FE, 2 + 40);
            wr16(BOSS_ACTS, 0);
            wr16(BOSS_DOING, BODY_WHOLE);
        }
    }
    charge(0x05690C, 18);
    boss6_colours(0x056954, SCROLL2_RAM + 0xAC, 6, 8);
    charge(0x056910, 16);
}

/* $569B2: beaten, it flashes till it's out of sight. */
static void boss6_beaten(void)
{
    form_acts(0x0569B2);
    boss6_flashes(0x0569CA, rd16(BOSS_CLOCK));
    charge(0x0569FE, 38);
    boss6_tiles(&Face, BOSS6_FACE_STRUCK);
    charge(0x056A0C, 18);
    boss6_arms(1);
    charge(0x056A10, 42);
    boss6_tiles(&Body, BOSS6_BODY_BEATEN);
    charge(0x056A20, 18);
    boss6_colours(0x056954, SCROLL2_RAM + 0xAC, 6, 8);
    charge(0x056A24, 30);
    if ((int16_t)rd16(BOSS6_STAGE) < RISES) {
        charge(0x056A30, 2 + 20);
        wr16(BOSS6_STAGE, RISES);
    }
    charge(0x056A38, 56);
    wr16(BOSS6_STARTED, 0);
    wr16(BACK_LEFT, 0);
}

/* $56544 */
static void boss6_draw(void)
{
    charge(0x056544, 26);
    if (!rd16(BOSS6_BEATEN)) {
        charge(0x05654E, 2 + 18);
        boss6_cape();
    }
    charge(0x056552, 64);
    switch (rd16(BOSS_DOING)) {
    case BODY_WHOLE:
        charge(0x05661C, 42);
        boss6_tiles(&Face, BOSS6_FACE_WHOLE);
        charge(0x05662C, 42);
        boss6_tiles(&Arm, BOSS6_ARMS);
        charge(0x05663C, 42);
        boss6_tiles(&Hand, BOSS6_HANDS);
        charge(0x05664C, 56);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, BODY_DRAWN);
        break;
    case BODY_THROWS:
        boss6_throw();
        break;
    case BODY_STRUCK:
        boss6_struck();
        break;
    case BODY_BEATEN:
        boss6_beaten();
        break;
    default:
        charge(0x056AB6, 16);
    }
}

/* $55FFE: the sixth special round's, once a tick. */
void boss6_step(void)
{
    charge(0x055FFE, 26);
    charge(0x056014, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x056022, 2 + 18);
        objects_hide_1();
        charge(0x056026, 18);
        objects_hide_2();
        charge(0x05602A, 196);
        wr16(BOSS_FRAME, 2);
        wr16(BOSS_Y, 0);
        wr16(BOSS_X, 0);
        boss_keep_place();
        wr16(BOSS_STAYS, 0);
        wr16(BOSS_DOING, 0);
        wr16(BOSS_ACTS, 0);
        add16(BOSS_ON, 1);
    }
    charge(0x05606E, 18);
    boss6_hit();
    charge(0x056072, 18);
    boss6_move();
    charge(0x056076, 26);
    if (rd16(SPAWN_DUE)) {
        charge(0x056080, 2 + 18);
        spawn();
    }
    charge(0x056084, 18);
    boss6_draw();
    form_clocks(0x056088, 256);
    add16(BOSS6_CLOCK, 1);
    add16(CAPE_CLOCK, 1);
}

/* The last form: it rises, hovers, goes along, hovers and comes down, eight times over, and the
   ground shakes. Before it goes up it stamps, and rocks fall, or it fires three flames at each
   player, in turn. A rock breaks into four pieces once a rod touches it, and they do the boss twice
   the blow. Beaten, it shrinks back through the other forms' pictures. Left out, as nothing gets
   there: a 7 in BOSS_DOING, and ROCKS_DUE at a stage that has none. */
#define BOSS7_DAMAGE (FORM_DAMAGE + 6)
#define BOSS7_STAGE 0x0F5D4Au /* eight times six, and eight more once it's beaten */
#define PIECE_N 0x0F5D4Cu     /* the pieces so far of the rock that broke last */
#define BOSS7_LOOK_ON 0x0F5D4Eu
#define BOSS7_LOOK 0x0F5D50u /* enum last_look, or $FF to draw it again */
#define ROCKS_DUE 0x0F5D52u  /* they're to start falling */
#define ROCK_COUNT 0x0F5D54u
#define BOSS7_STRUCK 0x0F5D56u /* a blow: 1 just now, 2 while it shows */
#define STRUCK_CLOCK 0x0F5D58u
#define PIECE_WHO 0x0F5D5Au    /* whose that rock is, as in O_WHO */
#define BOSS7_BEATEN 0x0F5D5Cu /* 1: its parts aren't drawn any more */
#define FLAMES_GO 0x0F5D5Eu    /* 1 once they've come out */
#define FLAME_TRAILS 0x0F5D62u /* where the first one has been, 60 words of x and y a player */
#define FLAMES_UP 0x0F5E54u /* a word a player: 1 once the first one is below them, and goes up */
#define FLAMES_FIRED 0x0F5E58u /* 1 to 4 and over again: how long they burn */
#define TRAIL_LEN 60u
#define ROCK_HIT 0x0F593Eu  /* a rod has touched this one */
#define PIECE_HIT 0x0F5942u /* the boss has */
#define BEATEN_STAGE 0x30u
#define FORM_PICTURES 0x01B6E6u /* the four forms', $200 bytes each */

enum boss7_doing { LAST_WHOLE, LAST_STAMPS, LAST_FLIES, LAST_LANDS, LAST_FIRES, LAST_DRAWN = 6 };
enum last_look { LOOKS_AHEAD, LOOKS_RIGHT, LOOKS_LEFT };

/* $50800 and $50934, for spawn(): one of a rock's four pieces, each to a corner. */
static void boss7_pieces(uint32_t a)
{
    static const uint8_t Cost[4] = {128, 120, 136, 148};
    static const uint32_t At[4] = {0x05096E, 0x050998, 0x0509BE, 0x0509EC};
    charge(0x0506C2, 30);
    charge(0x0507B0, 30);
    charge(0x0507F4, 30);
    charge(0x050800, 2 + 74);
    add16(PIECE_N, 1);
    wr16(a, 0xFFFF);
    wr16(a + O_WHO, rd16(PIECE_WHO));
    uint16_t n = rd16(PIECE_N);
    bool right = !(n & 1), down = n > 2;
    wr16(a + O_N, n);
    charge(0x050934, 54);
    for (uint32_t i = 1; i < n; i++)
        charge(0x05093C + 12 * i, 2 + 30);
    charge(At[n - 1], Cost[n - 1]);
    wr16(a + O_X, (uint16_t)(rd16(SPAWN_X) - (right ? 0 : 8)));
    wr16(a + O_Y, (uint16_t)(rd16(SPAWN_Y) + (down ? 8 : 0)));
    wr32(a + O_DX, right ? 0x28000 : 0xFFFD8000);
    wr32(a + O_DY, down ? 0x28000 : 0xFFFD8000);
    if (n == 4)
        wr16(SPAWN_DUE, 0);
    charge(0x050816, 34);
    wr32(a + O_STEP, 0x0581F2);
}

/* A blow that's waiting. Returns whether it's over with. */
static bool boss7_takes(uint16_t hit)
{
    charge(0x056BA4, 2 + 30);
    if (hit == 0xFFFF) {
        charge(0x056BB0, 2 + 10);
        return false;
    }
    charge(0x056BB4, 82);
    wr16(BLOW, hit);
    wr16(BLOW_LANDED, 1);
    charge(0x056BD4, 2 + 26);
    if (rd16(BOSS7_STRUCK))
        return true;
    charge(0x056BDE, 2 + 64);
    add16(BOSS7_DAMAGE, hit & 0xFF);
    uint16_t limit = boss_limit();
    charge(0x056BF4, 26);
    if ((int16_t)limit <= (int16_t)rd16(BOSS7_DAMAGE)) {
        charge(0x056C24, 90);
        wr16(BOSS7_STRUCK, 1);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(BOSS7_BEATEN, 1);
        wr16(BOSS7_STAGE, BEATEN_STAGE);
        return false;
    }
    charge(0x056BFE, 2 + 34);
    if (!(hit & 0xFF00)) /* a piece's stays, for its own step to find */
        return false;
    charge(0x056C0C, 2 + 58);
    wr16(BOSS7_STRUCK, 1);
    wr16(SOUND_REQUEST, 0x224);
    blow_points(0x050310, hit, 0x100);
    charge(0x056C20, 10);
    return true;
}

/* $56B96 */
static void boss7_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT);
    charge(0x056B96, 122);
    if (!hit || boss7_takes(hit)) {
        charge(0x056C48, 20);
        wr16(SPECIAL_HIT, 0);
    }
    charge(0x056C4E, 116);
}

static void boss7_next_stage(void)
{
    add16(BOSS7_STAGE, 1);
    wr16(BOSS6_STARTED, 0);
}

/* What each stage starts with, at blk, in a block that charges c. Returns whether it's the first
   tick of it. */
static bool boss7_starts(uint32_t blk, unsigned c)
{
    charge(blk, 26);
    if (rd16(BOSS6_STARTED))
        return false;
    charge(blk + 0x0A, 2 + c);
    add16(BOSS6_STARTED, 1);
    return true;
}

static void boss7_from_0(void)
{
    wr16(FORM_CLOCK, 0);
    wr16(BOSS6_CLOCK, 0);
    wr16(SPAWN_DUE, 0);
    wr16(PIECE_N, 0);
}

/* $56D4A: on the ground, where it stamps or fires. */
static void boss7_stands(void)
{
    if (boss7_starts(0x056D4A, 120)) {
        boss7_from_0();
        wr16(SPECIAL_HIT, 0);
    }
    uint16_t clock = rd16(FORM_CLOCK);
    charge(0x056D7C, 30);
    if (clock == 0x10) {
        bool fires = false;
        for (uint32_t i = 0; i < 4 && !fires; i++) {
            charge(0x056D88 + 12 * i, 2 + 30);
            fires = rd16(BOSS7_STAGE) == 6 + 12 * i;
        }
        charge(fires ? 0x056DC4 : 0x056DB8, fires ? 20 : 2 + 30);
        wr16(BOSS_DOING, fires ? LAST_FIRES : LAST_STAMPS);
    }
    charge(0x056DCC, 30);
    if (clock == 0xA0) {
        charge(0x056DD8, 2 + 20);
        wr16(BOSS_DOING, LAST_FLIES);
    }
    charge(0x056DE0, 30);
    if ((int16_t)clock >= 0xD0) {
        charge(0x056DEC, 2 + 80);
        wr16(SCROLL1_Y, 0);
        wr16(SCROLL1_X, 0);
        boss7_next_stage();
    }
    charge(0x056E04, 16);
}

/* $56E06 */
static void boss7_rises(void)
{
    boss7_starts(0x056E06, 20);
    charge(0x056E18, 50);
    add16(BOSS_Y, 1);
    if ((int16_t)rd16(BOSS_Y) < 0x20) {
        charge(0x056E2A, 2 + 36);
        wr16(BOSS_DOING, LAST_FLIES);
    } else {
        charge(0x056E34, 56);
        boss7_next_stage();
    }
}

/* $56E42, $56ECE */
static void boss7_hovers(uint32_t entry)
{
    if (boss7_starts(entry, 100))
        boss7_from_0();
    charge(entry + 0x2A, 30);
    if ((int16_t)rd16(FORM_CLOCK) < 0x50) {
        charge(entry + 0x36, 2 + 36);
        wr16(BOSS_DOING, LAST_FLIES);
    } else {
        charge(entry + 0x40, 56);
        boss7_next_stage();
    }
}

/* $56E90 and the seven like it: along, to the n'th place. Those after the rocks hide the sprites.
 */
static void boss7_goes(uint32_t n)
{
    static const struct {
        uint32_t entry;
        int8_t by;
        uint16_t to;
    } Way[8] = {{0x056E90, -1, 0xF90}, {0x056FE6, 1, 0xFF0},  {0x057020, 1, 0x78},
                {0x05705E, -1, 0x10},  {0x057098, -1, 0xF98}, {0x0570D6, 1, 0},
                {0x057110, 1, 0x60},   {0x05714E, -1, 0}};
    bool hides = !(n & 1);
    uint32_t entry = Way[n].entry, blk = entry + (hides ? 0x16 : 0x12);
    if (boss7_starts(entry, hides ? 18 : 20) && hides) {
        objects_hide_2();
        charge(entry + 0x0E, 20);
    }
    charge(blk, 62);
    add16(BOSS_X, (uint16_t)Way[n].by);
    if ((rd16(BOSS_X) & 0xFFF) != Way[n].to)
        charge(blk + 0x18, 2 + 16);
    else {
        charge(blk + 0x1A, 56);
        boss7_next_stage();
    }
}

/* $56F1C: down, and then the ground shakes. */
static void boss7_lands(void)
{
    boss7_starts(0x056F1C, 20);
    charge(0x056F2E, 30);
    if (rd16(BOSS6_STARTED) != 2) {
        charge(0x056F3A, 2 + 50);
        add16(BOSS_Y, (uint16_t)-4);
        if (rd16(BOSS_Y)) {
            charge(0x056F4C, 2 + 36);
            wr16(BOSS_DOING, LAST_FLIES);
            return;
        }
        charge(0x056F56, 60);
        wr16(BOSS6_CLOCK, 0);
        wr16(BOSS_DOING, LAST_LANDS);
        add16(BOSS6_STARTED, 1);
    }
    if (ground_shakes(0x056F6A))
        return;
    bool again = rd16(BOSS7_STAGE) == BEATEN_STAGE - 1;
    charge(0x056FC2, 50);
    charge(again ? 0x056FD4 : 0x056FDE, again ? 2 + 30 : 20);
    boss7_next_stage();
    if (again)
        wr16(BOSS7_STAGE, 0);
    charge(0x056FE4, 16);
}

static void form_picture(uint32_t form, uint32_t dst)
{
    draw_map16_2(FORM_PICTURES + 0x200 * (form - 1), dst, 0xC00);
}

/* $57188: beaten. The third form's picture goes below its own. */
static void boss7_beaten(void)
{
    charge(0x057188, 38);
    wr16(SOUND_REQUEST, 0xFF);
    objects_hide_1();
    charge(0x057194, 18);
    objects_hide_2();
    charge(0x057198, 80);
    form_picture(3, FORM_PAGE);
    charge(0x0571B0, 96);
    form_picture(4, SCROLL2_RAM);
    charge(0x0571CE, 90);
    wr16(SPECIAL_HIT, 0xFFFF);
    wr16(BOSS_BEATEN, 1);
    /* the original looks if the players are there, and does nothing with it */
    charge(0x0571F2, (rd16(PLAYER_SPRITES + TILE) ? 2 : 0) + 34);
    charge(0x057200, (rd16(PLAYER_SPRITES + 0x10 + TILE) ? 2 : 0) + 56);
    boss7_next_stage();
}

/* The two pictures take turns, from blk: the one below on the fifth tick of eight, and the one
   above on the eighth. Returns whether that's over with. */
static bool boss7_shrinks(uint32_t blk, uint16_t below, uint16_t above)
{
    uint16_t clock = rd16(BOSS_RESTED) & 7;
    charge(blk, 42);
    if (clock != 4)
        charge(blk + 0x12, 2 + 18);
    if (clock != 4 && clock != 7) {
        charge(blk + 0x1A, 2 + 16);
        return false;
    }
    charge(blk + (clock == 4 ? 0x1C : 0x28), 30);
    wr16(BOSS_Y, clock == 4 ? below : above);
    charge(blk + 0x34, 30);
    if ((int16_t)rd16(BOSS_MOVED) >= 0x78)
        return true;
    charge(blk + 0x40, 2 + 16);
    return false;
}

/* The parts of its picture that change, and the first form's face, which it ends as. */
static const struct boss6_part Head = {0x057766, SCROLL2_RAM + 0xC4, 4, 3, true},
                               Arms = {0x057C8E, SCROLL2_RAM + 0xCA, 4, 2, true},
                               Leg[2] = {{0x05796E, SCROLL2_RAM + 0xCE, 2, 7, true},
                                         {0x05796E, SCROLL2_RAM + 0x10E, 2, 7, true}},
                               Shoulder[2] = {{0x057AEC, SCROLL2_RAM + 0x88, 2, 1, true},
                                              {0x057AEC, SCROLL2_RAM + 0x148, 2, 1, true}},
                               Small = {0x0566D2, FORM_FACE, 2, 2, false};

static void boss7_two_clocks(void)
{
    wr16(BOSS_RESTED, 0);
    wr16(BOSS_MOVED, 0);
}

/* $5741E, $574D8 */
static void boss7_stays(uint32_t entry)
{
    if (boss7_starts(entry, 60))
        boss7_two_clocks();
    charge(entry + 0x1C, 30);
    if ((int16_t)rd16(BOSS_RESTED) >= 0x50) {
        charge(entry + 0x28, 2 + 40);
        boss7_next_stage();
    }
    charge(entry + 0x34, 16);
}

/* $57454: it falls, faster and faster. */
static void boss7_falls(void)
{
    if (boss7_starts(0x057454, 100)) {
        boss7_two_clocks();
        wr16(DIVE_SPEED, 0);
        wr16(SOUND_REQUEST, 0x338);
    }
    charge(0x05747E, 102);
    add32(DIVE_SPEED, 0x1800);
    uint32_t y = rd32(BOSS_Y) - rd32(DIVE_SPEED);
    if ((int32_t)y > 0) {
        charge(0x0574D0, 36);
        wr32(BOSS_Y, y);
        return;
    }
    charge(0x05749E, 2 + 62);
    wr16(BOSS_Y, 0);
    boss6_tiles(&Small, 0x0574C8);
    charge(0x0574B4, 76);
    wr16(BOSS_ACTS, 0);
    boss7_next_stage();
}

/* $5750E: it blinks, and then the round is over. */
static void boss7_ends(void)
{
    static const struct {
        uint8_t at;
        uint32_t blk;
    } Eyes[5] = {
        {1, 0x057586}, {8, 0x0575A0}, {0x10, 0x0575BA}, {0x18, 0x0575A0}, {0x20, 0x0575D4}};
    if (boss7_starts(0x05750E, 60))
        boss7_two_clocks();
    uint16_t clock = rd16(BOSS_RESTED);
    uint32_t i = 0;
    for (; i < 5; i++) {
        charge(0x05752A + 12 * i, (i ? 2 : 0) + 30);
        if (clock == Eyes[i].at)
            break;
    }
    if (i == 4) {
        charge(0x0575D4, 30);
        wr16(BOSS_RESTED, 0);
    } else if (i < 4) {
        charge(Eyes[i].blk, 42);
        boss6_tiles(&Small, Eyes[i].blk + 0x12);
        charge(Eyes[i].blk + 0x10, 10);
    }
    charge(0x057566, (i == 5 ? 2 : 0) + 30);
    if ((int16_t)rd16(BOSS_MOVED) >= 0x80) {
        charge(0x057574, 56);
        wr16(SPECIAL_OVER, 1);
        wr16(BOSS_BEATEN_TOO, 1);
    } else
        charge(0x057572, 2 + 16);
}

/* $56C56 */
static void boss7_move(void)
{
    uint16_t stage = rd16(BOSS7_STAGE);
    charge(0x056C56, 64);
    switch (stage < BEATEN_STAGE ? stage % 6 : stage) {
    case 0:
        boss7_stands();
        break;
    case 1:
        boss7_rises();
        break;
    case 2:
        boss7_hovers(0x056E42);
        break;
    case 3:
        boss7_goes(stage / 6);
        break;
    case 4:
        boss7_hovers(0x056ECE);
        break;
    case 5:
        boss7_lands();
        break;
    case BEATEN_STAGE:
        boss7_beaten();
        break;
    case BEATEN_STAGE + 1:
        if (boss7_starts(0x05720E, 60))
            boss7_two_clocks();
        if (boss7_shrinks(0x05722A, 0x220, 0)) {
            charge(0x05726C, 80);
            form_picture(3, SCROLL2_RAM);
            charge(0x057284, 96);
            form_picture(2, FORM_PAGE);
            charge(0x0572A2, 92);
            wr16(BOSS_Y, 0x20);
            boss7_next_stage();
        }
        break;
    case BEATEN_STAGE + 2:
        if (boss7_starts(0x0572BE, 60))
            boss7_two_clocks();
        if (boss7_shrinks(0x0572DA, 0x1C0, 0x20)) {
            charge(0x05731C, 56);
            boss7_next_stage();
        }
        break;
    case BEATEN_STAGE + 3:
        if (boss7_starts(0x05732A, 140)) {
            boss7_two_clocks();
            wr16(BOSS_Y, 0x250);
            form_picture(2, SCROLL2_RAM);
            charge(0x057360, 96);
            form_picture(1, FORM_PAGE);
            charge(0x05737E, 36);
        }
        if (boss7_shrinks(0x05738A, 0x250, 0xFC0)) {
            charge(0x0573CC, 80);
            form_picture(1, SCROLL2_RAM);
            charge(0x0573E4, 58);
            boss6_tiles(&Small, 0x057416);
            charge(0x0573FA, 96);
            wr16(BOSS_ACTS, 0);
            wr16(BOSS_Y, 0x50);
            boss7_next_stage();
        }
        break;
    case BEATEN_STAGE + 4:
        boss7_stays(0x05741E);
        break;
    case BEATEN_STAGE + 5:
        boss7_falls();
        break;
    case BEATEN_STAGE + 6:
        boss7_stays(0x0574D8);
        break;
    default:
        boss7_ends();
    }
}

/* $5762E: it looks at the first player, or at the second if that one isn't there. */
static void boss7_looks(void)
{
    static const struct {
        uint32_t blk, tiles;
    } Way[3] = {{0x0576D6, 0x0576EE}, {0x057706, 0x05771E}, {0x057736, 0x05774E}};
    charge(0x05762E, 26);
    if (rd16(BOSS7_STRUCK)) {
        charge(0x057638, 2 + 16);
        return;
    }
    charge(0x05763A, 26);
    if (!rd16(BOSS7_LOOK_ON)) {
        charge(0x057644, 2 + 40);
        wr16(BOSS7_LOOK, LOOKS_RIGHT);
        add16(BOSS7_LOOK_ON, 1);
    }
    enum last_look to = LOOKS_RIGHT;
    charge(0x057652, 30);
    if ((int16_t)rd16(BOSS_X) < 0x50) {
        bool one = rd16(PLAYER_SPRITES + TILE);
        int16_t x = (int16_t)((0x50 - rd16(BOSS_X)) & 0xFF);
        charge(0x05765E, 2 + 66);
        if (!one)
            charge(0x05767A, 2 + 12);
        int16_t at = (int16_t)rd16(PLAYER_SPRITES + (one ? 0 : 0x10) + X);
        charge(0x057680, 22);
        if (x > at)
            to = LOOKS_LEFT;
        else {
            charge(0x057688, 2 + 30);
            if (x + 0x60 >= at) {
                charge(0x057694, 2 + 10);
                to = LOOKS_AHEAD;
            }
        }
    }
    charge(to == LOOKS_LEFT ? 0x057698 : to == LOOKS_AHEAD ? 0x0576A0 : 0x0576A8, 18);
    charge(0x0576B0, 26);
    if (to == rd16(BOSS7_LOOK)) {
        charge(0x0576BA, 2 + 16);
        return;
    }
    for (uint32_t i = 0; i <= to; i++)
        charge(0x0576BC + 8 * i, (i ? 2 : 0) + 18);
    charge(Way[to].blk, 58);
    wr16(BOSS7_LOOK, (uint16_t)to);
    boss6_tiles(&Head, Way[to].tiles);
    charge(Way[to].blk + 0x16, 16);
}

/* $57CCE: struck, it flashes for $10 ticks. */
static void boss7_struck(void)
{
    charge(0x057CCE, 30);
    if (rd16(BOSS7_STRUCK) == 1) {
        charge(0x057CDA, 2 + 40);
        wr16(STRUCK_CLOCK, 0);
        add16(BOSS7_STRUCK, 1);
    }
    uint16_t clock = rd16(STRUCK_CLOCK);
    boss6_flashes(0x057CE6, clock);
    charge(0x057D1A, 30);
    if (clock == 1) {
        charge(0x057D44, 42);
        boss6_tiles(&Head, 0x057D5A);
    } else {
        charge(0x057D26, 2 + 30);
        if ((int16_t)clock >= 0x10) {
            charge(0x057D32, 2 + 50);
            wr16(BOSS7_STRUCK, 0);
            wr16(BOSS7_LOOK, 0xFF);
        }
    }
    charge(0x057D54, 18);
    boss6_colours(0x05843C, SCROLL2_RAM + 0x84, 8, 12);
    charge(0x057D58, 16);
}

/* $577A8: it lifts a leg, and stamps. Then layer 1 shakes, up, to the side and back. */
static void boss7_stamps(void)
{
    form_acts(0x0577A8);
    static const struct {
        uint8_t at, frame;
        uint32_t blk, tiles;
    } Stamp[4] = {{1, 3, 0x057878, 0x057892},
                  {8, 5, 0x0578AE, 0x0578C8},
                  {0x10, 6, 0x0578E4, 0x0578FE},
                  {0x38, 3, 0x057878, 0x057892}};
    int16_t clock = (int16_t)rd16(BOSS_CLOCK);
    for (uint32_t i = 0; i < 4; i++) {
        charge(0x0577C0 + 12 * i, (i ? 2 : 0) + 30);
        if (clock != Stamp[i].at)
            continue;
        if (i == 3) {
            charge(0x057870, 20);
            wr16(ROCKS_DUE, 1);
        }
        charge(Stamp[i].blk, 42);
        boss6_tiles(&Leg[0], Stamp[i].tiles);
        charge(Stamp[i].blk + 0x10, 36);
        wr16(BOSS_FRAME, Stamp[i].frame);
        return;
    }
    charge(0x0577F0, 2 + 30);
    if (clock >= 0x80) {
        charge(0x0577FC, 2 + 96);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, LAST_DRAWN);
        wr16(SCROLL1_Y, 0);
        wr16(SCROLL1_X, 0);
        return;
    }
    charge(0x057818, 30);
    if (clock < 0x38) {
        charge(0x05784E, 16);
        return;
    }
    charge(0x057824, 2 + 42);
    for (uint32_t i = 0; i < 4; i++) {
        if (i)
            charge(0x05782E + 8 * i, 2 + 18);
        if ((clock & 0xF) == (int)(4 * i)) {
            charge(0x057850 + 8 * i, 36);
            add16(i & 1 ? SCROLL1_X : SCROLL1_Y, (uint16_t)(i < 2 ? -4 : 4));
            return;
        }
    }
    charge(0x05784E, 2 + 16);
}

/* $579AE: in the air. */
static void boss7_flies(void)
{
    static const struct {
        uint8_t at;
        uint32_t blk, tiles;
    } Flap[4] = {{1, 0x057A28, 0x057A4A},
                 {8, 0x057A52, 0x057A74},
                 {0x10, 0x057A7C, 0x057AA0},
                 {0x18, 0x057A52, 0x057A74}};
    charge(0x0579AE, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(0x0579B8, 2 + 60);
        wr16(BOSS_CLOCK, 0);
        wr16(BOSS_MOVED, 0);
        wr16(BOSS_ACTS, 1);
    }
    uint16_t clock = rd16(BOSS_CLOCK), moved = rd16(BOSS_MOVED);
    uint32_t i = 0;
    for (; i < 4; i++) {
        charge(0x0579CC + 12 * i, (i ? 2 : 0) + 30);
        if (clock == Flap[i].at)
            break;
    }
    if (i < 4) {
        charge(Flap[i].blk, 42);
        boss6_tiles(&Shoulder[0], Flap[i].tiles);
        charge(Flap[i].blk + 0x10, 42);
        boss6_tiles(&Shoulder[1], Flap[i].tiles + 4);
        charge(Flap[i].blk + 0x20, 10);
    } else {
        charge(0x0579FC, 2 + 30);
        if (clock == 0x20) {
            charge(0x057A08, 2 + 20);
            wr16(BOSS_CLOCK, 0);
        }
    }
    charge(0x057A0E, 30);
    if (moved != 0x30)
        charge(0x057A1A, 2 + 30);
    if (moved == 0x30 || moved == 0x38) {
        bool up = moved == 0x38;
        uint32_t blk = up ? 0x057AC6 : 0x057AA8;
        charge(blk, 38);
        boss6_tiles(&Leg[0], up ? 0x0578FE : 0x0578C8);
        charge(blk + 0x0E, 38);
        boss6_tiles(&Leg[1], up ? 0x057952 : 0x057936);
        charge(blk + 0x1C, up ? 36 : 16);
        if (up)
            wr16(BOSS_FRAME, 4);
    } else
        charge(0x057A26, 2 + 16);
}

/* $57B2C: as it lands. */
static void boss7_down(void)
{
    charge(0x057B2C, 38);
    boss6_tiles(&Shoulder[0], 0x057A4A);
    charge(0x057B38, 38);
    boss6_tiles(&Shoulder[1], 0x057A4E);
    charge(0x057B44, 38);
    boss6_tiles(&Leg[0], 0x057892);
    charge(0x057B52, 38);
    boss6_tiles(&Leg[1], 0x057936);
    charge(0x057B60, 76);
    wr16(BOSS_ACTS, 0);
    wr16(BOSS_DOING, LAST_DRAWN);
    wr16(BOSS_FRAME, 3);
}

/* The boss is on the right, and fires to the left. blk is the second test for it. */
static bool fires_left(uint32_t blk)
{
    uint16_t stage = rd16(BOSS7_STAGE);
    if (stage != 6)
        charge(blk, 2 + 30);
    return stage == 6 || stage == 0x1E;
}

/* $58556: the first of the three flames for player p, from the boss's arms. */
static void flame_start(uint32_t p, uint32_t a)
{
    charge(0x058556, 338);
    bool left = fires_left(0x0585D4);
    charge(left ? 0x058690 : 0x0585E0, (left ? 0 : 2) + 160);
    uint16_t x = (uint16_t)(((0x80 - rd16(BOSS_X)) & 0xFF) + (left ? -8 : 8));
    uint16_t to = rd16(PLAYER_SPRITES + 0x10 * p + X), away = left ? x - to : to - x;
    uint32_t way = (left ? 0x0586BC : 0x05860C) + ((away & 0xF0u) >> 1);
    wr16(a, 0xFFFF);
    wr32(a + O_STEP, 0x058796);
    wr32(a + O_X, (uint32_t)x << 16);
    wr32(a + O_Y, (((0x40u - rd16(BOSS_Y)) & 0xFF) + 4) << 16);
    wr32(a + O_DX, rd32(way));
    wr32(a + O_DY, rd32(way + 4));
    start_over(a);
    wr16(a + O_WHO, 0);
    charge(0x05873C, 16);
}

/* $5849A: three flames for each player who's there. The other two are as the first, but wait. */
static void flames_fire(void)
{
    static const uint32_t At[2] = {0x0584AC, 0x0584CC}, Copy[2] = {0x05873E, 0x058764},
                          Wait[2] = {0x05850A, 0x058530};
    charge(0x05849A, 130);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = object(3 * p);
        if (rd16(PLAYER_SPRITES + 0x10 * p + TILE)) {
            charge(At[p], 2 + 30);
            flame_start(p, a);
            charge(At[p] + 0x0A, 18);
            for (uint32_t n = 1; n < 3; n++) {
                charge(Copy[p] + 0x12 * (n - 1), 46);
                for (uint32_t i = 0; i < 0x20; i += 4) {
                    charge(0x05878A, 42);
                    wr32(a + 0x20 * n + i, rd32(a + i));
                }
                charge(0x058794, -2 + 16);
            }
            charge(Copy[p] + 0x24, 16);
            charge(At[p] + 0x0E, 18);
            charge(Wait[p], 100);
            for (uint32_t n = 0; n < 3; n++)
                wr16(a + 0x20 * n + O_N, (uint16_t)(0x10 * n));
        }
        charge(p ? 0x0584DE : 0x0584BE, p ? 90 : 34);
    }
    wr16(FLAMES_UP, 0);
    wr16(FLAMES_UP + 2, 0);
    add16(FLAMES_FIRED, 1);
    if (rd16(FLAMES_FIRED) == 5) {
        charge(0x0584FC, 2 + 20);
        wr16(FLAMES_FIRED, 1);
    }
    charge(0x058504, 116);
}

/* $57B78: it opens its arms, and fires. */
static void boss7_fires(void)
{
    charge(0x057B78, 26);
    if (!rd16(BOSS_ACTS)) {
        charge(0x057B82, 2 + 58);
        wr16(BOSS_CLOCK, 0);
        wr16(FLAMES_GO, 0);
        flames_fire();
        charge(0x057B92, 20);
        wr16(BOSS_ACTS, 1);
    }
    int16_t clock = (int16_t)rd16(BOSS_CLOCK);
    charge(0x057B9A, 30);
    if (clock == 1) {
        charge(0x057BD2, 30);
        bool left = fires_left(0x057BDE);
        uint32_t blk = left ? 0x057BFE : 0x057BEA;
        charge(blk, (left ? 0 : 2) + 42);
        boss6_tiles(&Head, left ? 0x057C34 : 0x057C4C);
        charge(blk + 0x10, 10);
        charge(0x057C12, 42);
        boss6_tiles(&Arms, 0x057C24);
        charge(0x057C22, 16);
        return;
    }
    charge(0x057BA6, 2 + 30);
    if (clock == 0x40) {
        charge(0x057C64, 42);
        boss6_tiles(&Arms, 0x057C7E);
        charge(0x057C74, 36);
        wr16(BOSS7_LOOK, 0xFF);
        return;
    }
    charge(0x057BB2, 2 + 30);
    if (clock >= 0x48) {
        charge(0x057BBE, 2 + 50);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS_DOING, LAST_DRAWN);
    }
    charge(0x057BD0, 16);
}

/* $575DC */
static void boss7_draw(void)
{
    charge(0x0575DC, 26);
    if (rd16(BOSS7_BEATEN)) {
        charge(0x0575E6, 2 + 16);
        return;
    }
    charge(0x0575E8, 18);
    boss7_looks();
    charge(0x0575EC, 26);
    if (rd16(BOSS7_STRUCK)) {
        charge(0x0575F6, 2 + 18);
        boss7_struck();
    }
    uint16_t doing = rd16(BOSS_DOING);
    charge(0x0575FA, 64);
    switch (doing) {
    case LAST_STAMPS:
        boss7_stamps();
        break;
    case LAST_FLIES:
        boss7_flies();
        break;
    case LAST_LANDS:
        boss7_down();
        break;
    case LAST_FIRES:
        boss7_fires();
        break;
    default:
        charge(doing == LAST_WHOLE ? 0x0577A6 : 0x057D74, 16);
    }
}

/* $57D78: five rocks or seven, in the first slots, whatever's in them. A quirk: it sets only the
   whole pixels of their speed, though its table has halves. */
static void boss7_rocks(void)
{
    static const struct {
        uint8_t n;
        uint32_t places, speeds, looks;
    } Rocks[4] = {{5, 0x057E86, 0x057EEE, 0x057F56},
                  {7, 0x057E9A, 0x057F02, 0x057F60},
                  {7, 0x057EB6, 0x057F1E, 0x057F6E},
                  {7, 0x057ED2, 0x057F3A, 0x057F7C}};
    uint32_t k = rd16(BOSS7_STAGE) / 12u, n = Rocks[k].n;
    for (uint32_t i = 0; i <= k; i++)
        charge(0x057D78 + 12 * i, (i ? 2 : 0) + 30);
    charge(0x057DAE + 0x1E * k, 66);
    wr16(ROCK_COUNT, (uint16_t)n);
    charge(0x057E26, 16);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t a = object(i);
        charge(0x057E2E, 276);
        wr16(a, 0xFFFF);
        wr32(a + O_STEP, 0x057F8A);
        wr16(a + O_DX, 0);
        wr16(a + O_DY, rd16(Rocks[k].speeds + 4 * i));
        wr16(a + O_X, rd16(Rocks[k].places + 4 * i));
        wr16(a + O_Y, rd16(Rocks[k].places + 4 * i + 2));
        wr16(a + O_WHO, rd16(Rocks[k].looks + 2 * i));
        start_over(a);
    }
    charge(0x057E7E, -2 + 36);
    wr16(ROCKS_DUE, 0);
}

/* $56AB8: the seventh special round's, once a tick. */
void boss7_step(void)
{
    charge(0x056AB8, 26);
    if (rd16(BOSS_BEATEN)) {
        charge(0x056AC2, 2 + 20);
        wr16(SPECIAL_HIT, 0xFFFF);
    }
    charge(0x056ACA, 122);
    if (!rd16(BOSS_ON)) {
        charge(0x056AD8, 2 + 18);
        objects_hide_1();
        charge(0x056ADC, 18);
        objects_hide_2();
        charge(0x056AE0, 256);
        wr16(BOSS_FRAME, 3);
        wr16(BOSS_Y, 0);
        wr16(BOSS_X, 0);
        boss_keep_place();
        wr16(BOSS_STAYS, 0);
        wr16(BOSS_DOING, 0);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS6_STARTED, 0);
        wr16(SPAWN_DUE, 0);
        add16(BOSS_ON, 1);
    }
    charge(0x056B38, 18);
    boss7_hit();
    charge(0x056B3C, 18);
    boss7_move();
    charge(0x056B40, 26);
    if (rd16(SPAWN_DUE)) {
        charge(0x056B4A, 2 + 18);
        spawn();
    }
    charge(0x056B4E, 18);
    boss7_draw();
    form_clocks(0x056B52, 186);
    add16(BOSS6_CLOCK, 1);
    add16(CAPE_CLOCK, 1);
    add16(STRUCK_CLOCK, 1);
    if (rd16(ROCKS_DUE)) {
        charge(0x056B8C, 2 + 18);
        boss7_rocks();
    }
    charge(0x056B90, 116);
}

/* Its objects. */

/* The sprite an object was, from sprites on, if anything has touched it, or 0. The original's
   check that it's there at all is left out. */
static uint32_t touched_was(uint32_t entry, uint32_t next, uint32_t sprites, uint32_t a)
{
    uint16_t n = rd16(a);
    charge(entry, 134);
    charge(next, 22);
    if (n == 0xFFFF)
        return 0;
    charge(next + 0x08, 2 + 72);
    uint32_t was = sprites + (uint32_t)(int16_t)((n - 1) << 4);
    return rd16(was + HIT) ? was : 0;
}

/* $580B4: ROCK_HIT for a rod, and O_WHO for whose. For a player it's only the sound. */
static void rock_touched(uint32_t a)
{
    uint32_t was = touched_was(0x0580B4, 0x0580D6, SPRITES_WERE, a);
    wr16(ROCK_HIT, 0);
    if (was) {
        uint16_t by = rd16(was + HIT) & 0xF0;
        charge(0x0580F6, 2 + 78);
        wr16(SOUND_REQUEST, 0x32E);
        if (by != 0x20)
            charge(0x058116, 2 + 18);
        if (by == 0x20 || by == 0x40) {
            charge(by == 0x20 ? 0x058128 : 0x058132, by == 0x20 ? 26 : 16);
            wr16(a + O_WHO, by / 2);
            wr16(ROCK_HIT, 1);
        } else
            charge(0x05811E, 2 + 30);
        charge(0x058138, 16);
        wr16(was + HIT, 0);
    }
    charge(0x05813C, 116);
}

/* $57F8A: a rock falls, off the bottom of the screen or till a rod touches it. The original adds
   D1 to its x, which is 0 there. */
static uint32_t rock_step(uint32_t a, uint32_t s)
{
    charge(0x057F8A, 38);
    add16(OBJECTS_DRAWN, 1);
    rock_touched(a);
    charge(0x057F94, 198);
    look(s, 0x020916, 1);
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    add16(a + O_N, 1);
    if (rd16(a + O_N) == 0x10) {
        charge(0x057FCC, 2 + 48);
        wr16(a + O_N, 0);
        add32(a + O_DY, 0x4000);
    }
    charge(0x057FD8, 46);
    animate(0x057FE8, a, 8, 3);
    bool other = rd16(a + O_WHO);
    charge(0x058002, 42);
    charge(other ? 0x05801A : 0x058010, (other ? 0 : 2) + 32);
    wr16(s + TILE, frame_tile(other ? 0x058086 : 0x058080, a));
    charge(0x058024, 18);

    bool off = (int16_t)rd16(a + O_Y) >= 0x100; /* $5808C */
    charge(0x05808C, 110);
    charge(off ? 0x0580A6 : 0x0580A2, off ? 20 : 2 + 10);
    wr16(TOUCHED, off ? 2 : 0);
    charge(0x0580AE, 84);
    charge(0x058028, 26);
    if (off) {
        charge(0x058032, 2 + 20);
        object_leave(a, s);
        charge(0x058038, 36);
        add16(OBJECTS_GONE, 1);
        return s;
    }
    charge(0x058040, 62);
    s = drawn(a, s, 0);
    if (rd16(ROCK_HIT)) {
        charge(0x058056, 2 + 108);
        wr16(SOUND_REQUEST, 0x230);
        wr32(a + O_STEP, 0x058142);
        start_over(a);
    }
    charge(0x05807E, 16);
    return s;
}

/* $58142: it breaks, and its pieces are due from there. */
static uint32_t rock_breaks_step(uint32_t a, uint32_t s)
{
    charge(0x058142, 170);
    add16(OBJECTS_DRAWN, 1);
    look(s, 0x020916, 1);
    wr16(s + HIT, 0);
    place(a, s);
    add16(a + O_CLOCK, 1);
    int16_t clock = (int16_t)rd16(a + O_CLOCK);
    if (clock >= 4)
        charge(0x05817A, 2 + 26);
    if (clock >= 8) {
        charge(0x058184, 2 + 68);
        wr16(SPAWN_X, rd16(a + O_X));
        wr16(SPAWN_Y, rd16(a + O_Y));
        object_leave(a, s);
        charge(0x05819A, 164);
        start_over(a);
        add16(OBJECTS_GONE, 1);
        wr16(PIECE_N, 0);
        wr16(SPAWN_DUE, 1);
        wr16(PIECE_WHO, rd16(a + O_WHO));
        return s;
    }
    charge(clock < 4 ? 0x0581D0 : 0x0581DA, 26);
    wr16(s + TILE, clock < 4 ? 0x3C4 : 0x3C8);
    charge(0x0581E4, 52);
    return drawn(a, s, 0);
}

/* $5834E: PIECE_HIT for the boss. */
static void piece_touched(uint32_t a)
{
    uint32_t was = touched_was(0x05834E, 0x058364, PART_SPRITES_WERE, a);
    wr16(PIECE_HIT, was != 0);
    if (was) {
        charge(0x058384, 2 + 56);
        wr16(SOUND_REQUEST, 0x32E);
        wr16(was + HIT, 0);
    }
    charge(0x058398, 116);
}

/* $581F2: one of the four, straight on till it's by an edge or at the boss, for twice the blow. */
static void piece_step(uint32_t a)
{
    uint32_t s = spawn_start(0x0581F2, 154);
    piece_touched(a);
    charge(0x058206, 226);
    look(s, 0x020834, 1);
    add32(a + O_X, rd32(a + O_DX));
    add32(a + O_Y, rd32(a + O_DY));
    place(a, s);
    add16(a + O_CLOCK, 1);
    bool other = rd16(a + O_CLOCK) & 8;
    charge(other ? 0x058252 : 0x058248, other ? 16 : 2 + 26);
    wr16(s + TILE, other ? 0x3CD : 0x3CC);
    charge(0x058258, 18);
    touch_frame(0x0582FC, a, TOUCHED);
    charge(0x05825C, 26);
    bool side = rd16(TOUCHED), end = side;
    if (!side) {
        charge(0x05829C, 102);
        wr16(s + FLAGS, rd16(s + FLAGS) | 0x10);
        add32(SPECIAL_NEXT, 16);
        wr16(a, rd16(SPECIAL_DRAWN));
        if (rd16(PIECE_HIT)) {
            charge(0x0582BA, -2 + 30);
            end = rd16(SPECIAL_HIT) != 0xFFFF;
        }
        if (end) {
            charge(0x0582C4, -2 + 40);
            wr16(SOUND_REQUEST, 0x224);
            charge(0x04D882, 22);
            object_points(a, 0x100);
            charge(0x0582D2, 122);
            add16(BOSS7_DAMAGE, (uint16_t)(2 * (rd16(BLOW) & 0xFF)));
            wr16(SPECIAL_HIT, 0);
            wr16(BLOW_LANDED, 0);
            wr16(BOSS7_STRUCK, 1);
        }
    }
    if (end) {
        charge(0x058266, (side ? 2 : 0) + 108);
        wr16(SOUND_REQUEST, 0x230);
        wr32(a + O_STEP, 0x05839E);
        start_over(a);
    }
    charge(0x05828E, 116);
}

/* $5839E: the puff a piece goes in. */
static void piece_puff_step(uint32_t a)
{
    uint32_t s = spawn_start(0x05839E, 250);
    wr16(s + HIT, 0);
    wr16(s + FLAGS, 1);
    place(a, s);
    add16(a + O_CLOCK, 1);
    int16_t clock = (int16_t)rd16(a + O_CLOCK);
    if (clock >= 4)
        charge(0x0583D4, 2 + 26);
    if (clock >= 8) {
        charge(0x0583DE, 2 + 20);
        object_leave(a, s);
        charge(0x0583E4, 114);
        start_over(a);
        add16(SPECIAL_GONE, 1);
        add16(SPECIAL_DRAWN, 0xFFFF);
    } else {
        charge(clock < 4 ? 0x05840C : 0x058416, 26);
        wr16(s + TILE, clock < 4 ? 0x3CE : 0x3CF);
        charge(0x058420, 76);
        wr16(s + FLAGS, 0x11);
        add32(SPECIAL_NEXT, 16);
        wr16(a, rd16(SPECIAL_DRAWN));
    }
    charge(0x058436, 116);
}

/* $588EA: before they go the flames are in the boss's arms, till the last of three has been there
   for $10 ticks. */
static uint32_t flame_waits(uint32_t a, uint32_t s)
{
    charge(0x0588EA, 46);
    add16(a + O_CLOCK, 1);
    int16_t clock = (int16_t)rd16(a + O_CLOCK);
    if (clock > 4)
        charge(0x0588FA, 2 + 18);
    if (clock > 8)
        charge(0x058902, 2 + 18);
    if (clock > 0x10) {
        bool one = a == object(2), last = one || a == object(5);
        charge(0x05890A, 2 + 24);
        if (!one)
            charge(0x05891E, 24);
        charge(last ? 0x058914 : 0x058926, one ? 2 + 36 : last ? 36 : -2 + 16);
        if (last)
            wr16(FLAMES_GO, 1);
        return s;
    }
    uint32_t n = clock > 8 ? 2 : clock > 4;
    charge(0x058928 + 10 * n, 26);
    wr16(a + O_FRAME, (uint16_t)n);
    charge(0x058946, 104);
    wr16(s + TILE, 0x2D7);
    wr16(s + FLAGS, 0xF);
    return drawn(a, s, 0);
}

/* $58796: a flame grows on its way to the side of the screen, or to the ground. */
static uint32_t flame_step(uint32_t a, uint32_t s)
{
    charge(0x058796, 62);
    add16(OBJECTS_DRAWN, 1);
    wr16(s + FLAGS, 0);
    if (!rd16(FLAMES_GO)) {
        charge(0x0587AC, 2 + 50);
        place(a, s);
        return flame_waits(a, s);
    }
    bool waits = rd16(a + O_N);
    charge(0x0587BC, 22);
    if (!waits) {
        charge(0x0587C4, 2 + 40);
        add32(a + O_X, rd32(a + O_DX));
    }
    charge(0x0587CC, 42);
    if (!waits) {
        charge(0x0587DA, 2 + 66);
        add32(a + O_Y, rd32(a + O_DY));
        wr16(a + O_WHO, 1);
    } else {
        charge(0x0587EC, 16);
        add16(a + O_N, 0xFFFF);
    }
    charge(0x0587F0, 66);
    place(a, s);
    animate(0x058806, a, 1, 3);

    charge(0x058820, 22);
    if (!rd16(a + O_WHO)) {
        charge(0x058828, 2 + 26);
        wr16(s + TILE, 0x2D7);
    } else {
        int16_t ticks = (int16_t)rd16(a + O_TICKS);
        int n = 0;
        for (; n < 3; n++) {
            charge(0x058832 + 0x14u * (unsigned)n, 26);
            if (ticks <= 0x10 * (n + 1))
                break;
        }
        if (n < 3) {
            charge(0x05883C + 0x14u * (unsigned)n, 2 + 26);
            wr16(s + TILE, (uint16_t)(0x312 + 4 * n));
            charge(0x05886E, 26);
            add16(a + O_TICKS, 1);
        } else {
            charge(0x058876, 42);
            wr16(s + TILE, frame_tile(0x0588D4, a));
        }
    }
    charge(0x058882, 72);
    wr16(s + FLAGS, 0xF);
    s = drawn(a, s, 0);
    touch_sides(a);
    charge(0x05889A, 26);
    bool side = rd16(TOUCHED), end = side;
    if (!side) {
        charge(0x0588DA, 26);
        end = (int16_t)rd16(a + O_Y) >= 0xD0;
        if (end) {
            charge(0x0588E2, -2 + 26);
            wr16(a + O_Y, 0xD0);
        }
    }
    if (end) {
        charge(0x0588A4, (side ? 2 : 0) + 128);
        wr32(a + O_STEP, 0x05896C);
        wr32(a + O_DX, 0x10000);
        start_over(a);
        wr16(a + O_WHO, 0);
    }
    charge(0x0588D2, 16);
    return s;
}

/* $58C80, $58CC0: where player p's first flame is now goes to the top of its trail. */
static void flame_trail(uint32_t p, uint32_t a)
{
    uint32_t blk = p ? 0x058CC0 : 0x058C80, trail = FLAME_TRAILS + 0x7A * p;
    charge(blk, 128);
    for (uint32_t i = TRAIL_LEN; --i;) {
        charge(blk + 0x12, 72);
        wr16(trail + 2 * i, rd16(trail + 2 * (i - 1)));
    }
    charge(blk + 0x2A, -2 + 178);
    wr16(trail, (uint16_t)(rd16(a + O_X) << 8) | rd16(a + O_Y));
}

/* Player p's first flame: down to the ground and along it till it's below the player, and then
   up. */
static void flame_leads(uint32_t p, uint32_t a, uint32_t s)
{
    uint32_t up = FLAMES_UP + 2 * p, b = player(p), blk = p ? 0x058B54 : 0x058B0E;
    charge(0x058A80, 24);
    charge(p ? 0x058A9A : 0x058A8A, (p ? 0 : 2) + 30);
    if (rd16(up)) {
        charge(0x058B9A, 98);
        add32(a + O_Y, 0xFFFF0000);
        place(a, s);
        if ((int16_t)rd16(a + O_Y) <= 0xA0) {
            charge(0x058BB8, 2 + 40);
            wr16(a + O_Y, 0xA0);
            charge(p ? 0x058BD4 : 0x058BC8, (p ? 0 : 2) + 30);
            wr16(up, 0);
        }
        return;
    }
    if (!p)
        charge(0x058A96, 2 + 10);
    charge(0x058AA6, (p ? 2 : 0) + 48);
    bool ground = ground_find(s, true) & 1; /* by the sprite, as the last tick left it */
    charge(0x058AB6, 40);
    if (!ground) {
        charge(0x058AC2, 2 + 62);
        add32(a + O_Y, 0x10000);
        wr16(s + Y, rd16(a + O_Y));
        return;
    }
    bool right = (int16_t)rd16(b + X) >= (int16_t)rd16(a + O_X);
    uint32_t dx = rd32(a + O_DX);
    charge(0x058AD4, 34);
    charge(right ? 0x058AF2 : 0x058AE0, (right ? 0 : 2) + 70);
    add32(a + O_X, right ? dx : 0u - dx);
    wr16(s + X, rd16(a + O_X));
    charge(0x058B04, 24);

    /* not while they fall or are hurt, by players.c's FALL, HURT and OUT, or on the ground */
    static const uint16_t Going[3] = {0xB, 0xD, 0xE};
    for (uint32_t i = 0; i < 3; i++) {
        charge(blk + (i ? 0x06 + 0x0A * i : 0), i ? 2 + 26 : (p ? 0 : 2) + 38);
        if (rd16(b + P_DOING) == Going[i])
            return;
    }
    charge(blk + 0x24, 2 + 26);
    if ((int16_t)rd16(b + Y) >= 0xD0)
        return;
    charge(blk + 0x2E, 2 + 34);
    if (rd16(a + O_X) != rd16(b + X))
        return;
    charge(blk + 0x3A, 2 + 30);
    wr16(up, 1);
}

/* $5896C: the first one goes after its player, and the other two go where that was. */
static uint32_t flame_after_step(uint32_t a, uint32_t s)
{
    uint32_t i = (a - OBJECTS) / 0x20, p = i / 3, n = i % 3;
    charge(0x05896C, 88);
    add16(OBJECTS_DRAWN, 1);
    wr16(s + TYPE, 0x8071);
    wr16(s + FLAGS, 0);
    add16(a + O_N, 1);
    if (i) {
        static const uint8_t Test[6] = {0, 2, 3, 1, 4, 5}; /* the original's order */
        for (uint32_t t = 1; t <= Test[i]; t++)
            charge(t == 1 ? 0x058998 : 0x0589B0 + 10 * (t - 2), (t > 2 ? 2 : 0) + 24);
    }
    if (!n) {
        charge(p ? 0x0589A2 : 0x05898A, 2 + 18);
        flame_trail(p, a);
        charge(p ? 0x0589A6 : 0x05898E, 22);
        flame_leads(p, a, s);
    } else {
        uint16_t at = rd16(FLAME_TRAILS + 0x7A * p + 0x1E * n);
        charge(0x0589D8 + 0x26 * (2 * p + n - 1), 116);
        wr16(a + O_X, at >> 8);
        wr16(a + O_Y, at & 0xFF);
        charge(0x058A70, 50);
        place(a, s);
    }
    charge(0x058BE0, 46);
    animate(0x058BF0, a, 1, 3);
    charge(0x058C0A, 104);
    wr16(s + TILE, frame_tile(0x058C5C, a));
    wr16(s + FLAGS, 0xF);
    s = drawn(a, s, 0);
    charge(0x058C62, 64);
    if ((int16_t)rd16(0x058C78 + 2u * (rd16(FLAMES_FIRED) - 1u)) <= (int16_t)rd16(a + O_N)) {
        charge(0x058C76, -2 + 10);
        charge(0x058C2C, 124);
        wr16(SOUND_REQUEST, 0x230);
        wr32(a + O_STEP, 0x058D00);
        start_over(a);
        wr16(a + O_WHO, 0);
    }
    charge(0x058C5A, 16);
    return s;
}

/* $58D00: the puff a flame goes in. */
static uint32_t flame_puff_step(uint32_t a, uint32_t s)
{
    charge(0x058D00, 182);
    add16(OBJECTS_DRAWN, 1);
    look(s, 0, 0);
    place(a, s);
    add16(a + O_CLOCK, 1);
    if (rd16(a + O_CLOCK) & 8) {
        charge(0x058D3E, 2 + 58);
        wr16(a + O_CLOCK, 0);
        add16(a + O_FRAME, 1);
        if ((int16_t)rd16(a + O_FRAME) >= 3) {
            charge(0x058D52, 2 + 20);
            object_leave(a, s);
            charge(0x058D58, 56);
            add16(OBJECTS_GONE, 1);
            wr16(SPECIAL_HIT, 0);
            return s;
        }
    }
    charge(0x058D66, 110);
    wr16(s + FLAGS, 0xF);
    wr16(s + TILE, frame_tile(0x058D86, a));
    return drawn(a, s, 0);
}

/* An object of a special round's own, if what it's doing is one of these. *s is where its sprite
   goes, and then the next one's. */
bool boss_object_step(uint32_t step, uint32_t a, uint32_t *s)
{
    switch (step) {
    case 0x050FA6:
        fall_step(a);
        return true;
    case 0x051260:
        hop_step(a);
        return true;
    case 0x0515DA:
        walk_step(a);
        return true;
    case 0x051964:
        spawn_puff_step(a);
        return true;
    case 0x05218E:
        *s = end_blast_step(a, *s);
        return true;
    case 0x0541D0:
        arc_step(a);
        return true;
    case 0x057F8A:
        *s = rock_step(a, *s);
        return true;
    case 0x058142:
        *s = rock_breaks_step(a, *s);
        return true;
    case 0x0581F2:
        piece_step(a);
        return true;
    case 0x05839E:
        piece_puff_step(a);
        return true;
    case 0x058796:
        *s = flame_step(a, *s);
        return true;
    case 0x05896C:
        *s = flame_after_step(a, *s);
        return true;
    case 0x058D00:
        *s = flame_puff_step(a, *s);
        return true;
    default:
        return false;
    }
}
