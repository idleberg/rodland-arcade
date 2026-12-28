/* What touches what, once a tick, in a round and in the demo. Charges as in
   game.c. */
#include "actors.h"
#include "game.h"

/* How far apart two boxes' centres are along one axis, doubled, against what
   they reach together. The original's words, so it wraps. neg is the
   block that a negative one takes. */
static bool apart(uint32_t a, uint32_t abox, uint32_t b, uint32_t bbox, uint32_t axis, uint32_t neg)
{
    uint16_t aw = rd16(abox + axis), bw = rd16(bbox + axis);
    uint16_t d = (uint16_t)(rd16(a + X + axis) + rd16(abox + 4 + axis) - rd16(b + X + axis) -
                            rd16(bbox + 4 + axis));
    d = (uint16_t)(2 * d + aw - bw);
    if (d & 0x8000) {
        charge(neg, 2 + 4);
        d = (uint16_t)-d;
    }
    return (uint16_t)(aw + bw) < d;
}

/* $1ECE6: sets each one's HIT, 0 if they don't touch. Their boxes are lists of
   width, height, x and y, ended by a width of -1. The original takes a, then b,
   on the stack, and keeps every register. */
void sprites_collide(uint32_t a, uint32_t b)
{
    uint16_t ahit = 0, bhit = 0;
    charge(0x01ECE6, 208);
    if (rd16(a + TYPE) & 0x8000) {
        charge(0x01ED02, 2 + 18);
        if (rd16(b + TYPE) & 0x8000) {
            charge(0x01ED08, 2 + 66);
            charge(0x01ED2C, 8);
            uint16_t abit = 0x8000;
            for (uint32_t abox = rd32(a + BOXES);; abox += 8, abit >>= 1) {
                charge(0x01ED30, 22);
                if (rd16(abox) == 0xFFFF)
                    break;
                charge(0x01ED38, 2 + 24);
                uint16_t bbit = 0x8000;
                for (uint32_t bbox = rd32(b + BOXES);; bbox += 8, bbit >>= 1) {
                    charge(0x01ED40, 22);
                    if (rd16(bbox) == 0xFFFF)
                        break;
                    charge(0x01ED48, 2 + 82);
                    bool miss = apart(a, abox, b, bbox, 0, 0x01ED64);
                    charge(0x01ED66, 30);
                    if (!miss) {
                        charge(0x01ED70, 2 + 90);
                        miss = apart(a, abox, b, bbox, 2, 0x01ED90);
                        charge(0x01ED92, 38);
                    }
                    if (!miss) {
                        charge(0x01EDA0, 2 + 16);
                        ahit = (uint16_t)((ahit & 0xFF00) | mem[b + 1] | abit);
                        bhit = (uint16_t)((bhit & 0xFF00) | mem[a + 1] | bbit);
                    }
                    charge(0x01EDA8, 30);
                }
                charge(0x01EDB0, 50);
            }
            charge(0x01EDBE, 16);
        }
    }
    charge(0x01ED1C, 180);
    wr16(a + HIT, ahit);
    wr16(b + HIT, bhit);
}

#define COLLISION_TURN 0x0F4250u /* 0-5: which of the six groups is next */
#define SPECIAL_TURN 0x0F4252u

/* Both HITs into a record at to, a's first. */
static void keep_hits(uint32_t to, uint32_t a, uint32_t b)
{
    wr16(to, rd16(a + HIT));
    wr16(to + 2, rd16(b + HIT));
}

static bool touch(uint32_t a, uint32_t aboxes, uint32_t b, uint32_t bboxes)
{
    wr32(a + BOXES, aboxes);
    wr32(b + BOXES, bboxes);
    sprites_collide(a, b);
    return rd16(a + HIT);
}

/* All the ladders that a touches, unless it's on a riser. blk is the loop's.
   Returns what the block after it charges more. */
static unsigned ladders(uint32_t blk, uint32_t a, uint32_t boxes, uint32_t hits, uint32_t riser)
{
    charge(blk - 0x14, -2 + 50);
    wr32(a + hits, 0);
    if (rd32(a + riser))
        return 0;
    charge(blk - 0xA, -2 + 20);
    for (uint32_t b = LADDER_SPRITES; b < LADDER_SPRITES + 8 * 48; b += 48) {
        charge(blk, 22);
        if (rd16(b + TILE)) {
            charge(blk + 6, -2 + 92);
            bool hit = touch(a, boxes, b, 0x020898);
            charge(blk + 0x20, 38);
            if (hit) {
                charge(blk + 0x2C, -2 + 56);
                wr16(a + hits, rd16(a + hits) | rd16(a + HIT));
                wr16(a + hits + 2, rd16(a + hits + 2) | rd16(b + HIT));
            }
        }
        charge(blk + 0x3C, 26);
    }
    return 4;
}

/* $11404, $11474 */
static void player_ladders(uint32_t p)
{
    uint32_t entry = 0x011404 + 0x70 * p, a = player(p);
    unsigned extra = 0;
    charge(entry, 82);
    if (rd16(a + TILE))
        extra = ladders(entry + 0x24, a, 0x02087A, P_LADDERS, P_ON_RISER);
    charge(entry + 0x6A, extra + 68);
}

/* $114E4: one enemy a tick. Its table gives a count too, always the one. */
static void enemy_ladders(uint16_t turn)
{
    unsigned extra = 0;
    charge(0x0114E4, 124);
    uint32_t a = rd32(0x01156E + 8u * turn);
    charge(0x0114FE, 22);
    if (rd16(a + TILE))
        extra = ladders(0x011518, a, 0x020884, E_LADDERS, E_ON_RISER);
    charge(0x01155E, extra + 26);
    charge(0x011568, 4 + 68);
}

/* $1159E's loop, from player p on: the first enemy that touches each. */
static void players_enemies(uint32_t p)
{
    for (; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        charge(0x0115AC, 22);
        if (!rd16(a + P_IMMUNE)) {
            charge(0x0115B4, 2 + 22);
            if (rd16(a + TILE)) {
                charge(0x0115BC, 2 + 20);
                extra = 4;
                for (uint32_t e = 0; e < 10; e++) {
                    uint32_t b = enemy(e);
                    charge(0x0115C6, 46);
                    wr32(b + E_HURTS, 0);
                    if (rd16(b + TILE)) {
                        charge(0x0115D2, 2 + 22);
                        if (rd16(b + E_HARMS)) {
                            charge(0x0115DA, 2 + 92);
                            bool hit = touch(a, 0x020802, b, 0x020820);
                            charge(0x0115F4, 38);
                            if (hit) {
                                charge(0x011600, -2 + 90);
                                keep_hits(a + P_HURT, a, b);
                                keep_hits(b + E_HURTS, b, a);
                                extra = 0;
                                break;
                            }
                        }
                    }
                    charge(0x01161A, 26);
                }
            }
        }
        charge(0x011624, extra + 26);
    }
    charge(0x01162E, 4 + 68);
}

/* $11AAA, $11B2A: the first of n sprites that touches each player, and is gone.
   A player nothing can touch sends the original into $1159E's loop instead: it
   goes on with the enemies, for the other player if it was player 1. */
static void players_sprites(uint32_t entry, uint32_t sprites, uint32_t n)
{
    charge(entry, 68);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        charge(entry + 0x0E, 22);
        if (rd16(a + TILE)) {
            charge(entry + 0x16, 2 + 22);
            if (rd16(a + P_IMMUNE)) {
                charge(0x011624, 26);
                players_enemies(p + 1);
                return;
            }
            charge(entry + 0x1E, 2 + 44);
            wr32(a + BOXES, 0x020802);
            extra = 4;
            for (uint32_t b = sprites; b < sprites + 16 * n; b += 16) {
                charge(entry + 0x30, 22);
                if (rd16(b + TILE)) {
                    charge(entry + 0x38, 2 + 68);
                    bool hit = touch(a, 0x020802, b, 0x02082A);
                    charge(entry + 0x4A, 38);
                    if (hit) {
                        charge(entry + 0x56, -2 + 62);
                        keep_hits(a + P_HURT, a, b);
                        wr16(b + TYPE, 0);
                        extra = 0;
                        break;
                    }
                }
                charge(entry + 0x66, 26);
            }
        }
        charge(entry + 0x70, extra + 26);
    }
    charge(entry + 0x7A, 4 + 68);
}

/* The players or the enemies on the first mover that touches each. */
typedef struct {
    uint32_t entry, miss; /* blocks: the routine's, and from there a miss's */
    bool enemies, hurts;  /* hurts: it touches as an enemy does, and not the immune */
    uint32_t boxes, hits;
    uint32_t mover, size, mover_boxes;
    unsigned hit_cycles; /* 0: none is ever there */
} riders;

static const riders Riders[6] = {
    {0x0116BE, 0x72, false, false, 0x0208B2, P_ON_RISER, RISERS, 0x24, 0x0208C6, 90},
    {0x011754, 0x72, true, false, 0x0208BC, E_ON_RISER, RISERS, 0x24, 0x0208D0, 90},
    {0x0117EA, 0xA6, false, false, 0x0208DA, 0x58, DRIFTERS, 0x32, 0x0208EE, 0},
    {0x0118B4, 0xB2, true, false, 0x0208E4, 0x84, DRIFTERS, 0x32, 0x0208EE, 0},
    {0x01198A, 0x76, false, true, 0x0208F8, 0x5C, BOBBERS, 0x20, 0x02090C, 90},
    {0x011A24, 0x62, true, false, 0x0208E4, 0x88, BOBBERS, 0x20, 0x02090C, 50},
};

/* A riser takes who's on it along. No round has drifters, so the original's code
   for one that's there is left out. */
static void ride(const riders *r)
{
    uint32_t blk = r->entry + (r->hurts ? 8 : 0); /* one block more, for P_IMMUNE */
    charge(r->entry, 88);
    for (uint32_t i = 0; i < (r->enemies ? 10 : 2); i++) {
        uint32_t a = r->enemies ? enemy(i) : player(i);
        unsigned extra = 0;
        charge(r->entry + 0x14, 22);
        bool on = rd16(a + TILE);
        if (on && r->hurts) {
            charge(0x0119A6, 2 + 22);
            on = !rd16(a + P_IMMUNE);
        }
        if (on) {
            charge(blk + 0x1C, 2 + 44);
            wr32(a + BOXES, r->boxes);
            extra = 4;
            for (uint32_t b = r->mover; b < r->mover + 2 * r->size; b += r->size) {
                charge(blk + 0x2E, 22);
                if (r->hit_cycles && rd16(b + TILE)) {
                    charge(blk + 0x36, 2 + 68);
                    bool hit = touch(a, r->boxes, b, r->mover_boxes);
                    charge(blk + 0x48, 38);
                    if (hit) {
                        charge(blk + 0x54, -2 + r->hit_cycles);
                        if (r->mover == RISERS)
                            wr16((r->enemies ? ENEMY_SPRITES : PLAYER_SPRITES) + 16 * i + Y,
                                 (rd16(b + Y) - 0x20) & 0xFF);
                        if (r->hurts)
                            keep_hits(a + P_HURT, a, b);
                        keep_hits(a + r->hits, a, b);
                        extra = 0;
                        break;
                    }
                }
                charge(r->entry + r->miss, 50);
                wr32(a + r->hits, 0);
            }
        }
        charge(r->entry + r->miss + 0x0E, extra + 42);
    }
    charge(r->entry + r->miss + 0x1E, 4 + 76);
}

/* Adds points to a score, both in BCD, in the code that starts at blk, whose first
   block the caller charges. The original's shifts leave the top bit of the score's
   first and of its third pair of digits where the next pair's abcd adds it: so 1 more
   there if that pair is 80 or above. */
void score_add(uint32_t blk, uint32_t score, uint32_t points)
{
    static const struct {
        uint8_t blk, c;
    } Next[4] = {{0x1A, 64}, {0x2A, 72}, {0x3E, 68}, {0x50, 50}};
    uint32_t was = rd32(score), now = 0;
    unsigned carry = 0;
    for (unsigned i = 0; i < 4; i++) {
        unsigned pair = was >> 8 * i & 0xFF, add = (points >> 8 * i & 0xFF) + carry;
        if (i & 1)
            add += was >> (8 * i - 1) & 1;
        unsigned sum = pair + add;
        if ((pair & 15) + (add & 15) > 9)
            sum += 6;
        if (sum > 0x99)
            sum += 0x60;
        carry = sum > 0xFF;
        now |= (uint32_t)(sum & 0xFF) << 8 * i;
        if (carry)
            charge(blk + Next[i].blk - 6, -2 + 16);
        charge(blk + Next[i].blk, Next[i].c);
    }
    wr32(score, now);
}

/* The rod's end has touched b, which is then held, and true returned. With another
   enemy on it already, b isn't: a swing throws the held one off at it, for 200
   points, and anything else does nothing. */
static bool rod_catches(uint32_t p, uint32_t blk, uint32_t a, uint32_t rod, uint32_t b)
{
    uint32_t held = rd32(a + P_HELD);
    charge(blk + 0x9C, 2 + 26);
    if (held)
        charge(blk + 0xA4, 2 + 28);
    if (!held || held == b) {
        charge(blk + 0x186, 170);
        keep_hits(a + P_CAUGHT, rod, b);
        wr32(a + P_HELD, b);
        keep_hits(b + E_CAUGHT, b, rod);
        /* its sprite goes with player 1's rod, and itself with player 2's */
        uint32_t to = p ? b : rd32(b + E_SPRITE);
        wr16(to + X, rd16(rod + X));
        wr16(to + Y, rd16(rod + Y));
        return true;
    }
    charge(blk + 0xAC, 2 + 26);
    if (rd16(a + P_DOING) != 8) {
        charge(blk + 0xB4, -2 + 26);
        if (rd16(a + P_DOING) != 9) {
            charge(blk + 0xBC, -2 + 10);
            return false;
        }
    }
    charge(blk + 0xC0, 26);
    if (rd16(a + P_FRAME) != 3) {
        charge(blk + 0xC8, -2 + 26);
        if (rd16(a + P_FRAME) != 4) {
            charge(blk + 0xD0, -2 + 10);
            return false;
        }
    }
    charge(blk + 0xD4, 122);
    wr32(held + E_CAUGHT, 0);
    wr16(held + E_THROWN, 1);
    wr16(held + E_ANGLE, 0xC0);
    wr16(b + E_HARMS, 0xFFFF);
    if (rd32(b + E_RECORD) == 0x0467FE) {
        charge(blk + 0xF8, -2 + 16);
        wr16(b + E_HARMS, 0);
    }
    charge(blk + 0xFC, 78);
    wr16(SOUND_REQUEST, (uint16_t)(0x336 + p));
    if (rd16(GAME_ACTIVE)) {
        charge(blk + 0x112, 2 + 76);
        score_add(blk + 0x116, P1_SCORE + 4 * p, 0x200);
    }
    charge(blk + 0x172, 110);
    wr16(a + P_BUSY, 0xFFFF);
    wr32(a + P_CAUGHT, 0);
    wr32(a + P_HELD, 0);
    return false;
}

/* $11BAA, $11DD8: a player's rod against every enemy: its end catches one, and
   if that isn't out yet, the sprite before it only finds the first one near. */
static void player_rod(uint32_t p)
{
    uint32_t blk = 0x011BAA + 0x22E * p, a = player(p);
    uint32_t tail = blk + (p ? 4 : 0); /* past a branch that nothing reaches */
    bool caught = false;
    charge(blk, 106);
    if (!rd16(a + TILE)) {
        charge(tail + 0x228, 92);
        return;
    }
    charge(blk + 0x12, 2 + 38);
    /* dbra's count, so none left is 65,536 */
    uint32_t b = ENEMIES;
    for (uint32_t n = ((rd16(ENEMIES_LEFT) - 1u) & 0xFFFF) + 1; n--; b += 0xA0) {
        charge(blk + 0x22, 22);
        if (rd16(b + TILE)) {
            uint16_t type = (uint16_t)(rd16(a + TYPE) + 0x10);
            charge(blk + 0x2A, 2 + 38);
            if (rd16(b + E_CAUGHT) == type) {
                charge(blk + 0x36, -2 + 24);
                wr32(b + E_CAUGHT, 0);
            }
            charge(blk + 0x3A, 22);
            if (rd16(b + E_NEAR) == type) {
                charge(blk + 0x40, -2 + 24);
                wr32(b + E_NEAR, 0);
            }
            charge(blk + 0x44, 38);
            uint32_t rod = rd32(a + P_ROD);
            if (rd16(rod + TILE)) {
                charge(blk + 0x6C, 116);
                wr16(rod + TYPE, type);
                bool hit = touch(rod, 0x020866, b, 0x020820);
                charge(blk + 0x8E, 38);
                if (!hit)
                    charge(blk + 0x1B8, 4);
                else if (rod_catches(p, blk, a, rod, b))
                    caught = true;
                charge(blk + 0x1BA, 10);
            } else {
                unsigned extra = 0;
                bool near = false;
                charge(blk + 0x4E, -2 + 38);
                if (rd16(rod - 0x20 + TILE)) {
                    charge(blk + 0x5A, -2 + 38);
                    rod -= 0x10;
                    near = rd16(rod + TILE);
                    extra = 2;
                }
                if (!near)
                    charge(blk + 0x68, extra + 10);
                else {
                    charge(tail + 0x1BE, 116);
                    wr16(rod + TYPE, type);
                    bool hit = touch(rod, 0x02085C, b, 0x020820);
                    charge(tail + 0x1E0, 38);
                    if (hit) {
                        charge(tail + 0x1EC, -2 + 90);
                        keep_hits(a + P_NEAR, rod, b);
                        keep_hits(b + E_NEAR, b, rod);
                        charge(tail + 0x208, 10);
                        charge(tail + 0x228, 92);
                        return;
                    }
                    charge(tail + 0x206, 10);
                }
            }
        }
        charge(tail + 0x20A, 26);
    }
    charge(tail + 0x214, 4 + 38);
    if (rd16(rd32(a + P_ROD) + TILE)) {
        charge(tail + 0x21E, -2 + 14);
        if (!caught) {
            charge(tail + 0x222, -2 + 16);
            wr16(a + P_BUSY, 0xFFFF);
        }
    }
    charge(tail + 0x228, 92);
}

/* The first of the n sprites from from that touches each player, by the original's code from blk
   on. */
static void players_first(uint32_t blk, uint32_t from, uint32_t n, uint32_t boxes)
{
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        charge(blk, 22);
        if (!rd16(a + P_IMMUNE)) {
            charge(blk + 0x08, 2 + 22);
            if (rd16(a + TILE)) {
                charge(blk + 0x10, 2 + 20);
                extra = 4;
                for (uint32_t b = from; b < from + n * 16; b += 16) {
                    charge(blk + 0x1A, 22);
                    if (rd16(b + TILE)) {
                        charge(blk + 0x22, 2 + 92);
                        bool hit = touch(a, 0x020802, b, boxes);
                        charge(blk + 0x3C, 38);
                        if (hit) {
                            charge(blk + 0x48, -2 + 50);
                            keep_hits(a + P_HURT, a, b);
                            extra = 0;
                            break;
                        }
                    }
                    charge(blk + 0x56, 26);
                }
            }
        }
        charge(blk + 0x60, extra + 26);
    }
    charge(blk + 0x6A, 4 + 68);
}

/* $11634: the first of a special round's own objects that touches each player. */
static void players_spawns(void)
{
    charge(0x011634, 78);
    if (rd16(SPECIAL_ROUND) == 7) {
        charge(0x0116B8, 68);
        return;
    }
    charge(0x011644, 2 + 20);
    players_first(0x01164E, PART_SPRITES_WERE, 20, 0x020834);
}

/* A sprite of player a's rod, against one of a special round's own objects. */
static bool rod_touches(uint32_t a, uint32_t rod, uint32_t b)
{
    charge(0x01205C, 22);
    if (rd16(rod + TILE)) {
        charge(0x012062, -2 + 116);
        wr16(rod + TYPE, (uint16_t)(rd16(a + TYPE) + 0x10));
        bool hit = touch(rod, 0x02085C, b, 0x020834);
        charge(0x012084, 38);
        if (hit) {
            charge(0x012090, -2 + 50);
            keep_hits(a + P_NEAR, rod, b);
            charge(0x0120AC, 10);
            return true;
        }
    }
    charge(0x01209E, 26);
    return false;
}

/* $1200A: the first of a special round's own objects that each player's rod touches. Five
   tiles are left alone. */
static void special_rod(void)
{
    charge(0x01200A, 84);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        bool hit = false;
        charge(0x012018, 70);
        wr32(a + P_NEAR, 0);
        wr32(a + P_CAUGHT, 0);
        if (rd16(a + TILE)) {
            charge(0x012028, 2 + 20);
            for (uint32_t b = PART_SPRITES_WERE; b < PART_SPRITES_WERE + 20 * 16; b += 16) {
                int16_t tile = (int16_t)rd16(b + TILE);
                charge(0x012032, 22);
                if (tile) {
                    charge(0x01203A, 2 + 26);
                    if (tile >= 0xCDD)
                        charge(0x012042, -2 + 26);
                    if (tile >= 0xCDD && tile <= 0xCE1)
                        charge(0x01204A, -2 + 10);
                    else {
                        uint32_t rod = rd32(a + P_ROD);
                        charge(0x01204E, 40);
                        for (int n = 0; n < 3 && !hit; n++)
                            hit = rod_touches(a, rod -= 16, b);
                        if (hit)
                            break;
                        charge(0x0120A8, 4 + 10);
                    }
                }
                charge(0x0120B0, 26);
            }
            extra = hit ? 0 : 4;
        }
        charge(0x0120BA, extra + 26);
    }
    charge(0x0120C4, 4 + 84);
}

/* A special round's enemy is on layer 2, so this record stands in for a sprite of it. */
#define BOSS_RECORD 0x0F425Au

/* What touches it. The original has the same code for each, but for what a hit does. */
enum toucher { PLAYERS, RODS, OBJECT_BLOWS };

/* Each special round's, in the order the original tests for them: which boxes, and where the
   code for them is. */
static const struct boss_boxes {
    uint8_t round;
    enum { NONE, FIXED, BY_FRAME, BY_PART } kind;
    uint32_t boxes, at[3];
} Boss[12] = {
    {0x01, BY_PART, 0x01296E, {0x012202, 0x01248C, 0x0127D6}},
    {0x02, BY_FRAME, 0x0129F2, {0x012252, 0x0124F2, 0x012828}},
    {0x03, FIXED, 0x012954, {0x0121CA, 0x01243C, 0x012798}},
    {0x04, BY_FRAME, 0x012A24, {0x012256, 0x01254E, 0x012872}},
    {0x05, BY_FRAME, 0x012A24, {0x012256, 0x01254E, 0x012872}},
    {0x06, BY_FRAME, 0x012A24, {0x012256, 0x01254E, 0x012872}},
    {0x07, BY_FRAME, 0x012A24, {0x012256, 0x01254E, 0x012872}},
    {0x10, FIXED, 0x012ABE, {0x01229A, 0x0125AA, 0x0128BC}},
    {0x11, NONE, 0, {0x0122D2, 0x0125FA, 0x0128FA}},
    {0x12, NONE, 0, {0x0122D6, 0x0125FE, 0x0128FE}},
    {0x13, FIXED, 0x012AD0, {0x0122DA, 0x012602, 0x012902}},
    {0x14, NONE, 0, {0x012312, 0x012652, 0x012940}},
};

/* Where the enemy is along one axis, from layer 2's 12-bit scroll. */
static uint16_t boss_at(uint32_t neg, uint32_t scroll)
{
    uint16_t at = rd16(scroll);
    if (at & 0x800) {
        charge(neg, -2 + 8);
        at |= 0xF000;
    }
    return (uint16_t)-at;
}

/* a against a list of the enemy's boxes, from the block after the original's call on. A hit's
   blow goes to to. n is the part, or 0. */
static bool boss_touched(enum toucher by, uint32_t blk, uint32_t a, uint32_t boxes, uint32_t to,
                         uint16_t n, bool part)
{
    uint16_t type = rd16(a + TYPE);
    wr32(BOSS_RECORD + BOXES, boxes);
    sprites_collide(a, BOSS_RECORD);
    charge(blk, 38);
    if (!rd16(a + HIT))
        return false;
    blk += 0x0C;
    if (by == PLAYERS) {
        charge(blk, -2 + (part ? 46 : 36));
        wr16(a + P_HURT_TOO, rd16(BOSS_RECORD + TYPE));
        wr16(a + P_HURT_TOO + 2, rd16(BOSS_RECORD + HIT));
    } else if (by == RODS) {
        bool first = (type & 0xF0) == 0x20;
        charge(blk, -2 + 58);
        if (!first)
            charge(blk + 0x16, -2 + 8);
        charge(blk + 0x1A, part ? 28 : 20);
        wr16(to, (type & 0xF) | (first ? 0x100 : 0x200));
    } else { /* a quirk: the part's number gets into the blow's strength */
        charge(blk, -2 + (part ? 44 : 40));
        wr16(to, (type & 0xF) | n);
    }
    return true;
}

/* a against the special round's enemy. The first one has six parts, looked at from the last,
   and the blow goes to the first that's touched. */
static void boss_touch(enum toucher by, uint32_t a)
{
    static const uint32_t Neg[3] = {0x01211A, 0x01238C, 0x0126E8};
    /* how far on the code is that ends a single enemy's, and that goes on to the next part */
    static const uint8_t Past[3] = {0x34, 0x4C, 0x3A}, Next[3] = {0x48, 0x5E, 0x4A};
    uint32_t neg = Neg[by], i = 0;
    wr16(BOSS_RECORD + TYPE, 0x8091);
    wr16(BOSS_RECORD + X, boss_at(neg, BOSS_X));
    charge(neg + 0x04, 52);
    wr16(BOSS_RECORD + Y, boss_at(neg + 0x16, BOSS_Y));
    charge(neg + 0x1A, 46);
    for (; i < 12 && Boss[i].round != rd16(SPECIAL_ROUND); i++)
        if (i < 11)
            charge(neg + 0x2C + 12 * i, 2 + 30);
    const struct boss_boxes *b = &Boss[i < 12 ? i : 2]; /* any other is as round 3 */
    uint32_t blk = b->at[by];
    if (b->kind == NONE || (by == PLAYERS && b->round == 2))
        charge(blk, 10);
    else if (b->kind == BY_PART) {
        charge(blk, 32);
        for (uint16_t n = 6; n--;) {
            uint32_t to = SPECIAL_HIT + 2u * n;
            charge(blk + 0x10, 40);
            if (rd16(to) != 0xFFFF) {
                charge(blk + 0x1C, -2 + 90);
                if (boss_touched(by, blk + 0x30, a, rd32(b->boxes + 4u * n), to, n, true)) {
                    charge(blk + Next[by] + 0x04, 10);
                    return;
                }
            }
            charge(blk + Next[by], 10);
        }
        charge(blk + Next[by] + 0x04, 4 + 10);
    } else {
        bool frame = b->kind == BY_FRAME;
        charge(blk, (i < 12 ? 0 : 2) + 34);
        if (rd16(SPECIAL_HIT) != 0xFFFF) {
            uint32_t boxes = frame ? rd32(b->boxes + 4u * rd16(BOSS_FRAME)) : b->boxes;
            charge(blk + 0x0C, -2 + (frame ? 112 : 68));
            boss_touched(by, blk + (frame ? 0x2A : 0x1E), a, boxes, SPECIAL_HIT, 0, false);
        }
        charge(blk + Past[by] + (frame ? 0x0C : 0), 10);
    }
}

/* $120CA. The original's return outside a special round is left out of this and the two
   below. */
static void players_boss(void)
{
    charge(0x0120CA, 98);
    charge(0x0120D8, 2 + 26);
    if (rd16(SPECIAL_OVER)) {
        charge(0x012320, 92);
        return;
    }
    charge(0x0120E2, 2 + 20);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        charge(0x0120EC, 22);
        if (rd16(a + TILE)) {
            charge(0x0120F4, 2 + 22);
            if (!rd16(a + P_IMMUNE)) {
                charge(0x0120FC, 2 + 84);
                wr32(a + BOXES, 0x020802);
                boss_touch(PLAYERS, a);
            }
        }
        charge(0x012316, 26);
    }
    charge(0x012320, 4 + 92);
}

/* $12326: the three sprites of each player's rod before its end. */
static void rods_boss(void)
{
    charge(0x012326, 130);
    charge(0x012334, 2 + 26);
    if (rd16(SPECIAL_OVER)) {
        charge(0x01266A, 124);
        return;
    }
    charge(0x01233E, 2 + 20);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p), rod = rd32(a + P_ROD);
        unsigned extra = 0;
        charge(0x012348, 22);
        if (rd16(a + TILE)) {
            charge(0x012350, 2 + 40);
            for (int n = 0; n < 3; n++) {
                rod -= 16;
                charge(0x01235E, 22);
                if (rd16(rod + TILE)) {
                    charge(0x012366, 2 + 108);
                    wr16(rod + TYPE, (uint16_t)(rd16(a + TYPE) + 0x10));
                    wr32(rod + BOXES, 0x02085C);
                    boss_touch(RODS, rod);
                }
                charge(0x012656, 26);
            }
            extra = 4;
        }
        charge(0x012660, extra + 26);
    }
    charge(0x01266A, 4 + 124);
}

/* $12670: the round's objects, those that strike. */
static void objects_boss(void)
{
    charge(0x012670, 106);
    charge(0x01267E, 2 + 26);
    if (rd16(SPECIAL_OVER)) {
        charge(0x01294E, 100);
        return;
    }
    charge(0x012688, 2 + 20);
    for (uint32_t a = SPRITES_WERE; a < SPRITES_WERE + OBJECT_COUNT * 16; a += 16) {
        charge(0x012692, 22);
        if (rd16(a + TILE)) {
            charge(0x01269A, 2 + 26);
            if (rd16(a + FLAGS) & 0x10) {
                charge(0x0126A4, 2 + 34);
                charge(0x0126D2, 60);
                wr32(a + BOXES, 0x020920);
                boss_touch(OBJECT_BLOWS, a);
            }
        }
        charge(0x012944, 26);
    }
    charge(0x01294E, 4 + 100);
}

/* The seventh special round's rocks and flames, or what round $14 has: the first seven objects. */
#define HAZARDS 7u
#define HAZARD_BOXES 0x02083Eu

/* $12ADA */
static void players_hazards(void)
{
    charge(0x012ADA, 68);
    players_first(0x012AE8, SPRITES_WERE, HAZARDS, HAZARD_BOXES);
}

/* A sprite of player a's rod, against one of those. */
static bool rod_hazard(uint32_t a, uint32_t rod, uint32_t b)
{
    bool there = rd16(rod + TILE);
    charge(0x012B8E, 22);
    if (there) {
        charge(0x012B94, -2 + 116);
        wr16(rod + TYPE, (uint16_t)(rd16(a + TYPE) + 0x10));
        bool hit = touch(rod, 0x02085C, b, HAZARD_BOXES);
        charge(0x012BB6, 38);
        if (hit)
            return true;
    }
    charge(0x012BC2, (there ? -2 : 0) + 26);
    return false;
}

/* $12B58: the first of them that each player's rod touches, which learns of it from its HIT. */
static void rods_hazards(void)
{
    charge(0x012B58, 84);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        bool hit = false;
        charge(0x012B66, 22);
        if (rd16(a + TILE)) {
            charge(0x012B6E, 2 + 20);
            for (uint32_t b = SPRITES_WERE; b < SPRITES_WERE + HAZARDS * 16; b += 16) {
                extra = 0;
                charge(0x012B78, 22);
                if (rd16(b + TILE)) {
                    uint32_t rod = rd32(a + P_ROD);
                    charge(0x012B80, 2 + 40);
                    for (int n = 0; n < 3 && !hit; n++)
                        hit = rod_hazard(a, rod -= 16, b);
                    if (hit)
                        break;
                    extra = 4;
                }
                charge(0x012BCC, extra + 26);
                extra = 4;
            }
        }
        charge(0x012BD6, extra + 26);
    }
    charge(0x012BE0, 4 + 84);
}

/* $12BE6: the rocks' pieces, against the boss. The last one that touches it is the blow. The
   original's return outside a special round is left out. */
static void pieces_boss(void)
{
    charge(0x012BE6, 98);
    charge(0x012BF4, 2 + 26);
    if (rd16(SPECIAL_OVER)) {
        charge(0x012C9A, 92);
        return;
    }
    charge(0x012BFE, 2 + 26);
    if (rd16(SPECIAL_HIT) & 0x8000) {
        charge(0x012C9A, 92);
        return;
    }
    charge(0x012C08, 2 + 20);
    for (uint32_t a = PART_SPRITES_WERE; a < PART_SPRITES_WERE + 20 * 16; a += 16) {
        charge(0x012C12, 22);
        if (rd16(a + TILE)) {
            charge(0x012C1A, 2 + 84);
            wr16(BOSS_RECORD + TYPE, 0x8091);
            wr16(BOSS_RECORD + X, boss_at(0x012C38, BOSS_X));
            charge(0x012C3C, 52);
            wr16(BOSS_RECORD + Y, boss_at(0x012C4E, BOSS_Y));
            charge(0x012C52, 124);
            bool hit = touch(a, 0x020848, BOSS_RECORD, rd32(0x012A24 + 4u * rd16(BOSS_FRAME)));
            charge(0x012C74, 38);
            if (hit) {
                charge(0x012C80, -2 + 40);
                wr16(SPECIAL_HIT, rd16(a + TYPE) & 0xF);
            }
        }
        charge(0x012C90, 26);
    }
    charge(0x012C9A, 4 + 92);
}

/* What special rounds $11 and $12 have at PLANE_SPRITES. */
#define PLANE_COUNT 2u
#define PLANE_BOXES 0x020852u

/* $12CA0: the first of them that touches each player. */
static void players_planes(void)
{
    charge(0x012CA0, 68);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        charge(0x012CAE, 22);
        if (!rd16(a + P_IMMUNE)) {
            charge(0x012CB6, 2 + 22);
            if (rd16(a + TILE)) {
                charge(0x012CBE, 2 + 20);
                extra = 4;
                for (uint32_t b = PLANE_SPRITES; b < PLANE_SPRITES + 16 * PLANE_COUNT; b += 16) {
                    charge(0x012CC8, 22);
                    if (rd16(b + TILE)) {
                        charge(0x012CD0, 2 + 92);
                        bool hit = touch(a, 0x020802, b, PLANE_BOXES);
                        charge(0x012CEA, 38);
                        if (hit) {
                            charge(0x012CF6, -2 + 66);
                            keep_hits(a + P_HURT, a, b);
                            wr16(b + HIT, 0);
                            extra = 0;
                            break;
                        }
                    }
                    charge(0x012D08, 26);
                }
            }
        }
        charge(0x012D12, extra + 26);
    }
    charge(0x012D1C, 4 + 68);
}

/* The first of player a's rod's three sprites before its end that touches b. */
static bool rod_plane(uint32_t a, uint32_t b)
{
    uint32_t rod = rd32(a + P_ROD);
    charge(0x012D4A, 2 + 40);
    for (int n = 0; n < 3; n++) {
        bool there = rd16((rod -= 16) + TILE);
        charge(0x012D58, 22);
        if (there) {
            charge(0x012D5E, -2 + 116);
            wr16(rod + TYPE, (uint16_t)(rd16(a + TYPE) + 0x10));
            bool hit = touch(rod, 0x02085C, b, PLANE_BOXES);
            charge(0x012D80, 38);
            if (hit)
                return true;
        }
        charge(0x012D8C, (there ? -2 : 0) + 26);
    }
    return false;
}

/* $12D22: the first of them that each player's rod touches, which learns of it from its HIT. */
static void rods_planes(void)
{
    charge(0x012D22, 84);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = player(p);
        unsigned extra = 0;
        charge(0x012D30, 22);
        if (rd16(a + TILE)) {
            bool hit = false;
            charge(0x012D38, 2 + 20);
            for (uint32_t b = PLANE_SPRITES; b < PLANE_SPRITES + 16 * PLANE_COUNT; b += 16) {
                bool there = rd16(b + TILE);
                charge(0x012D42, 22);
                hit = there && rod_plane(a, b);
                if (hit)
                    break;
                charge(0x012D96, (there ? 4 : 0) + 26);
            }
            extra = hit ? 0 : 4;
        }
        charge(0x012DA0, extra + 26);
    }
    charge(0x012DAA, 4 + 84);
}

/* The rest of a tick in a special round, in place of the rod, the enemies'
   ladders and the groups. */
static void special_collisions(uint16_t round)
{
    charge(0x01133E, 18);
    players_boss();
    charge(0x011342, 18);
    rods_boss();
    charge(0x011346, 18);
    objects_boss();
    charge(0x01134A, 18);
    players_spawns();
    charge(0x01134E, 30);
    bool turn = true;
    if (round == 0x13) { /* every third tick */
        charge(0x011358, -2 + 50);
        uint16_t n = (uint16_t)(rd16(SPECIAL_TURN) + 1);
        wr16(SPECIAL_TURN, n);
        turn = n == 2;
        if (!turn) {
            charge(0x011368, -2 + 10);
            if ((int16_t)n > 2) {
                charge(0x01136A, -2 + 30);
                wr16(SPECIAL_TURN, 0);
            }
        }
    }
    if (turn) {
        charge(0x011372, 18);
        special_rod();
    }
    charge(0x011376, 30);
    if (round == 7) {
        charge(0x011380, -2 + 18);
        players_hazards();
        charge(0x011384, 18);
        rods_hazards();
        charge(0x011388, 18);
        pieces_boss();
        charge(0x01138C, 10);
        return;
    }
    charge(0x01138E, 30);
    if (round != 0x11)
        charge(0x011398, -2 + 30);
    if (round == 0x11 || round == 0x12) {
        charge(0x0113A4, 18);
        players_planes();
        charge(0x0113A8, 18);
        rods_planes();
        charge(0x0113AC, 10);
        return;
    }
    charge(0x0113A2, -2 + 10);
    charge(0x0113AE, 30);
    if (round == 0x14) {
        charge(0x0113B8, -2 + 18);
        players_hazards();
        charge(0x0113BC, 18);
        rods_hazards();
    }
}

/* $1129C, once a tick: each player's ladders and rod every other tick, one enemy's
   ladders, and one of six groups in turn. */
void collisions_step(void)
{
    static const struct {
        uint32_t blk, bra; /* its bsr, and the branch after the last one */
    } Turn[6] = {{0x01130C, 0x011310}, {0x01131E, 0x011326}, {0x011312, 0x011316},
                 {0x011328, 0x011330}, {0x011318, 0x01131C}, {0x011332, 0}};
    uint16_t turn = rd16(COLLISION_TURN), p = turn & 1;
    uint32_t blk = p ? 0x0112BA : 0x0112A6;
    charge(0x01129C, 30);
    charge(blk, (p ? 0 : -2) + 18);
    player_ladders(p);
    charge(blk + 4, 26);
    if (rd16(SPECIAL_ROUND))
        special_collisions(rd16(SPECIAL_ROUND));
    else {
        charge(blk + 14, 2 + 18);
        player_rod(p);
        if (!p)
            charge(0x0112B8, 10);
        charge(0x0112CC, 18);
        enemy_ladders(turn);
        for (uint32_t t = 0; t <= turn; t++)
            charge(0x0112D0 + 10 * t, (t ? -2 : 0) + 30);
        charge(Turn[turn].blk, 18);
        switch (turn) {
        case 0:
            charge(0x01159E, 68);
            players_enemies(0);
            break;
        case 2:
            players_sprites(0x011AAA, SHOT_SPRITES, 5);
            break;
        case 4:
            players_sprites(0x011B2A, PART_SPRITES, 20);
            break;
        default:
            ride(&Riders[turn - 1]);
            charge(Turn[turn].blk + 4, 18);
            ride(&Riders[turn]);
        }
        if (Turn[turn].bra)
            charge(Turn[turn].bra, 10);
        charge(0x01133A, 10);
    }
    charge(0x0113C0, 50);
    wr16(COLLISION_TURN, ++turn);
    if (turn >= 6) {
        charge(0x0113D0, -2 + 20);
        wr16(COLLISION_TURN, 0);
    }
    charge(0x0113D6, 50);
    for (p = 0; p < 2; p++) {
        uint32_t left = player(p) + P_IMMUNE;
        if (rd16(left)) {
            charge(p ? 0x0113FA : 0x0113E8, 2 + 16);
            wr16(left, rd16(left) - 1);
        }
        charge(p ? 0x0113FE : 0x0113EC, p ? 36 : 34);
    }
}
