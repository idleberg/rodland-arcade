/* The round's enemies, once a tick, in a round and in the demo: what each is up to,
   where that takes it, its animation and its shots. Charges as in game.c. */
#include "actors.h"
#include "game.h"

#define LATE_LIVES 0x0F48B4u /* the lives each player had then */

/* The shots, 5 of 34 bytes. */
#define SHOTS 0x0F48C2u
#define SHOT_COUNT 5u
#define SHOT_SIZE 34u
#define S_KIND 0x0 /* its enemy's, or 0. Bit 15: the seventh kind's loops */
#define S_FRAME 0x2
#define S_CLOCK 0x4 /* 16.16 */
#define S_X_PART 0x8
#define S_Y_PART 0xC
#define S_ANGLE 0x10   /* it goes by: up to $80, straight down, or $C0, straight up */
#define S_OVER 0x14    /* -1: its enemy is done with it. The seventh kind's counts its wait here */
#define S_CORNERS 0x14 /* kind $16's instead: 1 if it goes out by the corners */
#define S_SPRITE 0x16
#define S_RESULT 0x1A
#define S_ENDS 0x1C /* kind $16's: 1 once it's over, for its last frames */
#define S_FROM 0x1E /* and its enemy's X and Y when it was thrown */

/* A record: where the enemy and its sprite are, the list of its animations, then what
   it starts as. */
#define R_ANIMATIONS 0x8
#define R_FLAGS 0xC
#define R_X 0xE
#define R_Y 0x10
#define R_KIND 0x14
#define R_SPEED 0x16
#define R_CLIMB 0x18
#define R_DROP 0x1A
#define TURNED 0x0467FEu
#define LATE_1 0x04681Au /* the late ones', in each episode */
#define LATE_2 0x046836u

/* E_DOING. The two animations a list has besides are never started. */
enum {
    RIGHT = 1,
    LEFT,
    CLIMB_DOWN,
    CLIMB_UP,
    SHOOT,
    SHOOT_TOO,
    CAUGHT,
    HANG = 0xA,
    FALL,
    STAND,
    DIE,
    HURT = 0xF,
    APPEAR = 0x11,
    BEATEN,
    IDLE,
    PUSHED,
};

/* E_STICK: an enemy goes by a stick, as a player does. */
#define GO_RIGHT 1
#define GO_LEFT 2
#define GO_DOWN 4
#define GO_UP 8
#define FIRE 0x10
#define FIRE_TOO 0x20

/* Half a turn of the table's 256 to the circle. */
uint32_t cosine(unsigned angle) { return rd32(0x002F10 + 4 * angle); }

/* A quarter of a turn behind it. blk is where the original has its two corrections. */
uint32_t sine(uint32_t blk, uint16_t angle)
{
    int at = angle & 0xFF, i = at - 0x40;
    if (i < 0) {
        charge(blk, -2 + 4);
        i = -i;
    }
    charge(blk + 2, 18);
    if (at >= 0xC0) {
        charge(blk + 8, -2 + 16);
        i = 0x100 - i;
    }
    return cosine((unsigned)i);
}

/* The original's compares of its kind with n of them, from blk. extra: falling
   through to the first. */
static bool kind_in(uint32_t blk, int extra, uint32_t a, const uint16_t *kinds, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        charge(blk + 8 * i, (unsigned)((i ? -2 : extra) + 26));
        if (rd16(a + E_KIND) == kinds[i])
            return true;
    }
    return false;
}

/* These go up and down as they go along. */
static const uint16_t Fliers[6] = {0x308, 0x309, 0x30A, 0x1208, 0x1209, 0x120A};

/* $12F40: takes it out of the round. */
static void enemy_clear(uint32_t a, uint32_t s)
{
    charge(0x012F40, 68);
    for (uint32_t w = 0; w < 0xA0; w += 2) {
        charge(0x012F4E, 22);
        wr16(a + w, 0);
    }
    charge(0x012F54, 4 + 176);
    wr32(s + TYPE, 0); /* and HIT */
    wr32(s + BOXES, 0);
    wr16(s + FLAGS, 0);
    wr16(s + X, 0x180);
    wr16(s + Y, 0x180);
    wr16(s + TILE, 0);
}

/* $1347E, $134F2, $1359E, $1364A: E_TARGET is the nearer player, or the farther; or
   it's lead ahead of where the nearer one is going. */
static void target_player(uint32_t blk, uint32_t a, uint32_t s, uint16_t lead, bool farther)
{
    uint32_t p = 1;
    unsigned extra = 0;
    charge(blk, 118);
    if (rd16(player(0) + P_IN)) {
        charge(blk + 0x18, 2 + 22);
        p = 0;
        if (rd16(player(1) + P_IN)) {
            int16_t off[2], x = (int16_t)rd16(s + X);
            charge(blk + 0x20, 2 + 86);
            for (uint32_t i = 0; i < 2; i++) {
                int16_t to = (int16_t)rd16(player(i) + X);
                off[i] = (int16_t)(to - x);
                if (to < x) {
                    charge(blk + 0x3C + 6 * i, -2 + 4);
                    off[i] = (int16_t)-off[i];
                }
                charge(blk + 0x3E + 6 * i, 14);
            }
            p = farther ? off[0] < off[1] : off[0] > off[1];
            extra = p ? 0 : (unsigned)-2;
        }
    }
    charge(blk + (p ? 0x5C : 0x48), extra + (p ? 56 : 66) - (lead ? 4 : 0));
    uint16_t x = rd16(player(p) + X), y = rd16(player(p) + Y);
    wr16(a + E_PLAYER, (uint16_t)(p + 1));
    if (lead) {
        uint16_t stick = rd16(player(p) + P_INPUT);
        for (unsigned i = 0; i < 4; i++) {
            charge(blk + 0x6E + 10 * i, 20);
            if (stick >> i & 1) {
                charge(blk + 0x74 + 10 * i, -2 + 8);
                *(i < 2 ? &x : &y) += i & 1 ? (uint16_t)-lead : lead;
            }
        }
        x &= 0xFF, y &= 0xFF;
    }
    charge(blk + (lead ? 0x96 : 0x6E), lead ? 132 : 92);
    wr16(a + E_TARGET_X, x);
    wr16(a + E_TARGET_Y, y);
}

/* The target is where it's facing, up to reach away, and level with it, or no higher
   if below. */
static bool in_reach(uint32_t blk, uint32_t a, int16_t reach, bool below)
{
    int16_t x = (int16_t)rd16(a + X), to = (int16_t)rd16(a + E_TARGET_X);
    int16_t y = (int16_t)rd16(a + Y), to_y = (int16_t)rd16(a + E_TARGET_Y);
    charge(blk, 22);
    if (below ? y > to_y : y != to_y)
        return false;
    charge(blk + 8, 2 + 20);
    bool right = rd16(a + FLAGS) & FACING;
    blk += right ? 0x22 : 0x0E;
    charge(blk, (right ? 0 : -2) + 22);
    if (right ? x > to : x < to)
        return false;
    charge(blk + 8, 2 + 18);
    if (right ? x - to < -reach : x - to > reach)
        return false;
    charge(blk + 0x10, 2 + 10);
    return true;
}

/* Two either way from the target, along one axis. The screen's edge splits that. */
static bool level_with(uint32_t blk, uint16_t at, uint16_t to)
{
    uint16_t from = (to - 2) & 0xFF;
    charge(blk, 38);
    if ((int16_t)at < from)
        return false;
    charge(blk + 0x10, 2 + 26);
    if ((int16_t)at > ((from + 4) & 0xFF))
        return false;
    charge(blk + 0x1C, 2 + 10);
    return true;
}

/* $13918: either axis will do for these, which have another shot too. That one's test
   is the wrong way round: it passes only past the screen's edge. */
static uint16_t fires_either(uint32_t a)
{
    int16_t x = (int16_t)rd16(a + X), y = (int16_t)rd16(a + Y);
    int16_t to = (int16_t)rd16(a + E_TARGET_X), to_y = (int16_t)rd16(a + E_TARGET_Y);
    int16_t from = (to_y - 2) & 0xFF;
    unsigned extra = 0;
    charge(0x013918, 38);
    if (y >= from) {
        charge(0x013926, -2 + 26);
        if (y <= ((from + 4) & 0xFF)) {
            charge(0x01394C, 10);
            return FIRE;
        }
        extra = (unsigned)-2;
    }
    charge(0x013930, extra + 38);
    from = (to - 2) & 0xFF;
    if (x >= from) {
        charge(0x013940, 2 + 26);
        if (x <= ((from + 4) & 0xFF)) {
            charge(0x01394C, 2 + 10);
            return FIRE;
        }
    }
    charge(0x013950, 94);
    if (((x - 0x30) & 0xFF) < to)
        return 0;
    charge(0x01397A, -2 + 22);
    if (((x + 0x30) & 0xFF) > to)
        return 0;
    charge(0x013980, -2 + 22);
    if (((y - 0x30) & 0xFF) < to_y)
        return 0;
    charge(0x013986, -2 + 22);
    if (((y + 0x30) & 0xFF) > to_y)
        return 0;
    charge(0x01398C, -2 + 10);
    return FIRE_TOO;
}

/* $1372C: whether it fires at its target from here, by its kind. */
static uint16_t fires(uint32_t a)
{
    /* as the original compares them, one of them twice */
    static const struct {
        uint16_t kind;
        enum { REACH, REACH_BELOW, ROW, COLUMN, EITHER } how;
        uint32_t blk;
        int16_t reach;
    } Way[23] = {
        {0x104, REACH_BELOW, 0x013836, 0x32},
        {0x105, REACH_BELOW, 0x013836, 0x32},
        {0x206, ROW, 0x0138D8, 0},
        {0x207, ROW, 0x0138D8, 0},
        {0x40B, REACH, 0x01386C, 0x40},
        {0x40C, REACH, 0x01386C, 0x40},
        {0x50D, REACH, 0x013800, 0x20},
        {0x50E, REACH, 0x013800, 0x20},
        {0x60F, COLUMN, 0x0138F8, 0},
        {0x610, COLUMN, 0x0138F8, 0},
        {0x711, REACH, 0x0138A2, 0x52},
        {0x712, REACH, 0x0138A2, 0x52},
        {0x1004, REACH_BELOW, 0x013836, 0x32},
        {0x1004, REACH_BELOW, 0x013836, 0x32},
        {0x130B, REACH, 0x01386C, 0x40},
        {0x130C, REACH, 0x01386C, 0x40},
        {0x150F, COLUMN, 0x0138F8, 0},
        {0x1510, COLUMN, 0x0138F8, 0},
        {0x1106, ROW, 0x0138D8, 0},
        {0x1107, ROW, 0x0138D8, 0},
        {0x140D, COLUMN, 0x0138F8, 0},
        {0x140E, COLUMN, 0x0138F8, 0},
        {0x1611, EITHER, 0x013918, 0},
    };
    uint16_t kind = rd16(a + E_KIND);
    unsigned i = 0;
    while (i < 23 && kind != Way[i].kind) {
        i++;
        charge(0x01373C + 8 * i, 2 + 18);
    }
    if (i == 23) {
        if (kind == 0x1612)
            return fires_either(a);
        charge(0x0137FC, 2 + 10);
        return 0;
    }
    bool fire;
    switch (Way[i].how) {
    case ROW:
        fire = level_with(Way[i].blk, rd16(a + Y), rd16(a + E_TARGET_Y));
        break;
    case COLUMN:
        fire = level_with(Way[i].blk, rd16(a + X), rd16(a + E_TARGET_X));
        break;
    case EITHER:
        return fires_either(a);
    default:
        fire = in_reach(Way[i].blk, a, Way[i].reach, Way[i].how == REACH_BELOW);
    }
    return fire ? FIRE : 0;
}

/* The stick the way it's facing. */
static uint16_t stick_ahead(uint32_t a)
{
    charge(0x0139DA, 26);
    bool right = rd16(a + FLAGS) & FACING;
    charge(right ? 0x0139E8 : 0x0139E2, (right ? 0 : -2) + 20);
    return right ? GO_RIGHT : GO_LEFT;
}

/* The stick to its target: up or down first, for the ladders, and on the way it's
   facing. */
static uint16_t to_target(uint32_t a)
{
    uint16_t doing = rd16(a + E_DOING), stick = 0;
    bool on = true, down = false;
    charge(0x013990, 26);
    if (doing != CLIMB_UP)
        charge(0x013998, -2 + 26);
    if (doing != CLIMB_UP && doing != CLIMB_DOWN)
        charge(0x0139A0, -2 + 26);
    if (doing == CLIMB_UP || doing == CLIMB_DOWN || doing == HANG) { /* on as before */
        charge(0x0139A8, (doing == HANG ? -2 : 0) + 26);
        down = !(rd16(a + E_WAS_STICK) & GO_UP);
        if (down)
            charge(0x0139B0, -2 + 10);
    } else {
        int16_t y = (int16_t)rd16(a + Y), to = (int16_t)rd16(a + E_TARGET_Y);
        charge(0x0139B2, 34);
        if (to >= y) {
            charge(0x0139BC, -2 + 22);
            down = to > y;
            on = down;
        }
    }
    if (!on)
        charge(0x0139C2, -2 + 34);
    else {
        charge(down ? 0x0139D2 : 0x0139CC, 20);
        stick = down ? GO_DOWN : GO_UP;
    }
    return stick | stick_ahead(a);
}

/* $136BE */
static uint16_t enemy_steer(uint32_t a, uint32_t s)
{
    uint16_t doing = rd16(a + E_DOING), stick = 0;
    charge(0x0136BE, 88);
    if (doing != CLIMB_UP)
        charge(0x0136CC, -2 + 26);
    if (doing != CLIMB_UP && doing != CLIMB_DOWN)
        charge(0x0136D4, -2 + 10);
    else {
        int16_t x = (int16_t)rd16(a + X), to = (int16_t)rd16(a + E_TARGET_X);
        charge(0x0136D6, 26);
        if (!(rd16(a + E_SIDES) & 1))
            goto on;
        charge(0x0136E0, 2 + 34);
        if (rd16(a + E_TARGET_Y) != rd16(a + Y))
            goto on;
        charge(0x0136EC, 2 + 34);
        if (to >= x)
            charge(0x0136F6, -2 + 22);
        if (to != x) { /* off the ladder, to where it's at */
            charge(to < x ? 0x0136FE : 0x01370C, 54);
            wr32(a + E_LADDERS, 0);
            add16(s + X, to < x ? (uint16_t)-4 : 4);
            stick = stick_ahead(a);
            goto done;
        }
        charge(0x0136FC, -2 + 10);
    }
    uint16_t plan = rd16(a + E_PLAN) & 0xFF;
    charge(0x01371A, 26);
    if (plan != 0x45)
        charge(0x013722, -2 + 26);
    if (plan == 0x45 || plan == 0x47) {
        charge(0x01372C, (plan == 0x47 ? 2 : 0) + 66);
        stick = fires(a);
        if (stick) {
            if (stick == FIRE)
                charge(0x0139EE, 20);
            else
                charge(0x0139F6, 10);
            goto done;
        }
    }
on:
    stick = to_target(a);
done:
    charge(0x0139FA, 76);
    return stick;
}

/* What it goes by next, from the kind's own plans, and for how long. */
static uint16_t plan_pick(uint32_t a)
{
    charge(0x0131EE, 200);
    uint16_t row = (uint16_t)((rd16(ROUND) << 5) + (rd16(ROUND_SECONDS) >> 2 & 15) * 2);
    uint16_t left = (uint16_t)(rd16(ENEMY_COUNT) - rd16(ENEMIES_GONE)), i = (left & 7) * 4;
    if (rd16(PLAYERS_ON) == 3) {
        charge(0x013236, -2 + 4);
        i += 2;
    }
    charge(0x013238, 48);
    int16_t pace = (int16_t)(rd16(0x04149C + (uint32_t)(int16_t)row) + rd16(0x0418BC + i));
    uint16_t difficulty = rd16(DIFFICULTY);
    if (difficulty) {
        charge(0x013248, -2 + 30);
        if (difficulty != 3) {
            charge(0x013252, -2 + 30);
            if (difficulty == 1) {
                charge(0x01325C, -2 + 18);
                pace += 5;
            } else {
                charge(0x013262, 30);
                if (difficulty == 2) {
                    charge(0x01326C, -2 + 8);
                    pace += 10;
                }
            }
        }
    }
    charge(0x013270, 18);
    if (pace > 0x10) {
        charge(0x013276, -2 + 8);
        pace = 0x10;
    }
    charge(0x01327A, 114);
    wr16(a + E_PACE, (uint16_t)pace);
    uint32_t plans = rd32(0x040000 + 4u * (rd16(a + E_KIND) & 0xFF));
    uint16_t n = game_random(8);
    charge(0x01329E, 92);
    wr16(a + E_PLAN_N, n);
    uint16_t plan = rd16(plans + (uint32_t)(int16_t)(pace * 16 + 2 * n)) & 0xFF;
    if ((int16_t)left <= 2) { /* the last two come for the player, one way or another */
        charge(0x0132C0, -2 + 18);
        if ((int8_t)plan <= 0x44) {
            charge(0x0132C6, -2 + 18);
            plan = 0x44;
        } else {
            charge(0x0132CC, 18);
            if ((int8_t)plan > 0x47) {
                charge(0x0132D2, -2 + 8);
                plan = 0x47;
            }
        }
    }
    charge(0x0132D6, 96);
    wr16(a + E_PLAN, plan);
    wr16(a + E_PLAN_TICKS, rd16(0x04147C + 2u * (plan & 15)));
    return plan;
}

/* The speeds, by the round's seconds: four steps in the first 24, then one of two by the
   last digit. The table at $4192C has a speed for each step, and they don't only go up.
   Steady enemies always walk at the fourth step's, as in seconds 16 to 23, and climb and fall at
   the third's, as in 12 to 15. In rounds 1 and 2 that's close to the Amiga version's. */
static void speeds_pick(uint32_t a)
{
    static const struct {
        uint32_t blk;
        int16_t below;
        uint8_t c;
    } Step[4] = {
        {0x0132FA, 0x12, 22}, {0x013302, 0x16, 22}, {0x01330A, 0x24, 22}, {0x013312, 5, 30}};
    int16_t seconds = SteadyEnemies ? 0x16 : (int16_t)rd16(ROUND_SECONDS_BCD);
    unsigned step = 0;
    if (seconds >= 8)
        for (step = 1; step < 5; step++) {
            charge(Step[step - 1].blk, -2 + Step[step - 1].c);
            if ((step == 4 ? seconds & 15 : seconds) < Step[step - 1].below)
                break;
        }
    if (step == 5)
        charge(0x01331E, -2 + 4);
    charge(0x013320, 150);
    uint32_t speeds = 0x0418DC;
    uint32_t steps = 0x04192C + (uint32_t)(int16_t)(rd16(ROUND) << 4);
    uint16_t base = rd16(steps + 2 * step);
    int16_t n = (int16_t)(base + (rd16(a + E_SPEED_N) & 15));
    if (n > 9) {
        charge(0x013356, -2 + 8);
        n = 9;
    }
    charge(0x01335A, 134);
    wr32(a + E_SPEED, rd32(speeds + 8 * (uint32_t)n));
    wr32(a + E_PACES, rd32(speeds + 8 * (uint32_t)n + 4));
    if (SteadyEnemies)
        base = rd16(steps + 2 * 2);
    n = (int16_t)(base + (rd16(a + E_CLIMB_N) & 15));
    if (n > 9) {
        charge(0x01337C, -2 + 8);
        n = 9;
    }
    charge(0x013380, 138);
    uint32_t half = rd32(speeds + 8 * (uint32_t)n) >> 1;
    wr32(a + E_CLIMB, half + (half >> 1));
    wr32(a + E_CLIMB_PACES, rd32(speeds + 8 * (uint32_t)n + 4));
}

/* $13166: E_STICK for this tick, by a plan that's renewed as its time is up. An enemy
   with a shot out waits until it's gone, but for the kinds whose shots are parts of them. */
static void enemy_plan(uint32_t a, uint32_t s)
{
    static const uint16_t Parts[8] = {0x40B, 0x40C, 0x50D, 0x50E, 0x206, 0x207, 0x130B, 0x130C};
    uint16_t stick = 0;
    charge(0x013166, 54);
    if (!rd16(a + E_PLAN_TICKS)) {
        charge(0x013172, 2 + 34);
        if (rd32(a + E_RECORD) != TURNED && !kind_in(0x01317C, -2, a, Parts, 8)) {
            charge(0x0131BC, -2 + 26);
            uint32_t shot = rd32(a + E_SHOT);
            if (shot) {
                charge(0x0131C2, -2 + 38);
                if (rd16(shot)) {
                    charge(0x0131CC, -2 + 26);
                    wr16(a + E_STICK, 0);
                    charge(0x013478, 52);
                    return;
                }
                charge(0x0131D6, 104);
                add32(a + E_CLOCK, 0x10000);
                wr16(a + E_FRAME, 0);
                wr32(a + E_BUSY, 0); /* and E_ENDED */
                wr32(a + E_SHOT, 0);
            }
        }
        uint16_t plan = plan_pick(a);
        speeds_pick(a);
        /* $41 to $4B, in the order of the original's compares, and what each does */
        static const uint32_t Do[10] = {0x0133F4, 0x0133FC, 0x013404, 0x013404, 0x013404,
                                        0x013410, 0x013410, 0x01341C, 0x01341C, 0x013428};
        unsigned i = 0;
        while (i < 11 && plan != 0x41 + i) {
            charge(i < 10 ? 0x0133A4 + 8 * i : 0x0133F4, 2 + 18);
            i++;
        }
        if (i == 10) { /* fire, where it stands */
            unsigned extra = 0;
            uint16_t kind = rd16(a + E_KIND);
            stick = FIRE;
            charge(0x013434, 26);
            if (kind != 0x1611) {
                charge(0x01343C, -2 + 26);
                extra = (unsigned)-2;
            }
            if (kind == 0x1611 || kind == 0x1612) {
                charge(0x013444, extra + 28);
                uint16_t n = game_random(2);
                charge(0x01344E, 20);
                if (!(n & 1)) {
                    charge(0x013454, -2 + 28);
                    stick = FIRE_TOO;
                }
            }
            if (stick == FIRE)
                charge(0x013460, 28);
            goto done;
        }
        if (i < 10)
            charge(Do[i], 18);
        if (i >= 2 && i < 10) {
            if (i < 5)
                target_player(0x01347E, a, s, 0, false);
            else if (i < 7)
                target_player(0x0134F2, a, s, 0x10, false);
            else if (i < 9)
                target_player(0x01359E, a, s, 0x60, false);
            else
                target_player(0x01364A, a, s, 0, true);
            charge(Do[i] + 4, 18);
        }
    }
    charge(0x01346C, 18);
    stick = enemy_steer(a, s);
done:
    charge(0x013470, 28);
    wr16(a + E_STICK, stick);
    add16(a + E_PLAN_TICKS, 0xFFFF);
    charge(0x013478, 52);
}

/* What it does from the end of this tick, facing as it is. */
static void next(uint32_t a, uint32_t s, uint16_t doing)
{
    static const uint32_t Blk[] = {
        [SHOOT] = 0x0146B8,  [SHOOT_TOO] = 0x0146C6, [CAUGHT] = 0x0146D4, [HANG] = 0x0146FE,
        [FALL] = 0x014734,   [STAND] = 0x01476A,     [DIE] = 0x014778,    [HURT] = 0x014786,
        [APPEAR] = 0x0147A2, [BEATEN] = 0x0147B0,    [IDLE] = 0x0147BE,   [PUSHED] = 0x0147CC,
    };
    charge(Blk[doing], 52);
    wr16(a + E_NEXT, doing);
    wr16(a + E_NEXT_FLAGS, rd16(s + FLAGS));
}

/* $1465C, $1470C, $14742, and to the left $14670, $14720, $14756: the same, turned
   that way, to go, hang or fall. */
static void next_facing(uint32_t blk, uint32_t a, uint32_t s, uint16_t doing, bool left)
{
    uint16_t flags = rd16(s + FLAGS);
    charge(blk + (left ? 0x14 : 0), left ? 68 : 66);
    wr16(a + E_NEXT, doing);
    wr16(a + E_NEXT_FLAGS, left ? flags & ~FACING : flags | FACING);
}
static void next_walk(uint32_t a, uint32_t s, bool left)
{
    next_facing(0x01465C, a, s, left ? LEFT : RIGHT, left);
}

/* $14684, $1469E: the same, in the middle of a ladder. */
static void next_climb(uint32_t a, uint32_t s, bool up)
{
    charge(up ? 0x01469E : 0x014684, 92);
    wr16(a + E_NEXT, up ? CLIMB_UP : CLIMB_DOWN);
    wr16(a + E_NEXT_FLAGS, rd16(s + FLAGS));
    wr16(s + X, (rd16(s + X) & 0xFFF8) | 8);
}

/* $147F8 */
static void enemy_still(uint32_t a)
{
    charge(0x0147F8, 64);
    wr32(a + E_DX, 0);
    wr32(a + E_DY, 0);
}

/* It's still, from the original's call at blk, and that's all. */
static void halt(uint32_t blk, uint32_t a)
{
    charge(blk, 18);
    enemy_still(a);
    charge(blk + 4, 16);
}

/* $1480A, $148D6: along, on half a turn of the table for one that flies. */
static void walk(uint32_t a, bool left)
{
    uint32_t by = left ? 0xCC : 0;
    if (!kind_in(0x01480A + by, 0, a, Fliers, 6)) {
        charge(0x01483A + by, -2 + (left ? 78 : 72));
        wr32(a + E_DX, left ? 0u - rd32(a + E_SPEED) : rd32(a + E_SPEED));
        wr32(a + E_DY, 0);
        return;
    }
    by = left ? 0xCE : 0;
    charge(0x01484C + by, 106);
    uint16_t angle = rd16(a + E_ANGLE) & 0x7F;
    wr16(a + E_ANGLE, angle);
    charge(0x014876 + by, 82);
    uint32_t d = cosine(angle);
    if (left ? angle < 0x40 : angle >= 0x40) {
        charge(0x014886 + by, -2 + 6);
        d = 0u - d;
    }
    charge(0x014888 + by, 106);
    wr32(a + E_DX, d);
    d = sine(0x0148A8 + by, angle);
    charge(0x0148B8 + by, 82);
    if (angle > 0x40) {
        charge(0x0148C8 + by, -2 + 6);
        d = 0u - d;
    }
    charge(0x0148CA + by, 52);
    wr32(a + E_DY, d);
    add16(a + E_ANGLE, 2);
}

/* The rest of a climb, from the original's call at blk: $149A4, $149B6. */
static void climb(uint32_t blk, uint32_t a, bool up)
{
    charge(blk, 18);
    charge(up ? 0x0149B6 : 0x0149A4, up ? 78 : 72);
    wr32(a + E_DX, 0);
    wr32(a + E_DY, up ? 0u - rd32(a + E_CLIMB) : rd32(a + E_CLIMB));
    charge(blk + 4, 16);
}

/* $14632: an animation is to be seen through first. */
static bool enemy_busy(uint32_t a, uint32_t s)
{
    charge(0x014632, 38);
    if (rd16(a + E_BUSY)) {
        charge(0x01463E, -2 + 26);
        if (rd16(a + E_ENDED) != 1) {
            charge(0x014646, -2 + 64);
            wr16(a + E_NEXT, rd16(a + E_DOING));
            wr16(a + E_NEXT_FLAGS, rd16(s + FLAGS));
            return true;
        }
    }
    charge(0x014658, 20);
    return false;
}

/* $1460A and the three after it: E_LADDERS has it on a ladder at all, or with its
   middle, its foot or its head. */
enum { HEAD = 13, FOOT, MIDDLE, ANY = 31 };
static bool on_ladder(uint32_t a, unsigned bit)
{
    charge(bit == ANY ? 0x01460A : 0x014614 + 10 * (MIDDLE - bit), 40);
    return rd32(a + E_LADDERS) >> bit & 1;
}

/* From here to enemy_fall: the original's routines for each way of the stick, laid out
   alike, so blk is where one starts. The stick is never straight up or down, so its
   routines for those are left out. */

/* Along, unless there's a wall. back: it turns round there. */
static void walk_or_stop(uint32_t blk, uint32_t a, bool left, bool back)
{
    charge(blk, 26);
    if (!(rd16(a + E_SIDES) & (left ? 4 : 2))) {
        charge(blk + 0x08, -2 + 18);
        walk(a, left);
        charge(blk + 0x0C, 16);
    } else if (!back)
        halt(blk + 0x0E, a);
    else {
        charge(blk + 0x0E, 22);
        if (!rd16(a + E_ON_BOBBER)) {
            charge(blk + 0x14, -2 + (left ? 34 : 36));
            uint16_t flags = rd16(a + E_NEXT_FLAGS);
            wr16(a + E_NEXT_FLAGS, left ? flags | FACING : flags & ~FACING);
        }
        halt(blk + 0x20, a);
    }
}

static void walk_on(uint32_t blk, uint32_t a, uint32_t s, bool left)
{
    charge(blk, 18);
    next_walk(a, s, left);
    charge(blk + 4, 18);
    walk(a, left);
    charge(blk + 8, 16);
}

/* $14100, $143DC: the check for kind $41xx, which would leave it at IDLE, never holds. */
static void stick_none(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 34);
    wr16(a + E_WARPED, 0);
    bool busy = enemy_busy(a, s);
    charge(blk + 0x08, 14);
    if (!busy) {
        charge(blk + 0x0C, -2 + 18);
        next(a, s, IDLE);
        charge(blk + 0x10, 26);
        charge(blk + 0x18, -2 + 18);
        next(a, s, STAND);
    }
    halt(blk + 0x1C, a);
}

/* $14122, $14152, $143FE, $14440 */
static void stick_along(uint32_t blk, uint32_t a, uint32_t s, bool left, bool back)
{
    charge(blk, 34);
    wr16(a + E_WARPED, 0);
    bool busy = enemy_busy(a, s);
    charge(blk + 0x08, 14);
    if (busy) {
        charge(blk + 0x0C, -2 + 18);
        if (!rd16(a + E_ENDED)) {
            charge(blk + 0x12, -2 + 18);
            enemy_still(a);
            charge(blk + 0x16, 16);
            return;
        }
    }
    charge(blk + 0x18, 18);
    next_walk(a, s, left);
    walk_or_stop(blk + 0x1C, a, left, back);
}

/* $141AA, $141CA: down, if there's a ladder at its feet. */
static bool stick_down(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 34);
    wr16(a + E_WARPED, 0);
    bool on = on_ladder(a, FOOT);
    charge(blk + 0x08, 16);
    if (on) {
        charge(blk + 0x0C, -2 + 18);
        next_climb(a, s, false);
        climb(blk + 0x10, a, false);
    }
    return on;
}

/* $14242, $14298: up, if there's one at its head. */
static bool stick_up(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 18);
    bool on = on_ladder(a, HEAD);
    charge(blk + 0x04, 16);
    if (on) {
        charge(blk + 0x08, -2 + 34);
        wr16(a + E_WARPED, 0);
        next_climb(a, s, true);
        climb(blk + 0x10, a, true);
    }
    return on;
}

/* Through a warp door, if it's at one and hasn't just come out of it. The original
   looks only at the height it would come to, so doors that are level don't work. */
static bool warp(uint32_t blk, uint32_t a, uint32_t s)
{
    charge(blk, 22);
    if (rd16(a + E_WARPED))
        return false;
    charge(blk + 0x06, -2 + 52);
    uint32_t to = warp_find(rd32(s + X));
    charge(blk + 0x18, 14);
    if ((uint16_t)to == rd16(s + Y))
        return false;
    charge(blk + 0x1C, -2 + 62);
    wr16(a + E_WARPED, 1);
    wr32(s + X, to);
    next(a, s, APPEAR);
    return true;
}

/* $144DA, $14526 */
static void stick_stand_or_door(uint32_t blk, uint32_t a, uint32_t s, bool left)
{
    charge(blk, 18);
    bool busy = enemy_busy(a, s);
    charge(blk + 0x04, 14);
    if (!busy) {
        charge(blk + 0x08, -2 + 18);
        next(a, s, STAND);
        if (warp(blk + 0x0C, a, s)) {
            halt(blk + 0x3C, a);
            return;
        }
    }
    walk_on(blk + 0x42, a, s, left);
}

/* $14012, $142EE: on a ladder; or with one at its middle only, where it hangs. */
static void enemy_ladder(uint32_t a, uint32_t s, uint16_t stick, bool hang)
{
    charge(hang ? 0x0142EE : 0x014012, 64);
    wr16(a + E_WARPED, 0);
    bool left = stick & GO_LEFT;
    if (stick & (GO_UP | GO_DOWN)) {
        bool up = stick & GO_UP;
        uint32_t blk = (hang ? 0x01437A : 0x01409E) + (up ? 10 : 0);
        charge(blk, 18);
        next_climb(a, s, up);
        climb(blk + 4, a, up);
    } else if (!stick) {
        charge(hang ? 0x014340 : 0x014064, 18);
        next(a, s, HANG);
        halt(hang ? 0x014344 : 0x014068, a);
    } else {
        uint32_t blk = (hang ? 0x01434A : 0x01406E) + (left ? 0x18 : 0);
        charge(blk, 18);
        if (hang)
            next_facing(0x01470C, a, s, HANG, left);
        else
            next_climb(a, s, !left);
        walk_or_stop(blk + 4, a, left, false);
    }
}

/* $140B2: on the ground, at a ladder. */
static void enemy_foot(uint32_t a, uint32_t s, uint16_t stick)
{
    bool left = stick & GO_LEFT;
    charge(0x0140B2, 48);
    if (stick & GO_UP) {
        uint32_t blk = left ? 0x014298 : 0x014242;
        if (stick_up(blk, a, s))
            return;
        if (warp(blk + 0x16, a, s))
            halt(blk + 0x46, a);
        else
            walk_on(blk + 0x4C, a, s, left);
    } else if (stick & GO_DOWN) {
        uint32_t blk = left ? 0x0141CA : 0x0141AA;
        if (!stick_down(blk, a, s))
            walk_on(blk + 0x16, a, s, left);
    } else if (stick)
        stick_along(left ? 0x014152 : 0x014122, a, s, left, false);
    else
        stick_none(0x014100, a, s);
}

/* $1438E: on the ground. */
static void enemy_ground(uint32_t a, uint32_t s, uint16_t stick)
{
    bool left = stick & GO_LEFT;
    charge(0x01438E, 48);
    if (stick & GO_UP)
        stick_stand_or_door(left ? 0x014526 : 0x0144DA, a, s, left);
    else if (stick)
        stick_along(left ? 0x014440 : 0x0143FE, a, s, left, true);
    else
        stick_none(0x0143DC, a, s);
}

/* $14572: in the air. */
static void enemy_fall(uint32_t a, uint32_t s, uint16_t stick)
{
    charge(0x014572, 64);
    wr16(a + E_WARPED, 0);
    uint32_t blk = stick & GO_LEFT ? 0x0145E0 : stick & GO_RIGHT ? 0x0145D2 : 0x0145C4;
    charge(blk, 18);
    if (stick)
        next_facing(0x014742, a, s, FALL, stick & GO_LEFT);
    else
        next(a, s, FALL);
    charge(blk + 0x04, 18);
    enemy_still(a);
    charge(blk + 0x08, 18);
    /* $149CA. The original halves only the low word: it counts on D1's high one, as
       its callers have it, being 0. */
    charge(0x0149CA, 70);
    uint32_t dy = rd32(a + E_CLIMB);
    wr32(a + E_DY, dy + ((dy & 0xFFFF) >> 1));
    charge(blk + 0x0C, 16);
}

/* $13FA0: the stick's two buttons. A busy one waits until its animation has ended. */
static bool enemy_shoot(uint32_t a, uint32_t s, uint16_t stick)
{
    uint16_t doing = 0;
    for (uint32_t i = 0; i < 2 && !doing; i++) {
        uint32_t blk = 0x013FA0 + 0x1E * i;
        charge(blk, 34);
        if (!(stick & FIRE << i))
            continue;
        bool busy = rd16(a + E_BUSY);
        charge(blk + 0x0C, -2 + 22);
        if (busy)
            charge(blk + 0x12, -2 + 22);
        if (busy && !rd16(a + E_ENDED))
            continue;
        charge(blk + 0x18, (busy ? -2 : 0) + 18);
        doing = (uint16_t)(SHOOT + i);
        next(a, s, doing);
        charge(blk + 0x1C, 10);
    }
    if (doing) {
        uint16_t kind = rd16(a + E_KIND);
        charge(0x013FE0, 18);
        enemy_still(a);
        charge(0x013FE4, 34);
        if (kind != 0x206)
            charge(0x013FF0, -2 + 26);
        if (kind != 0x206 && kind != 0x207)
            charge(0x013FF8, -2 + 10);
        else { /* these are the shot themselves */
            uint32_t dx = rd32(a + E_SPEED) << 1;
            charge(0x013FFA, 18);
            charge(0x0149E8, 82);
            wr32(a + E_DX, dx);
            wr32(a + E_DY, 0);
            charge(0x013FFE, 26);
            if (!(rd16(a + FLAGS) & FACING)) {
                charge(0x014008, 2 + 18);
                charge(0x0149FC, 88);
                wr32(a + E_DX, 0u - dx);
            }
        }
    } else
        charge(0x013FDC, 14);
    charge(0x01400C, 28);
    wr16(a + E_WAS_STICK, stick);
    return doing;
}

/* What $13BFA does with one that E_HARMS says is over: it goes, and leaves something
   if E_HARMS isn't negative. */
static void enemy_die(uint32_t a, uint32_t s)
{
    charge(0x013C40, 26);
    if (rd16(a + E_NEXT) == DIE) {
        charge(0x013C48, -2 + 22);
        if (rd16(a + E_ENDED)) {
            charge(0x013C6C, 58);
            int16_t harms = (int16_t)rd16(a + E_HARMS);
            wr16(a + E_IN, 0);
            wr16(a + E_HARMS, 0);
            if (harms >= 0) {
                charge(0x013C7C, -2 + 120);
                wr16(DROP_X, rd16(a + X));
                wr16(DROP_Y, rd16(a + Y));
                uint16_t by = rd16(a + E_BLOWS) >> 8 & 15, kind = rd16(a + E_KIND) & 0xFF00;
                if (kind) {
                    charge(0x013CA0, -2 + 8);
                    kind = 0x100;
                }
                charge(0x013CA4, 26);
                by |= kind;
                uint16_t drop = rd16(a + E_DROP);
                if (drop) {
                    charge(0x013CAC, -2 + 34);
                    by = (uint16_t)((by & 0xFF) | drop << 8);
                }
                charge(0x013CB4, 26);
                if (rd16(FLOWERS_DONE)) {
                    charge(0x013CBC, -2 + 16);
                    by = 0xFFF;
                }
                charge(0x013CC4, 16);
                wr16(DROP_BY, by);
            }
            charge(0x013CCA, 10);
            return;
        }
        charge(0x013C4E, -2 + 10);
    } else {
        charge(0x013C50, 20);
        wr16(SOUND_REQUEST, 0x32A);
    }
    charge(0x013C58, 50);
    wr16(s + TYPE, rd16(s + TYPE) & 0xFFF);
    next(a, s, DIE);
    charge(0x013C64, 18);
    enemy_still(a);
    charge(0x013C68, 10);
}

/* Off the rod: down in an arc. */
static void enemy_thrown(uint32_t a, uint32_t s)
{
    charge(0x013CCE, 18);
    next(a, s, PUSHED);
    bool left = (int16_t)rd16(a + E_THROWN) < 0;
    charge(0x013CD2, 22);
    charge(left ? 0x013CE0 : 0x013CDA, (left ? 0 : 2) + 18);
    enemy_still(a);
    if (!left)
        charge(0x013CDE, 10);
    charge(0x013CE4, 90);
    uint32_t dy = sine(0x013D00, rd16(a + E_ANGLE)) << 1;
    charge(0x013D10, 164);
    add32(a + E_DY, dy);
    wr16(a + E_ANGLE, (rd16(a + E_ANGLE) + 4) & 0xFF);
    if (rd16(a + E_ANGLE) == 0x40) {
        charge(0x013D34, -2 + 32);
        wr16(a + E_THROWN, 0);
        wr16(a + E_ANGLE, 0);
    }
    charge(0x013D3C, 10);
}

/* The rod has come down with it: a blow, and with the third it's over. */
static void enemy_blow(uint32_t a, uint32_t who)
{
    charge(0x013DB0, 2 + 26);
    if (rd16(a + E_BLOWS) & 0x8000)
        return;
    charge(0x013DBA, 2 + 38);
    uint32_t p = (rd16(a + E_CAUGHT) & 0xF0) != 0x20, blk = p ? 0x013E66 : 0x013DE4;
    charge(p ? 0x013E4C : 0x013DCA, (p ? 0 : 2) + 86);
    wr16(SOUND_REQUEST, (uint16_t)(0x336 + p));
    if (rd16(GAME_ACTIVE)) {
        charge(blk, 2 + 76);
        score_add(blk + 4, P1_SCORE + 4 * p, 0x200);
    }
    charge(blk + 0x60, p ? 36 : 46);
    charge(0x013ECA, 90);
    wr16(a + E_BLOWS, (uint16_t)((rd16(a + E_BLOWS) | 0x8000 | 0x100 << p) + 1));
    if ((rd16(a + E_BLOWS) & 15) >= 3) {
        charge(0x013EE6, -2 + 32);
        wr16(a + E_HARMS, 0);
        wr16(who + P_BUSY, 0xFFFF);
        charge(0x013EF0, 20);
        wr16(a + E_BLOWS, rd16(a + E_BLOWS) & 0xFFF);
    }
}

/* On a player's rod: it goes where the rod's last sprite does, and comes off it at the
   sides of the screen. False if there's nothing in it for this tick. */
static bool enemy_held(uint32_t a, uint32_t s)
{
    uint32_t p = rd16(a + E_CAUGHT) != 0x8021, who = player(p);
    uint32_t rod = ROD_SPRITES + 0x30 + 0x40 * p;
    charge(0x013D40, 42);
    if (p)
        charge(0x013D52, -2 + 24);
    charge(0x013D5E, 26);
    uint16_t doing = rd16(who + P_DOING), frame = rd16(who + P_FRAME);
    bool down = false;
    if (doing != 7) {
        charge(0x013D68, 2 + 26);
        if (doing != 8)
            charge(0x013D70, -2 + 26);
        if (doing != 8 && doing != 9) { /* it has been let go */
            charge(0x013D78, -2 + 26);
            if (rd16(a + E_DOING) != CAUGHT)
                return false;
            charge(0x013D82, 2 + 18);
            next(a, s, PUSHED);
            charge(0x013D86, 18);
            enemy_still(a);
            charge(0x013D8A, 34);
            wr32(a + E_CAUGHT, 0);
            return true;
        }
        charge(0x013D92, 26);
        if (frame != 4)
            charge(0x013D9C, 2 + 26);
        if (frame != 4 && frame != 5)
            charge(0x013DA6, 2 + 26);
        down = frame >= 4 && frame <= 6;
        if (frame == 6)
            enemy_blow(a, who);
        else if (down) {
            charge(0x013EF0, 20);
            wr16(a + E_BLOWS, rd16(a + E_BLOWS) & 0xFFF);
        }
    }
    charge(down ? 0x013EF6 : 0x013EFC, 18);
    next(a, s, down ? BEATEN : CAUGHT);
    if (down)
        charge(0x013EFA, 10);
    charge(0x013F00, 18);
    enemy_still(a);
    charge(0x013F04, 22);
    if (!rd16(rod + TILE))
        return false;
    charge(0x013F0C, 2 + 30);
    int16_t x = (int16_t)rd16(rod + X);
    bool off = x > 0xFF;
    if (off) {
        charge(0x013F16, -2 + 50);
        x = 0xF0;
        wr16(a + E_THROWN, 1);
    } else {
        charge(0x013F28, 18);
        off = x < 0;
        if (off) {
            charge(0x013F2E, -2 + 40);
            x = 0x0F;
            wr16(a + E_THROWN, 0xFFFF);
        }
    }
    if (off) {
        wr16(a + E_ANGLE, 0xC0);
        charge(0x013F3E, 16);
        wr16(who + P_BUSY, 0xFFFF);
    }
    charge(0x013F44, 34);
    wr16(s + X, (uint16_t)x);
    if (!rd16(a + E_THROWN)) {
        charge(0x013F50, 2 + 30);
        wr16(s + Y, rd16(rod + Y));
    }
    return true;
}

/* $13BFA: true if something has it that comes before what it wants itself. */
static bool enemy_react(uint32_t a, uint32_t s)
{
    bool has = true;
    charge(0x013BFA, 26);
    if (rd16(a + E_DOING) == APPEAR) {
        charge(0x013C02, -2 + 22);
        if (!rd16(a + E_ENDED)) {
            charge(0x013C08, -2 + 18);
            next(a, s, APPEAR);
            charge(0x013C0C, 18);
            enemy_still(a);
            charge(0x013C10, 10);
            goto done;
        }
    }
    charge(0x013C14, 22);
    int16_t harms = (int16_t)rd16(a + E_HARMS);
    if (harms)
        charge(0x013C1A, -2 + 10);
    if (harms <= 0) {
        enemy_die(a, s);
        goto done;
    }
    charge(0x013C1C, -2 + 22);
    if (rd16(a + E_CAUGHT)) {
        has = enemy_held(a, s);
        goto done;
    }
    charge(0x013C24, 2 + 22);
    if (rd16(a + E_NEAR)) { /* the start of a rod pushes it along */
        uint32_t p = rd16(a + E_NEAR) != 0x8021;
        charge(0x013F5A, 30);
        if (p)
            charge(0x013F66, -2 + 12);
        charge(0x013F6C, 18);
        next(a, s, PUSHED);
        charge(0x013F70, 32);
        bool right = rd16(ROD_SPRITES + 0x20 + 0x40 * p + FLAGS) & FACING;
        charge(right ? 0x013F80 : 0x013F7A, (right ? 0 : -2) + 26);
        add16(s + X, right ? 3 : (uint16_t)-3);
        goto done;
    }
    charge(0x013C2C, 2 + 22);
    if (rd16(a + E_HURTS)) {
        charge(0x013F86, 22);
        if (!rd16(a + E_ENDED)) {
            charge(0x013F8C, -2 + 18);
            next(a, s, HURT);
            charge(0x013F90, 18);
            enemy_still(a);
        }
        charge(0x013F94, 10);
        goto done;
    }
    charge(0x013C34, 2 + 22);
    has = rd16(a + E_THROWN);
    if (has)
        enemy_thrown(a, s);
    else
        charge(0x013C3C, 2 + 10);
done:
    charge(has ? 0x013F9A : 0x013F96, has ? 8 : 14);
    charge(0x013F9E, 16);
    return has;
}

/* $13B70: it moves, inside the screen, and turns at its sides. */
static void enemy_go(uint32_t a, uint32_t s)
{
    charge(0x013B70, 98);
    add32(a + E_X_PART, rd32(a + E_DX));
    uint16_t x = (rd16(a + E_X_PART) + rd16(s + X)) & 0xFF;
    if (!rd32(a + E_CAUGHT)) {
        charge(0x013B8A, -2 + 18);
        if (x >= 0xF0) {
            charge(0x013B90, -2 + 44);
            wr16(a + E_NEXT_FLAGS, rd16(a + E_NEXT_FLAGS) & ~FACING);
            x = 0xF0;
        }
        charge(0x013BA0, 18);
        if (x <= 0x0F) {
            charge(0x013BA6, -2 + 42);
            wr16(a + E_NEXT_FLAGS, rd16(a + E_NEXT_FLAGS) | FACING);
            x = 0x0F;
        }
    }
    charge(0x013BB6, 118);
    wr16(s + X, x);
    wr16(a + E_X_PART, 0);
    add32(a + E_Y_PART, rd32(a + E_DY));
    uint16_t y = (rd16(a + E_Y_PART) + rd16(s + Y)) & 0xFF;
    if (y < 0x30)
        charge(0x013BD8, -2 + 4);
    charge(0x013BDA, 18);
    if (y > 0xD0) {
        charge(0x013BE0, -2 + 8);
        y = 0xD0;
    }
    charge(0x013BE4, 84);
    wr16(s + Y, y);
    wr16(a + E_Y_PART, 0);
    wr16(a + E_DOING, rd16(a + E_NEXT));
    wr16(s + FLAGS, rd16(a + E_NEXT_FLAGS));
}

/* What's around it: 1 ground, 2 a wall to the right, 4 to the left. What it's on
   counts as ground, and the stick doesn't on a riser. */
static uint16_t enemy_sides(uint32_t a, uint32_t s, uint16_t *stick)
{
    charge(0x013A00, 26);
    uint16_t sides = (uint16_t)ground_find(s, true);
    charge(0x013A08, 34);
    uint32_t rec = rd32(a + E_RECORD);
    if (rec != LATE_1)
        charge(0x013A12, -2 + 34);
    if (rec == LATE_1 || rec == LATE_2) { /* these go through walls */
        charge(0x013A1E, 8);
        sides &= 1;
    } else
        charge(0x013A1C, -2 + 10);
    charge(0x013A22, 22);
    if (rd16(a + E_ON_RISER)) {
        charge(0x013A36, 22);
        *stick = 0;
        return 1;
    }
    charge(0x013A28, -2 + 22);
    if (rd16(a + E_ON_DRIFTER)) {
        charge(0x013A40, 10);
        return sides;
    }
    charge(0x013A2E, -2 + 22);
    if (rd16(a + E_ON_BOBBER)) {
        charge(0x013A44, 18);
        return sides | 6;
    }
    charge(0x013A34, -2 + 10);

    static const uint16_t Along[4] = {FALL, STAND, RIGHT, LEFT};
    uint16_t doing = rd16(a + E_DOING);
    bool snapped = false;
    unsigned i = 0;
    while (i < 4) {
        charge(0x013A4C + 8 * i, (i ? -2 : 0) + 26);
        if (doing == Along[i])
            break;
        i++;
    }
    if (i < 4) {
        charge(0x013A6C, (i == 3 ? -2 : 0) + 20);
        snapped = sides & 1;
    }
    if (snapped) {
        charge(0x013A72, -2 + 30);
        wr16(s + Y, rd16(s + Y) & 0xFFF0);
    } else {
        charge(0x013A7A, 30);
        if (rd16(s + Y) & 15) {
            charge(0x013A84, -2 + 12);
            sides &= (uint16_t)~1;
        }
    }
    if (!kind_in(0x013A88, 0, a, Fliers, 6)) {
        charge(0x013AB8, -2 + 10);
        return sides;
    }
    charge(0x013ABA, 20);
    if (!(sides & 1)) {
        charge(0x013AC0, -2 + 26);
        if ((int16_t)rd16(a + E_ANGLE) >= 0x80)
            return sides;
    }
    charge(0x013AC8, (sides & 1 ? 0 : -2) + 34);
    return (sides | 1) & (uint16_t)~6;
}

/* $13A00 */
static void enemy_move(uint32_t a, uint32_t s, uint16_t stick)
{
    uint16_t sides = enemy_sides(a, s, &stick), way = stick & 15;
    charge(0x013AD4, 30);
    wr16(a + E_SIDES, sides);
    bool done = enemy_react(a, s), ground = sides & 1;
    charge(0x013ADC, 14);
    if (done)
        goto go;
    charge(0x013AE2, 2 + 18);
    bool on = on_ladder(a, ANY);
    charge(0x013AE6, 16);
    if (!on) {
        charge(0x013B50, 26);
        if (!ground) {
            charge(0x013B68, 18);
            enemy_fall(a, s, way);
            goto go;
        }
        charge(0x013B58, -2 + 18);
        done = enemy_shoot(a, s, stick);
        charge(0x013B5C, 14);
        if (!done) {
            charge(0x013B62, 2 + 18);
            enemy_ground(a, s, way);
            charge(0x013B66, 10);
        }
        goto go;
    }
    charge(0x013AEA, -2 + 18);
    on = on_ladder(a, MIDDLE);
    charge(0x013AEE, 16);
    if (on) {
        charge(0x013AF2, -2 + 18);
        enemy_ladder(a, s, way, false);
        charge(0x013AF6, 10);
        goto go;
    }
    charge(0x013AFA, 26);
    uint32_t blk = 0x013B02; /* of the original's three calls of enemy_shoot */
    if (!ground) {
        charge(0x013B14, 18);
        on = on_ladder(a, FOOT);
        charge(0x013B18, 16);
        blk = 0x013B3E;
        if (on) {
            charge(0x013B1C, -2 + 18);
            on = on_ladder(a, HEAD);
            charge(0x013B20, 16);
            if (on) {
                charge(0x013B24, -2 + 18);
                enemy_ladder(a, s, way, false);
                charge(0x013B28, 10);
                goto go;
            }
            blk = 0x013B2C;
        }
    }
    charge(blk, (ground ? -2 : 0) + 18);
    done = enemy_shoot(a, s, stick);
    charge(blk + 4, 14);
    if (!done) {
        charge(blk + 0x0A, 2 + 18);
        if (blk == 0x013B3E)
            enemy_ladder(a, s, way, true);
        else
            enemy_foot(a, s, way);
        charge(blk + 0x0E, 10);
    }
go:
    charge(0x013B6C, 18);
    enemy_go(a, s);
    charge(0x013B6E, 16);
}

/* A throw at fn starts at one frame of the enemy's animation, if it has no shot out, with the first
   free slot of the five: returns which, or SHOT_COUNT if it isn't thrown. busy is where the
   original goes past one that's taken, and extra what the end charges besides, with none free. */
static uint32_t shot_slot(uint32_t fn, uint32_t busy, uint32_t a, uint16_t frame, unsigned *extra)
{
    *extra = 0;
    if (rd32(a + E_SHOT))
        return SHOT_COUNT;
    charge(fn + 0x0C, 2 + 26);
    if (rd16(a + E_FRAME) != frame)
        return SHOT_COUNT;
    charge(fn + 0x16, 2 + 32);
    for (uint32_t i = 0; i < SHOT_COUNT; i++) {
        charge(fn + 0x26, 18);
        if (!rd16(SHOTS + SHOT_SIZE * i))
            return i;
        charge(busy, 42);
    }
    *extra = 4;
    return SHOT_COUNT;
}

/* $14DF8, $14FAC, $154F8, $15AEA and $15CA4, at fn: the enemy throws its shot at one frame of its
   animation, into the first free slot of the five. The sixth kind's and kind $15's go up, the
   others' ahead. The seventh's, with its player turned the way it goes, is thrown to loop. */
static void shot_throw(uint32_t fn, uint32_t a)
{
    bool kind10 = fn == 0x015AEA, kind15 = fn == 0x015CA4;
    bool up = fn == 0x014FAC || kind15, comes_back = fn == 0x0154F8;
    uint32_t busy = fn + (up ? 0x94 : comes_back ? 0xCE : 0xA0);
    unsigned extra;
    charge(fn, comes_back ? 90 : 82);
    uint32_t i = shot_slot(fn, busy, a, kind15 ? 12 : up ? 9 : 8, &extra);
    if (i < SHOT_COUNT) {
        uint32_t shot = SHOTS + SHOT_SIZE * i, b = SHOT_SPRITES + 16 * i;
        uint16_t flags = rd16(a + FLAGS);
        if (comes_back)
            charge(0x015524, 2 + 96);
        else
            charge(fn + 0x2A, -2 + (up ? 356 : 268));
        wr16(shot + S_KIND, rd16(a + E_KIND) >> 8);
        wr32(a + E_SHOT, shot);
        if (comes_back) {
            uint32_t p = rd16(a + E_PLAYER) != 1;
            if (p)
                charge(0x01553E, -2 + 12);
            charge(0x015544, 54);
            if (!((flags ^ rd16(player(p) + FLAGS)) & FACING)) {
                charge(0x015558, -2 + 16);
                wr16(shot + S_KIND, rd16(shot + S_KIND) | 0x8000);
            }
            charge(0x01555C, 210);
        }
        wr16(shot + S_FRAME, 0);
        wr32(shot + S_CLOCK, 0x10000);
        wr16(shot + S_ANGLE, up ? 0xC0 : 0);
        wr16(shot + S_OVER, 0);
        wr16(shot + S_RESULT, 0);
        wr32(shot + S_SPRITE, b);
        wr32(shot + S_X_PART, 0);
        wr32(shot + S_Y_PART, 0);
        int dx = -8;
        if (!up) {
            uint32_t blk = comes_back ? 0x01559A : fn + 0x74;
            if (!(flags & FACING))
                charge(blk, -2 + 8);
            charge(blk + 4, 114);
            dx = flags & FACING ? 8 : -0x18;
            if (kind10)
                dx += flags & FACING ? 4 : -4;
        }
        wr16(b + X, (uint16_t)(rd16(a + X) + dx));
        wr16(b + Y, (uint16_t)(rd16(a + Y) - (kind15 ? 0x14 : up ? 0x1C : kind10 ? 0x10 : 10)));
        wr16(b + FLAGS, flags & 0xF0);
        wr16(b + TYPE, 0x8061);
        wr32(b + BOXES, 0x02082A);
    }
    charge(busy + 0x10, extra + (comes_back ? 84 : 76));
}

/* $15EC4 and $16128: kind $11's shot is a row of three sprites, and kind $14's a column. The
   original gives each slot 48 bytes of sprites, so all but the first's run past the shots' own
   and into the parts'. */
static void row_throw(uint32_t fn, uint32_t a)
{
    bool column = fn == 0x016128;
    uint32_t busy = fn + (column ? 0xE2 : 0xEA);
    unsigned extra;
    charge(fn, 98);
    uint32_t i = shot_slot(fn, busy, a, 8, &extra);
    if (i < SHOT_COUNT) {
        uint32_t shot = SHOTS + SHOT_SIZE * i, b = SHOT_SPRITES + 48 * i;
        uint16_t flags = rd16(a + FLAGS);
        bool right = flags & FACING;
        charge(fn + 0x2C, 2 + (column ? 284 : 304));
        wr16(shot + S_KIND, rd16(a + E_KIND) >> 8);
        wr32(a + E_SHOT, shot);
        wr16(shot + S_FRAME, 0);
        wr32(shot + S_CLOCK, 0x10000);
        wr16(shot + S_ANGLE, column ? 0x40 : 0xC0);
        wr16(shot + S_OVER, 0);
        if (!column)
            wr16(SOUND_REQUEST, 0x33E);
        wr16(shot + S_RESULT, 2);
        wr32(shot + S_SPRITE, b);
        wr32(shot + S_X_PART, 0);
        wr32(shot + S_Y_PART, 0);
        if (!right)
            charge(fn + (column ? 0x7E : 0x86), -2 + 16);
        charge(fn + (column ? 0x86 : 0x8E), 266);
        int x = rd16(a + X), y = rd16(a + Y), dx = 0, dy = 0;
        if (column)
            x += right ? 2 : -0x12, y += 10, dy = 0x10;
        else
            x -= right ? 0 : 0x10, y -= 7, dx = right ? 0x10 : -0x10;
        for (uint32_t s = b; s < b + 48; s += 16, x += dx, y += dy) {
            wr16(s + X, (uint16_t)x);
            wr16(s + Y, (uint16_t)y);
            wr16(s + FLAGS, flags & 0xF0);
            wr16(s + TYPE, 0x8061);
            wr32(s + BOXES, 0x02082A);
        }
    }
    charge(busy + 0x10, extra + 92);
}

/* $16486 and $165D2: kind $16's shot is four sprites round the enemy, which go out from it: above
   it, below it and on either side, or at its corners. The original gives each slot 64 bytes of
   sprites, so only the first's are all the shots' own. */
static void cross_throw(uint32_t fn, uint32_t a)
{
    static const int8_t At[2][4][2] = {{{-8, -0x20}, {0x10, -8}, {-8, 0x10}, {-0x20, -8}},
                                       {{8, -0x18}, {8, 8}, {-0x18, 8}, {-0x18, -0x18}}};
    bool corners = fn == 0x0165D2;
    unsigned extra;
    charge(fn, 82);
    uint32_t i = shot_slot(fn, fn + 0x136, a, 8, &extra);
    if (i < SHOT_COUNT) {
        uint32_t shot = SHOTS + SHOT_SIZE * i, b = SHOT_SPRITES + 64 * i;
        charge(fn + 0x2C, 2 + 800);
        wr16(shot + S_KIND, rd16(a + E_KIND) >> 8);
        wr32(a + E_SHOT, shot);
        wr16(shot + S_FRAME, 0);
        wr32(shot + S_CLOCK, 0x10000);
        wr16(shot + S_ANGLE, 0x40);
        wr16(shot + S_CORNERS, corners);
        wr16(shot + S_RESULT, 3);
        wr32(shot + S_SPRITE, b);
        wr32(shot + S_X_PART, 0);
        wr32(shot + S_Y_PART, 0);
        wr32(shot + S_FROM, rd32(a + X));
        for (uint32_t n = 0; n < 4; n++) {
            uint32_t s = b + 16 * n;
            wr16(s + X, (uint16_t)(rd16(a + X) + At[corners][n][0]));
            wr16(s + Y, (uint16_t)(rd16(a + Y) + At[corners][n][1]));
            wr16(s + FLAGS, rd16(a + FLAGS) & 0xF0);
            wr16(s + TYPE, 0x8061);
            wr32(s + BOXES, 0x02082A);
        }
    }
    charge(fn + 0x146, extra + 76);
}

/* $155DC, $1570C and $1671E, at fn, for the kinds that shoot with a row of parts: this frame's,
   from the enemy on the way it's facing. tiles has their colours, how many they are, and four
   tiles for each frame, and up is how far above the enemy they are. One without a tile is off the
   screen, and so are those after it. */
static void parts_draw(uint32_t fn, uint32_t tiles, uint16_t up, uint32_t a, uint32_t s)
{
    uint32_t blk = fn + (up ? 0x3E : 0x3A); /* it's only taken off where there is any */
    uint32_t part = rd32(a + E_SHOT);
    charge(fn, 118);
    if (!part) {
        charge(blk + 0x3C, 100);
        return;
    }
    charge(fn + 0x12, 2 + (up ? 136 : 128));
    uint16_t flags = rd16(tiles) | (rd16(s + FLAGS) & 0xC0), n = rd16(tiles + 2);
    uint16_t x = rd16(s + X), y = (uint16_t)(rd16(s + Y) - up);
    bool right = flags & FACING;
    charge(right ? blk + 0x0A : blk, right ? 8 : -2 + 26);
    if (!right)
        x -= 0x10;
    tiles += 4 + (uint32_t)(int16_t)(rd16(a + E_FRAME) << 3);
    for (uint16_t i = 0; i < n; i++, part += 16, tiles += 2) {
        charge(blk + 0x0E, 48);
        x += right ? 0x10 : (uint16_t)-0x10;
        wr16(part + FLAGS, flags);
        wr16(part + TILE, rd16(tiles));
        if (!rd16(tiles)) {
            charge(blk + 0x1C, -2 + 16);
            x = y = 0x180;
        }
        charge(blk + 0x24, 66);
        wr16(part + X, x);
        wr16(part + Y, y);
        wr16(part + TYPE, 0x8061);
    }
    charge(blk + 0x3C, 4 + 100);
}

/* $16852: those parts gone. */
static void parts_hide(uint32_t a)
{
    uint32_t part = rd32(a + E_SHOT);
    charge(0x016852, 50);
    if (part) {
        uint16_t n = rd16(a + E_PARTS);
        charge(0x01685C, -2 + 32);
        do {
            charge(0x016866, 110);
            wr32(part + TYPE, 0); /* and HIT */
            wr16(part + FLAGS, 0);
            wr16(part + X, 0x180);
            wr16(part + Y, 0x180);
            wr16(part + TILE, 0);
            part += 16;
        } while (--n);
    }
    charge(0x016886, (part ? 4 : 0) + 44);
}

/* $158A0 */
static void fly_over(uint32_t a)
{
    charge(0x0158A0, 68);
    wr32(a + E_SHOT, 0);
    wr16(a + E_ENDED, 2);
}

/* $15820: at one frame it turns to its player, to fly at them. The original means it to go
   on to a wall or the screen's edge, but looks for that in the frame's colours, which are
   never above 15: so the flight is over at once. */
static void fly_at_player(uint32_t a, uint32_t s)
{
    charge(0x015820, 58);
    if (!rd32(a + E_SHOT)) {
        charge(0x01582A, -2 + 26);
        if (rd16(a + E_FRAME) != 8) {
            charge(0x01589A, 52);
            return;
        }
        uint32_t p = rd16(a + E_PLAYER) != 1;
        charge(0x015834, 2 + 74);
        if (p)
            charge(0x01584E, -2 + 12);
        charge(0x015854, 34);
        bool right = (int16_t)rd16(player(p) + X) > (int16_t)rd16(a + X);
        charge(right ? 0x015864 : 0x01585E, right ? 10 : -2 + 22);
        uint16_t flags = rd16(s + FLAGS);
        flags = right ? flags | FACING : flags & ~FACING;
        charge(0x015868, 24);
        wr16(a + FLAGS, flags);
        wr16(s + FLAGS, flags);
    }
    uint16_t sides = rd16(a + E_SIDES);
    charge(0x015870, 26);
    if (!(sides & 2)) {
        charge(0x015878, -2 + 26);
        if (!(sides & 4)) {
            charge(0x015880, -2 + 26);
            if ((int16_t)rd16(a + X) < 0xF0)
                charge(0x015888, -2 + 18);
        }
    }
    charge(0x015896, 18);
    fly_over(a);
    charge(0x01589A, 52);
}

/* $14A4C: a frame of the list at frames, if one is due, and fn, the original's routine
   for each of them. */
static void enemy_frame(uint32_t a, uint32_t s, uint32_t frames, uint32_t fn)
{
    charge(0x014A4C, 158);
    uint16_t colours = rd16(frames + 2);
    wr16(a + E_BUSY, rd16(frames));
    add32(a + E_CLOCK, rd32(a + E_PACES));
    if (!rd16(a + E_CLOCK))
        goto done;
    frames += 4;
    uint16_t frame, at;
    for (unsigned extra = 2;; extra = 0) {
        charge(0x014A66, extra + 60);
        at = rd16(a + E_FRAME);
        wr16(a + E_CLOCK, 0);
        frame = rd16(frames + 2u * at);
        if (!frame) { /* it comes round */
            charge(0x014A76, -2 + 50);
            wr16(a + E_FRAME, 0);
            wr16(a + E_ENDED, 0);
            frame = rd16(frames);
            break;
        }
        uint16_t to = rd16(frames + 2u * at + 2);
        charge(0x014A84, 18);
        if (frame == 0xFFFC) { /* on once its shot has turned */
            uint32_t shot = rd32(a + E_SHOT);
            charge(0x014A8A, -2 + 42);
            if ((int16_t)rd16(shot + S_ANGLE) < 0x80) {
                charge(0x014A96, -2 + 32);
                wr16(a + E_FRAME, to);
            } else {
                charge(0x014A9E, 70);
                wr16(shot + S_OVER, 0xFFFF);
                add16(a + E_FRAME, 2);
                wr32(a + E_SHOT, 0);
            }
            continue;
        }
        charge(0x014AB0, 18);
        if (frame == 0xFFFD) {
            charge(0x014AB6, -2 + 32);
            wr16(a + E_FRAME, to);
            continue;
        }
        charge(0x014AD0, 18);
        if (frame == 0xFFFE) {
            charge(0x014AD6, -2 + 32);
            wr16(a + E_FRAME, to);
            continue;
        }
        charge(0x014ADE, 18);
        if (frame == 0xFFFF) { /* it's over */
            charge(0x014AE4, -2 + 42);
            wr16(a + E_FRAME, 0);
            wr16(a + E_ENDED, 1);
            goto done;
        }
        break;
    }
    charge(0x014AF0, 66);
    uint16_t flags = (rd16(s + FLAGS) & 0xFFF0) | colours;
    wr16(s + TILE, frame & 0xFFF);
    if (frame & 0xF000) {
        charge(0x014B0A, -2 + 10);
        flags ^= FACING;
    }
    charge(0x014B0E, 28);
    wr16(s + FLAGS, flags);
    if (fn == 0x0467FA || fn == 0x0158B0 || fn == 0x0158B2) /* a bare rts, as most have */
        charge(fn, 16);
    else if (fn == 0x014DF8 || fn == 0x014FAC || fn == 0x0154F8 || fn == 0x015AEA || fn == 0x015CA4)
        shot_throw(fn, a);
    else if (fn == 0x015EC4 || fn == 0x016128)
        row_throw(fn, a);
    else if (fn == 0x0155DC)
        parts_draw(fn, 0x015658, 0, a, s);
    else if (fn == 0x01570C)
        parts_draw(fn, 0x01578C, 8, a, s);
    else if (fn == 0x01671E)
        parts_draw(fn, 0x01679E, 6, a, s);
    else if (fn == 0x015820)
        fly_at_player(a, s);
    else if (fn == 0x0158A0)
        fly_over(a);
    else if (fn == 0x016852)
        parts_hide(a);
    else /* kind $16's, $16486 and $165D2 */
        cross_throw(fn, a);
    charge(0x014B14, 16);
    add16(a + E_FRAME, 1);
done:
    charge(0x014B18, 92);
}

/* $14A12 */
static void enemy_animate(uint32_t a, uint32_t s, uint32_t animations)
{
    uint16_t doing = rd16(a + E_DOING);
    charge(0x014A12, 66);
    if (doing != rd16(a + E_WAS_DOING)) {
        charge(0x014A20, -2 + 100);
        add32(a + E_CLOCK, 0x10000);
        wr16(a + E_FRAME, 0);
        wr32(a + E_BUSY, 0); /* and E_ENDED */
        wr16(a + E_WAS_DOING, doing);
    }
    charge(0x014A3A, 66);
    enemy_frame(a, s, rd32(animations + 8u * doing), rd32(animations + 8u * doing + 4));
    charge(0x014A46, 52);
}

/* It's what the record says from now on. */
static void enemy_become(uint32_t a, uint32_t rec)
{
    wr32(a + E_RECORD, rec);
    wr16(a + E_KIND, rd16(rec + R_KIND));
    wr16(a + E_SPEED_N, rd16(rec + R_SPEED));
    wr16(a + E_CLIMB_N, rd16(rec + R_CLIMB));
    wr16(a + E_DROP, rd16(rec + R_DROP));
}

/* $1690A */
static void enemy_turn(uint32_t a)
{
    int16_t turn = (int16_t)rd16(ENEMIES_TURN);
    charge(0x01690A, 42);
    if (turn) {
        bool turned = rd32(a + E_RECORD) == TURNED;
        charge(0x016918, 2 + 10);
        charge(turn < 0 ? 0x01695A : 0x01691C, (turn < 0 ? 0 : 2) + 34);
        if (turn < 0 && turned) {
            charge(0x016964, -2 + 136);
            enemy_become(a, rd32(a + E_FIRST_RECORD));
            wr16(a + E_FRAME, 0);
        } else if (turn > 0 && !turned) {
            charge(0x016926, -2 + 162);
            enemy_become(a, TURNED);
            wr16(a + E_FRAME, 0);
            wr16(SOUND_REQUEST, 0x33C);
        }
    }
    charge(0x01698C, 36);
}

/* The kinds' steps start and end alike, and are laid out alike there, so blk is where that
   starts in each. First the next of its tiles, if one is due: tiles has their colours, then
   them. The original's check that there's a shot at all is left out. */
static void shot_tile(uint32_t blk, uint32_t shot, uint32_t s, uint32_t tiles)
{
    charge(blk, 74);
    charge(blk + 0x0A, 2 + 54);
    add32(shot + S_CLOCK, 0x4CCC);
    if (rd16(shot + S_CLOCK)) {
        charge(blk + 0x18, -2 + 96);
        wr16(shot + S_CLOCK, 0);
        wr16(s + FLAGS, rd16(s + FLAGS) | rd16(tiles));
        uint16_t tile = rd16(tiles + 2 + 2u * rd16(shot + S_FRAME));
        if (tile & 0x8000) {
            charge(blk + 0x34, -2 + 34);
            wr16(shot + S_FRAME, 0);
            tile = rd16(tiles + 2);
        }
        charge(blk + 0x3E, 28);
        wr16(s + TILE, tile);
        add16(shot + S_FRAME, 1);
    }
}

/* The shot is over, with its n sprites. */
static void shot_clear(uint32_t blk, uint32_t shot, uint32_t s, uint32_t n)
{
    charge(blk, 8);
    for (uint32_t w = 0; w < SHOT_SIZE; w += 2) {
        charge(blk + 0x04, 22);
        wr16(shot + w, 0);
    }
    charge(blk + 0x0A, 4 + 64 * n);
    for (uint32_t i = 0; i < n; i++, s += 16) {
        wr16(s + FLAGS, 0);
        wr16(s + X, 0x180);
        wr16(s + Y, 0x180);
        wr16(s + TILE, 0);
    }
}

/* It moves, and is over once it has struck something or left the screen. */
static void shot_go(uint32_t blk, uint32_t shot, uint32_t s)
{
    charge(blk, 22);
    if (rd16(shot + S_X_PART)) {
        charge(blk + 0x06, -2 + 32);
        add16(s + X, rd16(shot + S_X_PART));
        wr16(shot + S_X_PART, 0);
    }
    charge(blk + 0x0E, 22);
    if (rd16(shot + S_Y_PART)) {
        charge(blk + 0x14, -2 + 32);
        add16(s + Y, rd16(shot + S_Y_PART));
        wr16(shot + S_Y_PART, 0);
    }
    bool in = rd16(s + TYPE);
    charge(blk + 0x1C, 18);
    for (uint32_t i = 0; i < 2 && in; i++) {
        int16_t at = (int16_t)rd16(s + X + 2 * i);
        charge(blk + 0x20 + 0x10 * i, -2 + 30);
        in = at > -0x10;
        if (in) {
            charge(blk + 0x2A + 0x10 * i, -2 + 18);
            in = at < 0x100;
        }
    }
    if (in)
        charge(blk + 0x40, -2 + 22);
    else
        shot_clear(blk + 0x46, shot, s, 1);
    charge(blk + 0x64, 76);
}

/* What it goes ahead by at that angle, or back: the original's from the sine's corrections
   on, at blk. */
static uint32_t shot_along(uint32_t blk, uint16_t angle, uint32_t s, bool back)
{
    uint32_t d = sine(blk, angle);
    bool right = rd16(s + FLAGS) & FACING;
    charge(blk + 0x10, 90);
    if (right == back) {
        charge(blk + 0x22, -2 + 6);
        d = 0u - d;
    }
    return d;
}

/* $14BC2: the first kind's shot goes up a little and over, then straight down. So does kind $10's,
   $158B4, laid out alike: at is how far on that is. */
static void shot1_step(uint32_t at, uint32_t shot, uint32_t s)
{
    shot_tile(at + 0x014BC2, shot, s, at + 0x014DF0);
    charge(at + 0x014C08, 26);
    int16_t angle = (int16_t)rd16(shot + S_ANGLE);
    if (angle < 0x24) {
        charge(at + 0x014C8A, 98);
        uint32_t d = shot_along(at + 0x014CAA, (uint16_t)angle, s, false);
        charge(at + 0x014CCE, 122);
        add32(shot + S_X_PART, d);
        d = sine(at + 0x014CF2, (uint16_t)angle);
        charge(at + 0x014D02, 124);
        add32(shot + S_Y_PART, 0u - d);
        add16(shot + S_ANGLE, 1);
    } else {
        charge(at + 0x014C12, 2 + 26);
        if (angle < 0x80) {
            charge(at + 0x014D1C, 98);
            uint32_t d = shot_along(at + 0x014D3C, (uint16_t)angle, s, false);
            charge(at + 0x014D60, 118);
            add32(shot + S_X_PART, d);
            charge(at + 0x014D8A, 124);
            add32(shot + S_Y_PART, 0u - cosine((unsigned)angle));
            add16(shot + S_ANGLE, 4);
        } else {
            charge(at + 0x014C1C, 2 + 10);
            charge(at + 0x014DA4, 122);
            wr16(shot + S_ANGLE, 0x80);
            charge(at + 0x014DD0, 18);
            charge(at + 0x014DDE, 98);
            add32(shot + S_Y_PART, cosine(0));
        }
    }
    shot_go(at + 0x014C20, shot, s);
}

/* $14EAE: the sixth kind's goes straight up, as its angle never changes. */
static void shot6_step(uint32_t shot, uint32_t s)
{
    shot_tile(0x014EAE, shot, s, 0x014FA4);
    charge(0x014EF4, 10);
    charge(0x014F62, 98);
    uint32_t d = sine(0x014F82, rd16(shot + S_ANGLE));
    charge(0x014F92, 98);
    add32(shot + S_Y_PART, d);
    shot_go(0x014EF8, shot, s);
}

/* $15056: the seventh kind's goes ahead, waits, and comes back, until its enemy has it. One
   thrown to loop goes ahead and up, then down as it turns, and doesn't wait. */
static void shot7_step(uint32_t shot, uint32_t s)
{
    /* the loop's three parts, up to an angle each: what the height's sine is ahead by, and
       where the original has the part and that sine */
    static const struct {
        int16_t below;
        uint16_t ahead;
        uint32_t blk, height;
    } Loop[3] = {{0x34, 0, 0x015274, 0x0152E0},
                 {0x40, 0x80, 0x01530A, 0x01537A},
                 {0x58, 0x40, 0x0153A6, 0x015416}};
    shot_tile(0x015056, shot, s, 0x0154EC);
    charge(0x01509C, 18);
    int16_t angle = (int16_t)rd16(shot + S_ANGLE);
    uint16_t over = rd16(shot + S_OVER);
    bool loops = rd16(shot + S_KIND) & 0x8000, done;
    uint32_t d;
    if (loops) {
        unsigned i = 0;
        while (i < 3) {
            charge(0x0150C6 + 10 * i, (i ? 2 : 0) + 26);
            if (angle < Loop[i].below)
                break;
            i++;
        }
        if (i < 3) {
            uint32_t blk = Loop[i].blk, height = Loop[i].height;
            charge(blk, 98);
            d = shot_along(blk + 0x20, (uint16_t)angle, s, i == 2);
            charge(blk + 0x44, i ? 154 : 146);
            add32(shot + S_X_PART, d << 1);
            d = sine(height, (uint16_t)(angle + Loop[i].ahead));
            charge(height + 0x10, i == 1 ? 134 : 124);
            add32(shot + S_Y_PART, 0u - (i == 1 ? d << 1 : d));
            add16(shot + S_ANGLE, 1);
            goto go;
        }
        charge(0x0150E4, 2 + 22);
        done = over & 0x8000;
    } else {
        charge(0x0150A0, -2 + 26);
        if (angle < 0x40) {
            charge(0x015164, 98);
            d = shot_along(0x015184, (uint16_t)angle, s, false);
            charge(0x0151A8, 90);
            add32(shot + S_X_PART, d + (uint32_t)((int32_t)d >> 2));
            add16(shot + S_ANGLE, 1);
            goto go;
        }
        charge(0x0150AA, 2 + 26);
        if (over < 0x1E) {
            charge(0x0151BC, 30);
            add16(shot + S_OVER, 1);
            goto go;
        }
        charge(0x0150B4, 2 + 10);
        done = (over - 0x1E) & 0x8000;
    }
    if (done) {
        shot_clear(0x015140, shot, s, 1);
        charge(0x01515E, 76);
        return;
    }
    charge(loops ? 0x0150EC : 0x0150B8, 2 + 26);
    if (angle < 0x80) {
        uint32_t blk = loops ? 0x015440 : 0x0151C6;
        charge(blk, 98);
        d = shot_along(blk + 0x20, (uint16_t)angle, s, true);
        charge(blk + 0x44, loops ? 78 : 90);
        d += loops ? d : (uint32_t)((int32_t)d >> 2);
        add16(shot + S_ANGLE, 1);
    } else {
        uint32_t blk = loops ? 0x015496 : 0x01521E;
        charge(loops ? 0x0150F6 : 0x0150C2, 2 + 10);
        charge(blk, 122);
        wr16(shot + S_ANGLE, 0x80);
        d = shot_along(blk + 0x2A, 0x40, s, true);
        charge(blk + 0x4E, 34);
    }
    add32(shot + S_X_PART, d);
go:
    shot_go(0x0150FA, shot, s);
}

/* Half as much again. */
static uint32_t half_more(uint32_t d) { return d + (uint32_t)((int32_t)d >> 1); }

/* $15BA0: kind $15's goes straight up too, faster. */
static void shot15_step(uint32_t shot, uint32_t s)
{
    shot_tile(0x015BA0, shot, s, 0x015C9C);
    charge(0x015BE6, 10);
    charge(0x015C54, 98);
    uint32_t d = sine(0x015C74, rd16(shot + S_ANGLE));
    charge(0x015C84, 120);
    add32(shot + S_Y_PART, half_more(d));
    shot_go(0x015BEA, shot, s);
}

/* $15D4E and $15FC4: kind $11's, a row of three, goes ahead as fast, and kind $14's, a column,
   straight down. Either stays at its last frame, and is over once the first of the three has left
   the screen, whatever it has struck. The original's check that there's a shot at all is left out,
   and so is what it would do if a row ever went up or down, or a column sideways. */
static void row_step(bool column, uint32_t shot, uint32_t s)
{
    uint32_t at = column ? 0x276 : 0, colours = column ? 0x01610C : 0x015EA0; /* laid out alike */
    uint32_t part = shot + (column ? S_Y_PART : S_X_PART), axis = column ? Y : X;
    charge(at + 0x015D4E, 90);
    charge(at + 0x015D58, 2 + 54);
    add32(shot + S_CLOCK, 0x4CCC);
    if (rd16(shot + S_CLOCK)) {
        uint32_t tiles = colours + 2 + (uint32_t)(int16_t)(rd16(shot + S_FRAME) << 3);
        charge(at + 0x015D66, -2 + 132);
        wr16(shot + S_CLOCK, 0);
        if (rd16(tiles) & 0x8000) {
            charge(at + 0x015D8A, -2 + 54);
            add16(shot + S_FRAME, 0xFFFF);
            tiles = colours + 2 + (uint32_t)(int16_t)(rd16(shot + S_FRAME) << 3);
        }
        charge(at + 0x015D98, 72);
        for (uint32_t i = 0; i < 3; i++) {
            wr16(s + 16 * i + FLAGS, rd16(s + 16 * i + FLAGS) | rd16(colours));
            wr16(s + 16 * i + TILE, rd16(tiles + 2 * i));
        }
        add16(shot + S_FRAME, 1);
    }
    charge(at + 0x015DAC, 10);

    charge(at + 0x015E4E, 98);
    uint32_t d = half_more(sine(at + 0x015E6E, rd16(shot + S_ANGLE)));
    charge(at + 0x015E7E, column ? 120 : 112);
    if (!column) {
        if (rd16(s + FLAGS) & FACING) {
            charge(0x015E96, -2 + 6);
            d = 0u - d;
        }
        charge(0x015E98, 34);
    }
    add32(part, d);

    charge(at + 0x015DB0, 22);
    if (column)
        charge(0x01603C, 22);
    if (rd16(part)) {
        charge(column ? 0x016042 : 0x015DB6, -2 + 64);
        for (uint32_t i = 0; i < 3; i++)
            add16(s + 16 * i + axis, rd16(part));
        wr16(part, 0);
    }
    if (!column)
        charge(0x015DC6, 22);
    bool in = true;
    for (uint32_t i = 0; i < 2 && in; i++) {
        int16_t place = (int16_t)rd16(s + X + 2 * i);
        charge(at + 0x015DDC + 0x10 * i, (i ? -2 : 0) + 30);
        in = place > -0x10;
        if (in) {
            charge(at + 0x015DE6 + 0x10 * i, -2 + 18);
            in = place < 0x100;
        }
    }
    if (in)
        charge(at + 0x015DFC, -2 + 22);
    else
        shot_clear(at + 0x015E02, shot, s, 3);
    charge(at + 0x015E48, 92);
}

/* Whether kind $16's shot is over: one of the four has struck something, or the first is that far
   from where they started. *extra is what comes with the last of those. */
static bool cross_over(uint32_t shot, uint32_t s, bool corners, unsigned *extra)
{
    for (uint32_t i = 0; i < 4; i++) {
        charge(i ? 0x016304 + 8 * i : 0x016306, i ? -2 + 26 : 2 + 22);
        if (!(rd16(s + 16 * i + TYPE) & 0x8000))
            return true;
    }
    int16_t off[2], reach = corners ? 0x49 : 0x5C;
    for (uint32_t axis = 0; axis < 2; axis++) {
        charge(0x016324 + 0x0C * axis, (axis ? 0 : -2) + 34);
        off[axis] = (int16_t)(rd16(s + X + 2 * axis) - rd16(shot + S_FROM + 2 * axis));
        if (off[axis] < 0) {
            charge(0x01632E + 0x0C * axis, -2 + 4);
            off[axis] = (int16_t)-off[axis];
        }
    }
    charge(0x01633C, 30);
    if (corners)
        charge(0x016346, -2 + 8);
    charge(0x01634A, 14);
    if (off[0] >= reach)
        return true;
    charge(0x016350, 2 + 14);
    *extra = 2;
    return off[1] >= reach;
}

/* $16220: kind $16's four go out, each its own way, till the shot is over. Then they stay for
   the last of its frames. The original's check that there's a shot at all is left out. */
static void shot16_step(uint32_t shot, uint32_t s)
{
    static const int8_t Way[2][4][2] = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}},
                                        {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}}};
    bool corners = rd16(shot + S_CORNERS), ends = rd16(shot + S_ENDS);
    charge(0x016220, 90);
    charge(0x01622A, 2 + 54);
    add32(shot + S_CLOCK, 0x4CCC);
    if (rd16(shot + S_CLOCK)) {
        uint32_t tiles = ends ? 0x01647A : 0x01646E;
        uint16_t tile = rd16(tiles + 2 + 2u * rd16(shot + S_FRAME));
        charge(0x01623A, 2 + 50);
        if (ends)
            charge(0x01624A, -2 + 12);
        charge(0x016250, 116);
        wr16(shot + S_CLOCK, 0);
        if (tile & 0x8000) {
            charge(0x01626E, -2 + 22);
            if (ends) {
                charge(0x016364, 452);
                for (uint32_t i = 0; i < 4; i++, s += 16) {
                    wr32(s + TYPE, 0); /* and HIT */
                    wr32(s + BOXES, 0);
                    wr16(s + FLAGS, 0);
                    wr16(s + X, 0x180);
                    wr16(s + Y, 0x180);
                    wr16(s + TILE, 0);
                }
                for (uint32_t w = 0; w < SHOT_SIZE; w += 2) {
                    charge(0x0163D6, 22);
                    wr16(shot + w, 0);
                }
                charge(0x0163DC, 4 + 92);
                return;
            }
            charge(0x016276, 2 + 34);
            wr16(shot + S_FRAME, 0);
            tile = rd16(tiles + 2);
        }
        charge(0x016280, 64);
        for (uint32_t i = 0; i < 4; i++) {
            wr16(s + 16 * i + FLAGS, rd16(s + 16 * i + FLAGS) | rd16(tiles));
            wr16(s + 16 * i + TILE, tile);
        }
        add16(shot + S_FRAME, 1);
    }
    charge(0x016294, 22);
    if (!ends) {
        charge(0x01629A, -2 + 10);
        charge(0x0163E2, 98);
        uint32_t d = half_more(sine(0x016402, rd16(shot + S_ANGLE)));
        charge(0x016412, 208);
        add32(shot + S_X_PART, d);
        d = half_more(sine(0x016446, rd16(shot + S_ANGLE)));
        charge(0x016456, 120);
        add32(shot + S_Y_PART, d);
    }
    charge(0x01629E, 22);
    for (uint32_t axis = 0; axis < 2; axis++) {
        uint32_t part = shot + S_X_PART + 4 * axis;
        uint32_t blk = (corners ? 0x0162CA : 0x0162A4) + (corners ? 0x1A : 0x12) * axis;
        uint16_t d = rd16(part);
        charge(blk, (corners || axis ? 0 : -2) + 22);
        if (!d)
            continue;
        charge(blk + 0x06, -2 + (corners ? 80 : axis ? 58 : 48));
        for (uint32_t i = 0; i < 4; i++)
            add16(s + 16 * i + X + 2 * axis, (uint16_t)(Way[corners][i][axis] * d));
        wr16(part, 0);
    }
    charge(0x0162FE, 22);
    unsigned extra = 0;
    if (!ends && cross_over(shot, s, corners, &extra)) {
        charge(0x016356, extra + 42);
        wr16(shot + S_ENDS, 1);
        wr16(shot + S_FRAME, 0);
    }
    charge(0x0163DC, 92);
}

/* $14B2E */
static void shots_step(void)
{
    charge(0x014B2E, 68);
    for (uint32_t i = 0; i < SHOT_COUNT; i++) {
        uint32_t shot = SHOTS + SHOT_SIZE * i;
        charge(0x014B3C, 18);
        uint16_t kind = rd16(shot + S_KIND) & 0x7FFF;
        if (rd16(shot + S_KIND)) {
            uint32_t s = rd32(shot + S_SPRITE);
            charge(0x014B40, -2 + 42);
            if (kind <= 0x16) {
                charge(0x014B4E, -2 + 44);
                uint32_t fn = rd32(0x014B66 + 4u * kind);
                if (fn == 0x014BC2 || fn == 0x0158B4)
                    shot1_step(fn - 0x014BC2, shot, s);
                else if (fn == 0x014EAE)
                    shot6_step(shot, s);
                else if (fn == 0x015056)
                    shot7_step(shot, s);
                else if (fn == 0x015D4E || fn == 0x015FC4)
                    row_step(fn == 0x015FC4, shot, s);
                else if (fn == 0x015BA0)
                    shot15_step(shot, s);
                else /* kind $16's, $16220 */
                    shot16_step(shot, s);
            }
        }
        charge(0x014B56, 26);
    }
    charge(0x014B60, 4 + 68);
}

/* $16992: with the flowers still there after a minute, five more enemies come, in
   the first five slots. They go once a player loses a life, or after a while. */
static void late_enemies_step(void)
{
    uint32_t lives[2] = {player(0) + P_LIVES, player(1) + P_LIVES};
    int16_t seconds = (int16_t)rd16(ROUND_SECONDS);
    unsigned extra = 0;
    charge(0x016992, 82);
    if (rd16(FLOWERS_DONE))
        goto done;
    charge(0x0169A0, 2 + 26);
    if (rd16(LATE_ENEMIES)) {
        bool lost = false;
        for (uint32_t p = 0; p < 2 && !lost; p++) {
            charge(0x0169D2 + 0x12 * p, (p ? -2 : 0) + 50);
            lost = (int16_t)rd16(lives[p]) < (int16_t)rd16(LATE_LIVES + 2 * p);
        }
        if (!lost) {
            charge(0x0169F6, -2 + 30);
            if (seconds <= 0x4B)
                goto done;
        }
        charge(0x016A02, (lost ? 0 : 2) + 10);
        charge(0x016AFA, 20);
        for (uint32_t e = 0; e < 5; e++) {
            charge(0x016B04, 42);
            wr16(enemy(e) + E_HARMS, 0xFFFF);
        }
        extra = 4;
        goto done;
    }
    charge(0x0169A8, -2 + 30);
    if (seconds <= 0x3C)
        goto done;
    charge(0x0169B4, 2 + 82);
    wr16(LATE_LIVES, rd16(lives[0]));
    wr16(LATE_LIVES + 2, rd16(lives[1]));
    charge(0x016A06, 38);
    wr16(LATE_ENEMIES, 1);
    shots_clear();
    charge(0x016A12, 36);
    uint16_t dx = 0;
    for (uint32_t e = 0; e < 5; e++) {
        uint32_t a = enemy(e), s = ENEMY_SPRITES + 16 * e, rec = LATE_1;
        charge(0x016A24, 42);
        if (rd16(EPISODE) != 1) {
            charge(0x016A34, -2 + 12);
            rec = LATE_2;
        }
        charge(0x016A3A, 146);
        enemy_become(a, rec);
        wr16(SOUND_REQUEST, 0x33C);
        if (!rd16(a + E_IN)) {
            charge(0x016A68, -2 + 240);
            wr32(a + E_SPRITE, s);
            wr32(a + E_FIRST_RECORD, rec + R_FLAGS); /* not rec, so it can't turn back */
            for (uint32_t w = 0; w < 6; w += 2) {
                wr16(s + FLAGS + w, rd16(rec + R_FLAGS + w));
                wr16(a + FLAGS + w, rd16(rec + R_FLAGS + w));
            }
            add16(s + X, dx);
            wr16(s + TILE, 0x2D7);
            wr16(a + TILE, 0x2D7);
            add16(ENEMY_COUNT, 1);
            dx += 0x40;
        }
        charge(0x016AB0, 94);
        wr16(s + TYPE, 0x8061);
        wr16(a + E_HARMS, 1);
        wr16(a + E_IN, 1);
        wr16(a + E_DOING, APPEAR);
        uint16_t after = rd16(PLAYERS_ON);
        if (after == 3) {
            charge(0x016AD2, -2 + 28);
            after = game_random(2) + 1;
            charge(0x016ADC, 4);
        }
        charge(0x016ADE, 54);
        wr16(a + E_PLAYER, after);
    }
    charge(0x016AF2, 4 + 26);
    wr16(ENEMIES_LEFT, 5);
done:
    charge(0x016B14, extra + 76);
}

/* $12FDC */
void enemies_step(void)
{
    uint32_t a = ENEMIES, s = ENEMY_SPRITES;
    uint16_t n = rd16(ENEMIES_LEFT);
    charge(0x012FDC, 164);
    do {
        uint32_t rec = rd32(a + E_RECORD);
        charge(0x012FF4, 42);
        if (rec) {
            uint32_t animations = rd32(rec + R_ANIMATIONS);
            charge(0x012FFE, -2 + 54);
            if (rd16(a + E_IN)) {
                charge(0x01300C, -2 + 18);
                enemy_plan(a, s);
                charge(0x013010, 38);
                enemy_move(a, s, rd16(a + E_STICK) & 0xFF);
                charge(0x01301C, 18);
                enemy_animate(a, s, animations);
                charge(0x013020, 18);
                enemy_turn(a);
                charge(0x013024, 114);
                for (uint32_t w = 0; w < 16; w += 4)
                    wr32(a + w, rd32(s + w));
            } else {
                charge(0x01303A, 42);
                add16(ENEMIES_GONE, 1);
                if (rd16(a + TILE)) {
                    charge(0x013046, -2 + 18);
                    enemy_clear(a, s);
                }
            }
        }
        charge(0x01304A, 62);
        a += 0xA0, s += 16;
    } while (--n);
    charge(0x01305E, 4 + 18);
    shots_step();
    charge(0x013062, 18);
    late_enemies_step();
    charge(0x013066, 140);
}
