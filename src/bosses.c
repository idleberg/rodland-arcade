/* What the special rounds have in place of the flowers, so far the first two's: their
   bosses and what comes out of them. Charges as in game.c. */
#include "actors.h"
#include "game.h"

/* What the original has for every special round, or for several. Their branches for the
   other rounds aren't here yet, only the tests that the first two come by. */
static bool second(void) { return rd16(SPECIAL_ROUND) == 2; }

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
#define PART_LIT 0x0F5D10u    /* 1: in the blow's colours */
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

/* $4F09A */
static void touch_way_off(uint32_t a)
{
    int16_t x = (int16_t)rd16(a + O_X), y = (int16_t)rd16(a + O_Y);
    unsigned at = 0;
    charge(0x04F09A, 110);
    if (x < -8)
        at = 1;
    else {
        charge(0x04F0B0, 2 + 26);
        if (x >= 0x100)
            at = 1;
        else {
            charge(0x04F0BA, 2 + 26);
            if (y < -0x20)
                at = 2;
            else {
                charge(0x04F0C4, 2 + 26);
                if (y >= 0x100)
                    at = 2;
                else
                    charge(0x04F0CE, 2 + 10);
            }
        }
    }
    if (at)
        charge(at == 1 ? 0x04F0D2 : 0x04F0DE, at == 1 ? 30 : 20);
    wr16(WAY_OFF, (uint16_t)at);
    charge(0x04F0E6, 84);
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
    if (is_ball(a))
        charge(blk + 0x0A, 2 + 26);
    else if (blk == 0x050FD4)
        charge(blk + 0x14, 16);
    else {
        charge(blk + 0x14, 30);
        charge(blk + 0x2A, 16);
    }
    wr16(s + FLAGS, is_ball(a) ? 0xF : 4);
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

/* Its tile while it isn't walking. test is where the original looks for the ball, and tile
   where it sets anyone else's. */
static void spawn_tile(uint32_t test, uint32_t tile, uint32_t a, uint32_t s)
{
    if (is_ball(a)) {
        charge(test + 0x0A, 2 + 26);
        wr16(s + TILE, 0x296);
        return;
    }
    charge(test + 0x14, 30);
    charge(test + 0x20, 2 + 30);
    if (second())
        charge(test + 0x2C, 2 + 30);
    charge(tile + (second() ? 0x0A : 0), 26);
    wr16(s + TILE, second() ? 0x7FC : 0x7FA);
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
    touch_way_off(a);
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

/* $50FA6: straight down, to the ground. */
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
    charge(0x05101E, 56);
    wr32(a + O_DY, 0x20000);
    add32(a + O_Y, 0x20000);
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
        charge(0x0510A4, 46);
        wr16(s + TILE, 0x7FA);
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
    charge(0x05133A, 2 + 30);
    bool late = rd16(BOSS_LATE), high = late && !second();
    if (!second())
        charge(0x051346, 2 + 26);
    charge(high ? 0x051350 : 0x051356, high ? 2 + 28 : 16);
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
    spawn_tile(0x0513DC, 0x05141E, a, s);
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
        if (is_ball(a))
            charge(0x051750, 2 + 32);
        else {
            charge(0x051782, 30);
            charge(0x05178E, 2 + 30);
            if (second())
                charge(0x05179A, 2 + 30);
            charge(second() ? 0x0517BA : 0x0517B0, 32);
        }
        wr16(s + TILE, frame_tile(is_ball(a) ? 0x05175A : second() ? 0x051772 : 0x05176A, a));
    } else {
        charge(0x0516AA, 66);
        place(a, s);
        spawn_tile(0x0516B6, 0x0516F8, a, s);
    }
    charge(0x0517CE, 38);
    wr16(a, rd16(SPECIAL_DRAWN));
    spawn_end(&Walk, a, s);
}

/* $51964: the puff it goes in, and then the ball or the ricochet, if it's one that turns
   into it. */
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
        charge(0x051A9A, 26);
        if (is_ball(a))
            charge(0x051AA4, 2 + 26);
        else {
            charge(0x051AAE, 30);
            charge(0x051ABA, 2 + 30);
            if (second())
                charge(0x051AC6, 2 + 30);
            charge(second() ? 0x051AE6 : 0x051ADC, 26);
        }
        wr16(s + TILE, is_ball(a) ? 0x297 : second() ? 0x7FD : 0x7F9);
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
            if (second()) {
                charge(0x051A30, 30);
                charge(0x051A3C, 2 + 74);
                wr32(a + O_STEP, 0x04CB16);
                add16(RICOCHET_DROPS, 1);
                wr16(BALL_ON, 0);
            } else {
                charge(0x051A14, 2 + 82);
                wr32(a + O_STEP, 0x04C5A4);
                wr32(a + O_DX, 0xFFFF0000);
                wr32(a + O_DY, 0);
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

/* $51F82: what comes once a boss is beaten: blasts, then one last spawn, and the round is
   over when it's gone. The other rounds start a step earlier, with their boss leaving, and
   the second has no last spawn. */
static void boss_end_step(void)
{
    uint32_t a = object(0);
    charge(0x051F82, 160);
    switch (rd16(END_STEP)) {
    case 0:
        boss2_leaves();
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

/* $5061A: a spawn, in the first free slot. */
static void spawn(void)
{
    charge(0x05061A, 30);
    charge(0x050626, 2 + 30);
    charge(0x050632, 2 + 20);
    wr16(SPAWN_DUE, 0);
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
    /* with every slot taken, the last one's object may still turn into a ball or a ricochet */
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
#define BOSS2_LEG 0x0F5C66u   /* which of its ways it's on, of $F: up, staying, down */
#define BOSS2_X 0x0F5C68u     /* where the last one ended */
#define BOSS2_Y 0x0F5C6Au
#define BOSS2_CLOCK 0x0F5C7Cu /* a third one, with BOSS_RESTED and BOSS_MOVED */
#define BOSS2_FACE 0x0F5D1Eu  /* of three: to the left, to the right, ahead */
#define BOSS2_FACE_WAS 0x0F5D20u
#define BOSS2_DOING 0x0F5CD4u
#define BOSS2_DAMAGE (PART_DAMAGE + 4)
#define BOSS2_SPAWN_N 0x0F5D1Cu /* how many times to spawn there have been in this shape */

/* What there is to draw besides its spout. */
enum boss2_doing { AT_REST, SPOUTS, STRUCK, DAZED, BEATEN, RECOVERS };

/* $1AC34: how many blows it takes, by the difficulty. The last special round's and the
   other episode's tests aren't here yet. */
static uint16_t boss_limit(void)
{
    charge(0x01AC34, 66);
    charge(0x01AC4E, 42);
    charge(0x01AC68, 106);
    return rd16(0x01AC7E + 8u * rd16(SPECIAL_ROUND) + 2u * rd16(DIFFICULTY));
}

/* $53F70: a blow, or the time is up. */
static void boss2_hit(void)
{
    uint16_t hit = rd16(SPECIAL_HIT), doing = rd16(BOSS2_DOING);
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
                    wr16(BOSS2_DOING, STRUCK);
                    wr16(SOUND_REQUEST, 0x222);
                    blow_points(0x050310, hit, 0x100);
                    charge(0x054002, 10);
                }
            }
        }
    }
    if (beaten) {
        charge(0x054006, 50);
        wr16(BOSS2_DOING, BEATEN);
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
    wr16(BOSS2_DOING, STRUCK);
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
        uint16_t doing = rd16(BOSS2_DOING);
        if (doing != STRUCK)
            charge(0x0540DC, 2 + 30);
        if (doing != STRUCK && doing != BEATEN)
            charge(0x0540E8, 2 + 30);
        if (doing != STRUCK && doing != BEATEN && doing != DAZED) {
            charge(0x0540F4, 2 + 20);
            wr16(BOSS2_DOING, SPOUTS);
        }
        charge(0x0540FC, 70);
        add16(BOSS2_SPAWN_N, 1);
        add16(SHAPE_NEXT, 1);
        if ((int16_t)rd16(BOSS_Y) >= 0xF50) {
            uint32_t leg = rd16(BOSS2_LEG), i = 0;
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

static void boss2_keep_place(void)
{
    wr16(BOSS2_X, rd16(BOSS_X));
    wr16(BOSS2_Y, rd16(BOSS_Y));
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
        add16(BOSS2_LEG, 1);
        boss2_keep_place();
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
        add16(BOSS2_LEG, 1);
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
        add16(BOSS2_LEG, 1);
        over = rd16(BOSS2_LEG) == 0xF;
        if (over) {
            charge(0x0535C4, 2 + 36);
            wr16(BOSS2_LEG, 0);
        } else {
            charge(0x0535CC, 56);
            boss2_keep_place();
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
    uint32_t leg = rd16(BOSS2_LEG);
    charge(0x0533DC, 64);
    Way[leg % 3](leg / 3);
}

/* $51FB2, but for its end: once beaten it goes up a little, shaking, and then down and out. */
static void boss2_leaves(void)
{
    charge(0x051FB2, 30);
    charge(0x051FEE, 26);
    if (!rd16(BOSS_SINKS)) {
        uint16_t clock = rd16(BOSS2_CLOCK);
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
                wr16(BOSS2_CLOCK, 0);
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

/* $53A3C: 2 by 2 tiles. The fourth boss's colours aren't here yet. */
static void boss2_tiles(uint32_t dst, uint32_t tiles)
{
    charge(0x053A3C, 4);
    for (uint32_t i = 0; i < 4; i++) {
        charge(0x053A3E, 38);
        charge(0x053A66, 8);
        charge(0x053A6A, 30);
        wr16(dst + 0x20 * (i / 2) + 2 * (i & 1), rd16(tiles + 2 * i) | 0x6000);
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
        boss2_tiles(SCROLL2_RAM + 0xB0, tiles + 0x10);
        at += 0x10;
    }
    charge(at, c);
    if (blk == 0x053944 && face < 2)
        charge(0x0539AC, 18);
    boss2_tiles(SCROLL2_RAM + (face == 2 ? 0x130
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
        wr16(BOSS2_DOING, DAZED);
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
        wr16(BOSS2_CLOCK, 0);
        wr16(BOSS_ACTS, 1);
    }
    uint16_t clock = rd16(BOSS2_CLOCK);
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
        wr16(BOSS2_CLOCK, 0);
        wr16(BOSS_ACTS, 0);
        wr16(BOSS2_DOING, RECOVERS);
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
        switch ((enum boss2_doing)rd16(BOSS2_DOING)) {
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
            wr16(BOSS2_CLOCK, 0);
            break;
        case RECOVERS: {
            bool two = rd16(BOSS2_FACE) == 2;
            charge(0x053944, 30);
            boss2_eyes(0x053944, 0x10, 0x0539B8, two ? 42 : 34);
            if (two)
                charge(0x0539A8, 10);
            charge(0x0539B0, 36);
            wr16(BOSS2_DOING, AT_REST);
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
    add16(BOSS2_CLOCK, 1);
    add16(SHAPE_CLOCK, 1);
}

/* An object of the first two special rounds', if what it's doing is one of these. *s is
   where its sprite goes, and then the next one's. */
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
    default:
        return false;
    }
}
