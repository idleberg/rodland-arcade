/* A round: what sets it up, and the parts of its tick that aren't the players,
   the enemies or the objects. The demo and the game share them. The high scores'
   name entry is here too. Charges as in game.c. */
#include "actors.h"
#include "game.h"
#include "mem.h"

#include <string.h>

#define RNG 0x0F301Cu
#define HIGH_SCORE 0x0F3030u
#define HIGH_NAME 0x0F3034u /* 8 characters, as words */

/* $39C8, random: RNG stepped on, and its remainder by below, or 0 for a below
   of 0 or less. The original takes below and returns in D7. */
uint16_t game_random(uint16_t below)
{
    charge(0x0039C8, 18);
    rng_step();
    charge(0x0039CA, 14);
    uint16_t r = 0;
    if ((int16_t)below > 0) {
        charge(0x0039D2, 206);
        r = rd16(RNG) % below;
    } else
        charge(0x0039CE, -2 + 14);
    charge(0x0039E8, 16);
    return r;
}

/* One of a pair of tables, for the episode, whose test falls through to blk. */
static uint32_t by_episode(uint32_t blk, uint32_t episode1, uint32_t episode2)
{
    if (rd16(EPISODE) == 1)
        return episode1;
    charge(blk, -2 + 12);
    return episode2;
}

/* A table's entry for this round, which is negative in a special one. */
static uint32_t of_round(uint32_t table)
{
    return rd32(table + (uint32_t)(int16_t)(rd16(ROUND) << 2));
}

/* The text along the top and bottom of the screen. */

/* $78F2: PUSH 1UP OR 2UP START, which ticks blinks, and the credits, or FREE
   GAME. */
void draw_credits(uint16_t ticks)
{
    charge(0x0078F2, 80);
    uint32_t start = 0x007962;
    if (ticks & 8) {
        charge(0x007902, -2 + 12);
        start = 0x007984;
    }
    charge(0x007908, 56);
    draw_text_at(start);
    charge(0x007914, 34);
    if (rd16(IO_DSW) & 0x700) {
        charge(0x007934, 68);
        draw_text_at(0x0079A6);
        charge(0x007946, 92);
        draw_number_at(0x0079BA);
    } else {
        charge(0x007920, -2 + 68);
        draw_text_at(0x0079CE);
        charge(0x007932, 10);
    }
    charge(0x00795C, 68);
}

/* $79E4: the high score with its name, once a tick. While a game is on, a
   player who's reached it takes it, as TOP, and their side. */
void draw_high_score(void)
{
    static const struct {
        uint32_t score, name, test, take, copy;
    } Player[2] = {{P1_SCORE, 0x007ABE, 0x0079F0, 0x0079FE, 0x007A14},
                   {P2_SCORE, 0x007ACE, 0x007A1A, 0x007A28, 0x007A3E}};
    charge(0x0079E4, 82);
    int extra = 0;
    if (rd16(GAME_ACTIVE)) {
        extra = -2;
        for (int p = 0; p < 2; p++) {
            charge(Player[p].test, (unsigned)(extra + 52));
            extra = 0;
            if ((int32_t)rd32(Player[p].score) < (int32_t)rd32(HIGH_SCORE))
                continue;
            charge(Player[p].take, -2 + 52);
            wr32(HIGH_SCORE, rd32(Player[p].score));
            for (uint32_t i = 0; i < 16; i += 2) {
                charge(Player[p].copy, 22);
                wr16(HIGH_NAME + i, rd16(Player[p].name + i));
            }
            extra = 4;
        }
    }
    charge(0x007A44, (unsigned)(extra + 32));
    for (uint32_t i = 0; i < 8; i++) {
        charge(0x007A54, 42);
        wr16(0x098304 + 0x40 * i, rd16(HIGH_NAME + 2 * i));
    }
    charge(0x007A62, 4 + 92);
    draw_number_at(0x007AAA);
    charge(0x007A78, 76);
}

/* $7ADE: SCENE- and the round's number. */
void draw_scene(void)
{
    charge(0x007ADE, 116);
    draw_text_at(0x007B10);
    charge(0x007AF4, 92);
    draw_number_at(0x007B24);
    charge(0x007B0A, 68);
}

/* $7A7E, $7A8A: the table's best score and its name, as the round's. */
void high_score_load(void)
{
    charge(0x007A7E, 52);
    wr32(HIGH_SCORE, rd32(HISCORE_TABLE));
}

void high_name_load(void)
{
    charge(0x007A8A, 64);
    for (uint32_t i = 0; i < 16; i += 2) {
        charge(0x007A9E, 22);
        wr16(HIGH_NAME + i, rd16(HISCORE_TABLE + 4 + i));
    }
    charge(0x007AA4, 4 + 52);
}

/* The players. */

#define HISCORE_PLACED 0x0F6326u /* whose names to ask for, as HISCORE_PLAYERS */
#define HISCORE_NAMES 0x0F633Au  /* where each player's goes */
#define HISCORE_RANKS 0x0F6346u  /* and its place, from 0 */
#define HISCORE_PLACE 0x0F6380u

/* $1F8BA, step 0 of the name entry: each player's best score into the table, the
   higher first, with spaces for its name. A level one goes above those from the same
   round or an earlier one. The next step is only for a score that got in. */
static void hiscore_place(void)
{
    uint32_t p = 0;
    charge(0x01F8BA, 76);
    wr16(HISCORE_PLACED, 0);
    uint32_t best1 = rd32(HISCORE_BEST), best2 = rd32(HISCORE_BEST + 4);
    if (best1 <= best2) {
        charge(0x01F8D2, 2 + 10);
        if (best1 != best2) {
            charge(0x01F8D6, 2 + 18);
            p = 1;
        } else {
            charge(0x01F8DE, 42);
            if (rd16(HISCORE_ROUND) < rd16(HISCORE_ROUND + 2)) {
                charge(0x01F8EE, 2 + 8);
                p = 1;
            }
        }
    }
    charge(0x01F8F2, 52);
    wr16(HISCORE_PLACE, 0);
    uint32_t rec = HISCORE_TABLE;
    for (int i = 0; i < 2; i++, p ^= 1) {
        charge(0x01F906, 78);
        if (p)
            charge(0x01F926, 2 + 64);
        int32_t score = (int32_t)rd32(HISCORE_BEST + 4 * p);
        uint16_t round = rd16(HISCORE_ROUND + 2 * p);
        charge(0x01F940, 16);
        uint16_t place = rd16(HISCORE_PLACE);
        for (;; place++, rec += 22) {
            charge(0x01F946, 18);
            if (place >= 25)
                break;
            charge(0x01F94E, 2 + 24);
            int32_t there = (int32_t)rd32(rec);
            bool below = score < there;
            if (!below) {
                charge(0x01F954, 2 + 10);
                if (score == there) {
                    charge(0x01F958, 2 + 22);
                    below = (int16_t)round < (int16_t)rd16(rec + 20);
                }
            }
            if (below) {
                charge(0x01F960, (score == there ? 2 : 0) + 26);
                continue;
            }
            charge(0x01F968, 36);
            for (uint32_t n = 24u - place; n; n--) {
                charge(0x01F97A, 10);
                charge(0x01F97E, 2 + 138);
            }
            memmove(mem + rec + 22, mem + rec, 22 * (24u - place));
            charge(0x01F97A, 10);
            charge(0x01F98E, 140);
            wr32(rec, (uint32_t)score);
            wr32(HISCORE_NAMES + 4 * p, rec + 4);
            for (uint32_t c = 4; c < 20; c += 2)
                wr16(rec + c, 0x20);
            wr16(rec + 20, round);
            wr16(HISCORE_RANKS + 2 * p, place);
            wr16(HISCORE_PLACED, (uint16_t)(rd16(HISCORE_PLACED) | (p + 1)));
            rec += 22;
            break;
        }
        charge(0x01F9B4, 34);
        wr16(HISCORE_PLACE, (uint16_t)(place + 1));
    }
    charge(0x01F9C2, 4 + 26);
    if (rd16(HISCORE_PLACED)) {
        charge(0x01F9CC, 2 + 20);
        wr16(HISCORE_STEP, 1);
    }
    charge(0x01F9D4, 16);
}

/* The ranking, where those who got into the table give their names: letters to point a hand at,
   ten columns of four, with a minute to do it in. */
#define NAME_SECONDS 0x0F632Au /* left, in BCD */
#define NAME_TICKS 0x0F632Cu   /* left of this one's 60 */
#define NAME_LENGTHS 0x0F6342u
#define HANDS 0x0F634Au     /* x and y a player, off screen at $100 */
#define HAND_KEYS 0x0F6352u /* a word a player: which of the letters it's at, 12 a column */
#define LIST_FROM 0x0F6356u /* the first of the four places shown, from -3 */
#define LIST_WAIT 0x0F6358u
#define LIST_SEEKS 0x0F635Au   /* whose place isn't there yet, as HISCORE_PLACED */
#define DIGIT_COLOUR 0x0F635Cu /* and flags */
#define HAND_REPEATS 0x0F635Eu /* a word a player: ticks till a held direction counts again */
#define KEY_SPACE 0x0F6362u    /* the first of 15 words that the start sets */
#define KEY_BACK 0x0F6364u
#define KEY_END 0x0F6366u
#define HAND_FROM 0x0F6368u  /* the letters' first x and y a player... */
#define HAND_TO 0x0F6370u    /* ...and the last */
#define HAND_STEP 0x0F6378u  /* x and y */
#define KEY_WRAP 0x0F637Cu   /* a row and a column, in HAND_KEYS */
#define HANDS_OFF 0x1000100u /* a hand of HANDS off screen */

/* In ROM. */
#define NAME_SETUP_1 0x01FBEAu /* from KEY_SPACE to KEY_WRAP */
#define NAME_TEXT_1 0x01FC18u  /* two of four tiles */
#define NAME_LETTERS 0x01FDA8u
#define NAME_PICTURE 0x01FE98u
#define NAME_COLOURS 0x01FF98u
#define NAME_NUMBERS_1 0x0201FCu /* the places', four tiles each */

/* $1F9D6, step 1: the screen. $F0D7A picks the texts and the letters: attract.c. */
static void names_start(void)
{
    charge(0x01F9D6, 42);
    charge(0x01F9E8, 2 + 12);
    charge(0x01F9EE, 320);
    for (uint32_t i = 0; i < 30; i += 2)
        wr16(KEY_SPACE + i, rd16(NAME_SETUP_1 + i));
    clear_scroll1();
    charge(0x01FA4E, 80);
    wr16(PALETTE_RAM, 0x582);
    wr16(0x0F0020, 0); /* layer 2 back to 0, 0 */
    wr16(0x0F0024, 0);
    clear_scroll2();
    charge(0x01FA6C, 28);
    for (uint32_t r = 0; r < 16; r++) {
        charge(0x01FA7A, 20);
        for (uint32_t c = 0; c < 8; c++) {
            charge(0x01FA80, 22);
            wr16(SCROLL2_RAM + 2 + 0x20 * r + 2 * c, rd16(NAME_PICTURE + 16 * r + 2 * c));
        }
        charge(0x01FA86, 4 + 42);
    }
    charge(0x01FA92, 4 + 28);
    for (uint32_t i = 0; i < 32; i += 2) {
        charge(0x01FAA0, 22);
        wr16(PALETTE_RAM + 0x200 + i, rd16(NAME_COLOURS + i));
    }
    charge(0x01FAA6, 4 + 20);
    clear_scroll3();
    charge(0x01FAAC, 42);
    charge(0x01FABE, 2 + 12);
    charge(0x01FAC4, 202);
    for (uint32_t i = 0; i < 4; i++) { /* NAME */
        wr16(0x09805C + 0x40 * i, rd16(NAME_TEXT_1 + 2 * i));
        wr16(0x09849C + 0x40 * i, rd16(NAME_TEXT_1 + 8 + 2 * i));
    }
    charge(0x01FB06, 2 + 12);
    charge(0x01FB0C, 48);
    for (uint32_t r = 0; r < 30; r++) {
        charge(0x01FB18, 24);
        for (uint32_t c = 0; c < 4; c++) {
            charge(0x01FB1C, 38);
            wr16(0x0980A2 + 0x40 * r + 6 * c, rd16(NAME_LETTERS + 8 * r + 2 * c));
        }
        charge(0x01FB28, 4 + 46);
    }
    charge(0x01FB32, 4 + 20);
    clear_sprites();
    charge(0x01FB38, 114);
    uint16_t placed = rd16(HISCORE_PLACED);
    for (uint32_t p = 0; p < 2; p++) {
        bool in = placed >> p & 1;
        if (p)
            charge(0x01FB78, 18);
        if (in)
            charge(p ? 0x01FB7E : 0x01FB64, 2 + 56);
        wr32(HANDS + 4 * p, in ? rd32(HAND_FROM + 4 * p) : HANDS_OFF);
        wr16(NAME_LENGTHS + 2 * p, 0);
        wr16(HAND_KEYS + 2 * p, 0);
    }
    charge(0x01FB92, 184);
    wr16(LIST_FROM, 0xFFFD);
    wr16(LIST_WAIT, 0);
    wr16(LIST_SEEKS, placed);
    wr16(HISCORE_STEP, 2);
}

/* $200EC: a score's eight digits along layer 3, leading zeros as spaces. */
static void name_score(uint32_t dst, uint32_t score)
{
    bool shown = false;
    charge(0x0200EC, 136);
    for (int i = 28; i >= 0; i -= 4, dst += 0x40) {
        uint16_t digit = score >> i & 15;
        charge(0x0200F4, 8);
        for (int bit = 0; bit < 4; bit++)
            charge(0x0200F8, 28);
        charge(0x020100, 4 + 14);
        shown |= digit != 0;
        if (shown)
            charge(0x020106, 2 + 42);
        else
            charge(0x020118, 8);
        wr16(dst, shown ? digit | 0x30 | rd16(DIGIT_COLOUR) : 0x20);
        charge(0x02011C, 30);
    }
    charge(0x020126, 4 + 148);
}

/* $2006E: the four places from LIST_FROM on, each its number and its score. The list has nothing
   above the first, and a blank one after the last. */
static void name_list(uint32_t dst)
{
    int16_t place = (int16_t)rd16(LIST_FROM);
    charge(0x02006E, 58);
    charge(0x020086, 2 + 12);
    charge(0x02008C, 8);
    for (int i = 0; i < 4; i++, place++, dst += 0x44) {
        charge(0x020090, 30);
        if (place >= 0) {
            uint32_t number = NAME_NUMBERS_1 + 8u * (uint32_t)place, score = 0;
            charge(0x02009A, 2 + 132);
            wr16(dst, rd16(number));
            wr16(dst + 0x40, rd16(number + 2));
            wr16(dst + 0x2C0, rd16(number + 4));
            wr16(dst + 0x300, rd16(number + 6));
            if (place < 25) {
                charge(0x0200C0, 2 + 56);
                score = rd32(HISCORE_TABLE + 22u * (uint32_t)place);
            }
            charge(0x0200D0, 38);
            wr16(DIGIT_COLOUR, 0);
            name_score(dst + 0xC0, score);
        }
        charge(0x0200DC, 46);
    }
    charge(0x0200EA, 4 + 16);
}

/* $20330: the seconds left, two by two tiles a digit. */
static void name_seconds(void)
{
    uint16_t left = rd16(NAME_SECONDS);
    charge(0x020330, 242);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t dst = 0x09841C - 0x80 * i;
        uint16_t tile = (uint16_t)(0x34F5 + 4 * (left >> 4 * i & 15));
        wr16(dst, tile);
        wr16(dst + 0x40, tile + 1);
        wr16(dst + 2, tile + 2);
        wr16(dst + 0x42, tile + 3);
    }
}

/* $1FFB8, step 2: every ten ticks each list is a place on, till its player's is the third. */
static void names_seek(void)
{
    charge(0x01FFB8, 26);
    if (rd16(LIST_WAIT)) {
        charge(0x01FFC2, 2 + 30);
        add16(LIST_WAIT, 0xFFFF);
        charge(0x02006C, 16);
        return;
    }
    uint16_t seeks = rd16(LIST_SEEKS);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t blk = 0x2Au * p;
        charge(p ? 0x01FFFC : 0x01FFCC, p ? 18 : 34);
        if (!(seeks >> p & 1))
            continue;
        charge(0x01FFD8 + blk, 2 + 30);
        name_list(0x09800C + 0x400 * p);
        charge(0x01FFE2 + blk, 46);
        if ((int16_t)(rd16(LIST_FROM) + 2) >= (int16_t)rd16(HISCORE_RANKS + 2 * p)) {
            charge(0x01FFF4 + blk, 2 + 24);
            wr16(LIST_SEEKS, rd16(LIST_SEEKS) & (uint16_t)~(1u << p));
        }
    }
    charge(0x020026, 70);
    add16(LIST_FROM, 1);
    wr16(LIST_WAIT, 10);
    if (!rd16(LIST_SEEKS)) {
        charge(0x020040, 2 + 98);
        wr16(HAND_REPEATS, 10);
        wr16(HAND_REPEATS + 2, 10);
        wr16(NAME_SECONDS, 0x60);
        wr16(NAME_TICKS, 60);
        name_seconds();
        charge(0x020064, 20);
        wr16(HISCORE_STEP, 3);
    }
    charge(0x02006C, 16);
}

/* $20654: a player's hand a letter on, round the edges. The original goes on past a space in the
   letters, but only the other version's have any. */
static void hand_moves(uint32_t p, uint16_t way)
{
    static const uint32_t Way[4] = {0x020668, 0x0206A8, 0x0206EC, 0x020730};
    charge(0x020654, 38);
    charge(0x020664, 2 + 8);
    for (uint32_t d = 0; d < 4; d++) { /* right, left, down, up: the first that's pressed */
        charge(Way[d], 18);
        if (!(way >> d & 1))
            continue;
        bool back = d & 1, outer = d == 0 || d == 3;
        uint32_t axis = d & 2, at = HANDS + 4 * p + axis, key = HAND_KEYS + 2 * p;
        uint16_t step = rd16(HAND_STEP + axis), keys = axis ? 1 : 12, wrap = rd16(KEY_WRAP + axis);
        int16_t from = (int16_t)rd16(HAND_FROM + 4 * p + axis);
        int16_t to = (int16_t)rd16(HAND_TO + 4 * p + axis);
        charge(Way[d] + 0x06, 2 + 62);
        add16(at, back ? (uint16_t)-step : step);
        add16(key, back ? (uint16_t)-keys : keys);
        int16_t now = (int16_t)rd16(at);
        if (back ? now < from : now > to) {
            charge(Way[d] + 0x18, 2 + (outer ? 36 : 46));
            wr16(at, (uint16_t)(back ? to : from));
            add16(key, back ? wrap : (uint16_t)-wrap);
        }
        charge(Way[d] + (outer ? 0x22 : 0x26), 44);
        break;
    }
    charge(0x02076C, 16);
}

/* $2076E: the letter a player's hand is at goes into the name. */
static void name_types(uint32_t p)
{
    uint16_t key = rd16(HAND_KEYS + 2 * p);
    uint32_t len = NAME_LENGTHS + 2 * p;
    uint32_t end = rd32(HISCORE_NAMES + 4 * p) + 2u * rd16(len);
    charge(0x02076E, 38);
    charge(0x02077E, 2 + 8);
    charge(0x020782, 34);
    if (key == rd16(KEY_BACK)) {
        charge(0x0207C4, 14);
        if (rd16(len)) {
            charge(0x0207CA, 2 + 42);
            add16(len, 0xFFFF);
            wr16(end - 2, 0x20);
        }
    } else {
        charge(0x02078E, 2 + 26);
        bool end_key = key == rd16(KEY_END), done = end_key;
        if (!done) {
            bool space = key == rd16(KEY_SPACE);
            charge(0x020798, 2 + 34);
            if (!space)
                charge(0x0207A6, 2 + 22);
            charge(0x0207AC, 56);
            wr16(end, space ? 0x20 : rd16(NAME_LETTERS + 2u * key));
            add16(len, 1);
            done = rd16(len) >= 8;
        }
        if (done) {
            charge(0x0207BC, (end_key ? 0 : 2) + 22);
            wr16(len, 8);
        }
    }
    charge(0x0207D6, 16);
}

/* $207D8: a player's name so far, and a line where the next letter goes. */
static void name_draws(uint32_t p)
{
    uint32_t dst = 0x09815C + 0x440 * p, name = rd32(HISCORE_NAMES + 4 * p);
    uint16_t len = rd16(NAME_LENGTHS + 2 * p);
    charge(0x0207D8, 8);
    for (uint32_t i = 0; i < 8; i++) {
        charge(0x0207DC, 48);
        wr16(dst + 0x40 * i, rd16(name + 2 * i));
    }
    charge(0x0207EE, 4 + 26);
    if (len < 8) {
        charge(0x0207F6, -2 + 52);
        wr16(dst + 0x40u * len, 0x5F);
    } else
        charge(0x0207D6, 16);
}

/* A player's part of step 3. A direction that's held counts again every ten ticks, and the
   score blinks. */
static void name_entered(uint32_t p)
{
    uint32_t blk = 0x110 * p, inputs = WORK_RAM + 6 * p, repeat = HAND_REPEATS + 2 * p;
    uint16_t way = rd16(inputs + 2), held = rd16(inputs) & 15, wait = 10, colour = 0;
    charge(0x020398 + blk, 2 + 34);
    if (!way) {
        charge(0x0203A6 + blk, 2 + 62);
        if (held == (rd16(inputs + 4) & 15)) {
            charge(0x0203C0 + blk, 2 + 30);
            wait = (uint16_t)(rd16(repeat) - 1);
            if (!wait) {
                charge(0x0203CC + blk, 2 + 12);
                way = held;
                wait = 10;
            }
        }
    }
    charge(0x0203D2 + blk, 134);
    wr16(repeat, wait);
    hand_moves(p, way);
    charge(0x020406 + blk, 36);
    if (rd16(inputs + 2) & 0x10) {
        charge(0x020414 + blk, 2 + 66);
        name_types(p);
    }
    charge(0x02042A + blk, 62);
    name_draws(p);
    charge(0x020440 + blk, 54);
    if (rd16(NAME_TICKS) < 30) {
        charge(0x020456 + blk, 2 + 20);
        colour = 0x1000;
    }
    charge(0x02045E + blk, 30);
    if (rd16(NAME_LENGTHS + 2 * p) >= 8) {
        charge(0x02046A + blk, 2 + 84);
        wr16(HISCORE_PLACED, rd16(HISCORE_PLACED) & (uint16_t)~(1u << p));
        wr32(HANDS + 4 * p, HANDS_OFF);
        colour = 0;
    }
    charge(0x02048A + blk, 50);
    wr16(DIGIT_COLOUR, colour);
    name_score(0x098154 + 0x400 * p, rd32(HISCORE_BEST + 4 * p));
}

/* $20386, step 3: the letters, till everybody's done or the time is up, and a second more. */
static void names_enter(void)
{
    charge(0x020386, 26);
    if (rd16(HISCORE_PLACED)) {
        for (uint32_t p = 0; p < 2; p++) {
            charge(p ? 0x02049A : 0x020390, p ? 34 : 2 + 18);
            if (rd16(HISCORE_PLACED) >> p & 1)
                name_entered(p);
        }
        charge(0x0205AA, 178);
        for (uint32_t p = 0; p < 2; p++) {
            uint32_t s = SPRITE_TABLE + 0x10 + 0x40 * p;
            wr16(s + FLAGS, (uint16_t)(2 + p));
            wr32(s + X, rd32(HANDS + 4 * p));
            wr16(s + TILE, (uint16_t)(0x2EC + p));
        }
        if (!rd16(HISCORE_PLACED)) {
            charge(0x0205E8, 2 + 40);
            wr16(NAME_SECONDS, 0);
            wr16(NAME_TICKS, 60);
        }
    }
    charge(0x0205F6, 34);
    add16(NAME_TICKS, 0xFFFF);
    if (!rd16(NAME_TICKS)) {
        uint16_t left = rd16(NAME_SECONDS);
        charge(0x020602, 2 + 56);
        if (left) {
            charge(0x020614, 2 + 54);
            wr16(NAME_SECONDS, (uint16_t)(left - (left & 15 ? 1 : 7)));
            wr16(NAME_TICKS, 60);
            name_seconds();
            charge(0x020626, 10);
        } else {
            charge(0x02062A, 154);
            wr16(HISCORE_STEP, 0);
            wr16(HISCORE_PLAYERS, 0);
            wr32(HISCORE_BEST, 0);
            wr32(HISCORE_BEST + 4, 0);
            wr32(HISCORE_ROUND, 0);
            charge(0x020800, 16);
        }
    }
    charge(0x020652, 16);
}

/* $1F830: keeps each player's best score, until the name entry is due. Its steps go
   through the table at $1F8AA. */
void hiscore_check(void)
{
    static const uint32_t Blk[2][2] = {{0x01F83E, 0x01F84E}, {0x01F862, 0x01F872}};
    charge(0x01F830, 146);
    bool on = rd16(HISCORE_STEP);
    if (!on) {
        for (uint32_t p = 0; p < 2; p++) {
            charge(Blk[p][0], (p ? 0 : 2) + 52);
            if ((int32_t)rd32(HISCORE_BEST + 4 * p) > (int32_t)rd32(P1_SCORE + 4 * p))
                continue;
            charge(Blk[p][1], 2 + 64);
            wr32(HISCORE_BEST + 4 * p, rd32(P1_SCORE + 4 * p));
            wr16(HISCORE_ROUND + 2 * p, rd16(PLAYER_ROUND + 2 * p));
        }
        charge(0x01F886, 26);
    }
    if (on || rd16(HISCORE_DUE)) {
        charge(0x01F890, (on ? 0 : 2) + 72);
        static void (*const Step[])(void) = {hiscore_place, names_start, names_seek, names_enter};
        Step[rd16(HISCORE_STEP)]();
    }
    charge(0x01F8A4, 140);
}

/* $E3EC, $E4F8: a player into the round, with their lives if they have any
   and else SW2 1-2's. */
static void player_init(uint32_t p, uint32_t entry)
{
    uint32_t state = 0x0F4124 + 0x80 * p, sprite = 0x0F8440 + 0x10 * p, start = 0x0105BA + 8 * p;
    charge(entry, 192);
    wr16(sprite, (uint16_t)(0x8011 + 0x20 * p));
    for (uint32_t i = 0; i < 8; i += 2)
        wr16(sprite + 8 + i, rd16(start + i));
    uint16_t lives = rd16(state + 0x16);
    for (uint32_t i = 0; i < 0x80; i += 2) {
        charge(entry + 0x38, 22);
        wr16(state + i, 0);
    }
    charge(entry + 0x3E, 4 + 74);
    wr32(state + 0x10, sprite);
    wr32(state + 0x66, 0x0F8040 + 0x40 * p);
    if (!lives) {
        charge(entry + 0x58, -2 + 62);
        lives = rd16(0x00E604 + ((0u - rd16(IO_DSW)) & 0xC) / 2); /* LIVES_TABLE */
    }
    charge(entry + 0x70, 108);
    wr16(state + 0x16, lives);
    wr16(state + 0x14, 1);
    wr16(state + 0x18, 180);
    wr16(HISCORE_PLAYERS, (uint16_t)(rd16(HISCORE_PLAYERS) | 1u << p));
    wr16(HISCORE_DUE, 0);
    hiscore_check();
    charge(entry + 0x94, 136);
    wr16(PLAYERS_ON, (uint16_t)(rd16(PLAYERS_ON) | 1u << p));
    wr16(PLAYER_ROUND + 2 * p, rd16(ROUND_BCD));
    wr16(state + 0x28, 0x11);
}

void player1_init(void) { player_init(0, 0x00E3EC); }
void player2_init(void) { player_init(1, 0x00E4F8); }

/* The round's map. It's drawn beside the last one, off screen, and scrolled in
   over a few ticks, or put straight on it: rounds 1, 3 and 10 of episode 1, and
   the first of each stretch of episode 2. */
#define MAP2_RIGHT 0x0F3002u
#define SCROLL_IN_ON 0x0F63A2u
#define SCROLL_IN_ROUND 0x0F63A4u /* from 0, and one on once it's in */
#define SCROLL_IN_X 0x0F63A8u     /* a tick's step */
#define SCROLL_IN_Y 0x0F63AAu
#define SCROLLED1_X 0x0F63ACu /* how far layer 1 has come */
#define SCROLLED1_Y 0x0F63AEu
#define SCROLLED2_X 0x0F63B4u /* and layer 2, at up to twice the step */
#define SCROLLED2_Y 0x0F63B6u
#define MAP2_WIDE 0x0F63BAu /* the right half is in the next page */
#define MAP1_WIDE 0x0F63BCu
#define MAP_COLS 0x0F63BEu   /* episode 2's, less one */
#define MAP_GROUPS 0x0F63C0u /* of 4 rows, less one */
#define MAP1_DRAW 0x0F63C4u  /* where episode 2 draws it */

static void round_palettes(uint32_t bank0)
{
    wr16(PALETTE_BANKS, 1);
    wr16(PALETTE_BANKS + 6, 1);
    wr32(PALETTE_BANKS + 8, 0x02AC98);
    wr32(PALETTE_BANKS + 2, bank0);
}

/* Four tiles from src at dst, step bytes apart. */
static void draw_four(uint32_t dst, uint32_t src, uint32_t step)
{
    for (uint32_t i = 0; i < 4; i++)
        wr16(dst + step * i, rd16(src + 2 * i));
}

/* Layer 2's map, 16 rows of 16 at MAP2. Its inner loop's block is blk. */
static void draw_map2(uint32_t blk, uint32_t src)
{
    uint32_t dst = rd32(MAP2);
    for (unsigned r = 0; r < 16; r++) {
        for (unsigned g = 0; g < 4; g++, dst += 8, src += 8) {
            charge(blk, 90);
            draw_four(dst, src, 2);
        }
        charge(blk + 0x1C, 4 + 26);
    }
}

/* $2A45A: the round's flowers on layer 2, from a list of rows and columns that
   ends in a negative one, and the tile for the round's kind. */
static void draw_flowers(uint32_t lists, uint32_t tiles)
{
    uint16_t round = rd16(SCROLL_IN_ROUND);
    uint32_t src = rd32(lists + 4u * round), map = rd32(MAP2);
    charge(0x02A45A, 112);
    uint16_t tile = rd16(tiles + 2u * rd16(0x04E62A + 2u * round));
    for (uint32_t i = 0; i < 64; i += 16) {
        charge(0x02A482, 58);
        for (uint32_t w = 0; w < 16; w += 4)
            wr32(FLOWERS + i + w, 0xFFFFFFFF);
    }
    charge(0x02A48E, 4 + 32);
    wr16(FLOWER_COUNT, 0);
    unsigned extra = 0;
    for (uint32_t i = 0; i < 16; i++, src += 4) {
        charge(0x02A49A, 34);
        uint16_t row = rd16(src);
        if (row & 0x8000)
            break;
        charge(0x02A4A4, -2 + 92);
        add16(FLOWER_COUNT, 1);
        uint32_t at = map + (uint16_t)((row << 5) + (rd16(src + 2) << 1));
        wr16(at, tile);
        wr32(FLOWERS + 4 * i, at);
        extra = i == 15 ? 4 : 0;
    }
    charge(0x02A4BC, extra + 16);
}

/* $2A024: the map is in. */
static bool scroll_in_done(void)
{
    charge(0x02A024, 64);
    wr16(SCROLL_IN_ON, 0);
    add16(SCROLL_IN_ROUND, 1);
    return true;
}

/* Moves both layers on: layer 2 by x2, and twice as far down. */
static void scroll_in_move(uint16_t x, uint16_t x2, uint16_t y)
{
    add16(SCROLLED1_X, x);
    add16(SCROLLED2_X, x2);
    add16(SCROLLED1_Y, y);
    add16(SCROLLED2_Y, (uint16_t)(2 * y));
    add16(0x0F0018, x);
    add16(0x0F0020, x2);
    add16(0x0F001C, y);
    add16(0x0F0024, (uint16_t)(2 * y));
}

/* Episode 1: the next map is above the last, but round 2's beside it. */
static void scroll_in_start1(void)
{
    wr16(SCROLLED1_X, 0);
    wr16(SCROLLED1_Y, 0);
    wr16(SCROLLED2_X, 0);
    wr16(SCROLLED2_Y, 0x100);
    wr16(SCROLL_IN_ON, 1);
    wr16(MAP1_WIDE, 1);
    wr16(MAP2_WIDE, 1);
    uint16_t round = rd16(SCROLL_IN_ROUND);
    unsigned cols = 16;
    bool fresh = round == 0;
    if (round) {
        charge(0x029DB0, 2 + 18);
        if (round == 1)
            charge(0x02A01C, 18);
        else {
            charge(0x029DB8, 2 + 18);
            fresh = round == 2;
            if (!fresh) {
                charge(0x029DC0, 2 + 18);
                fresh = round == 9;
            }
            if (!fresh) {
                charge(0x029DC8, 2 + 44);
                wr16(MAP1_WIDE, 0);
                wr16(MAP2_WIDE, 0);
                cols = 8;
            }
        }
    }
    if (fresh) {
        charge(0x029F8E, 350);
        wr16(0x0F0018, 0);
        wr16(0x0F001C, 0);
        wr16(0x0F0020, 0);
        wr16(0x0F0024, 0);
        wr32(MAP1, SCROLL1_RAM);
        wr32(MAP2, SCROLL2_RAM);
        wr16(0x0F0012, 3);
        wr16(0x0F0014, 3);
        wr16(SCROLLED1_X, 0x100);
        wr16(SCROLLED2_Y, 0x100);
        round_palettes(0x02AE98);
        if (round >= 9) {
            charge(0x02A00E, 2 + 38);
            round_palettes(0x02B098);
        }
    }

    charge(0x029DD6, 152);
    uint32_t rec = rd32(0x02AA88 + 4u * round);
    uint16_t across = rd16(rec), up = rd16(rec + 2);
    uint32_t move = (uint32_t)(int16_t)(across + up), map = rd32(MAP2) + move;
    wr32(MAP2_RIGHT, rd32(MAP2));
    if (map < SCROLL2_RAM) { /* wraps to the layer's end */
        charge(0x029E04, -2 + 72);
        map = SCROLL3_RAM + move;
        wr32(MAP2_RIGHT, SCROLL2_RAM);
        wr16(MAP2_WIDE, 0);
    }
    charge(0x029E1E, 46);
    wr32(MAP2, map);
    if (rd16(MAP2_WIDE)) {
        charge(0x029E2C, -2 + 28);
        wr32(MAP2_RIGHT, map + 0x400);
    }

    charge(0x029E36, 78);
    map = rd32(MAP1);
    wr32(MAP1_RIGHT, map);
    uint16_t skip = 0; /* to the other half of the same page, or of the one above */
    if (up) {
        charge(0x029E4E, -2 + 32);
        skip = 0x3F0;
        if (map & 0x10) {
            charge(0x029E5A, -2 + 8);
            skip = 0x10;
        }
    }
    charge(0x029E5E, 40);
    move = (uint32_t)(int16_t)(across - skip);
    map += move;
    if (map < SCROLL1_RAM) {
        charge(0x029E6C, -2 + 72);
        map = SCROLL2_RAM + move;
        wr32(MAP1_RIGHT, SCROLL1_RAM);
        wr16(MAP1_WIDE, 0);
    }
    charge(0x029E86, 46);
    wr32(MAP1, map);
    if (rd16(MAP1_WIDE)) {
        charge(0x029E94, -2 + 28);
        wr32(MAP1_RIGHT, map + 0x10);
    }

    charge(0x029E9E, 40);
    uint32_t src = rd32(rec + 4);
    for (uint32_t c = 0; c < cols; c++) {
        for (uint32_t g = 0; g < 4; g++, src += 8) {
            charge(0x029EAA, 90);
            draw_four(map + 2 * c + 0x80 * g, src, 0x20);
        }
        charge(0x029EC6, 4 + 26);
    }
    charge(0x029ED2, 4 + 44);
    draw_map2(0x029EE0, rd32(rec + 8));
    charge(0x029F08, 4 + 130);
    wr16(SCROLL_IN_X, rd16(rec + 12));
    wr16(SCROLL_IN_Y, rd16(rec + 14));
    draw_flowers(0x02ABA0, 0x02AB88);
}

static bool scroll_in_step1(void)
{
    charge(0x029F36, 234);
    uint16_t x = rd16(SCROLL_IN_X);
    scroll_in_move(x, x, rd16(SCROLL_IN_Y));
    if (rd16(SCROLLED1_X) != 0x100) {
        charge(0x029F82, 2 + 26);
        if (rd16(SCROLLED2_Y)) {
            charge(0x029F8C, 2 + 16);
            return false;
        }
    }
    return scroll_in_done();
}

/* Episode 2: the next map is on whichever side the round's record says. */
static void scroll_in_start2(void)
{
    static const uint32_t MapBlk[2] = {0x02A200, 0x02A21A}, MapPast[2] = {0x02A208, 0x02A222};
    static const struct {
        uint16_t round;
        uint32_t end, to;
    } Turn[2] = {{0x17, 0x090E20, 0x091E00}, {0x1E, 0x090C20, 0x091C00}};
    wr16(SCROLLED1_X, 0);
    wr16(SCROLLED1_Y, 0);
    wr16(SCROLLED2_X, 0);
    wr16(SCROLLED2_Y, 0x100);
    wr16(SCROLL_IN_ON, 1);
    wr16(MAP1_WIDE, 1);
    wr16(MAP2_WIDE, 1);
    uint16_t round = rd16(SCROLL_IN_ROUND);
    uint32_t kind = rd32(0x02A08C + 4u * round);
    wr16(MAP_COLS, 0xF);
    wr16(MAP_GROUPS, 3);
    if (kind == 0x02A30A) { /* straight on screen */
        charge(kind, 274);
        wr16(0x0F0018, 0);
        wr16(0x0F001C, 0);
        wr16(0x0F0020, 0);
        wr16(0x0F0024, 0);
        wr32(MAP1_DRAW, SCROLL1_RAM);
        wr32(MAP1, SCROLL1_RAM);
        wr32(MAP2, SCROLL2_RAM);
        wr16(0x0F0012, 2);
        wr16(0x0F0014, 1);
        if (round == 0x17) {
            charge(0x02A36A, -2 + 128);
            wr16(0x0F0018, 0x700);
            wr16(0x0F001C, 0x80);
            wr16(0x0F0020, 0x700);
            wr32(MAP1, 0x090E10);
            wr16(0x0F0012, 1);
        }
        charge(0x02A39C, 146);
        wr16(SCROLLED2_Y, 0);
        round_palettes(0x031B86);
        if (round >= 0x17) {
            charge(0x02A3D4, 2 + 38);
            round_palettes(0x031D86);
        }
    } else {
        if (kind == 0x02A40A) {
            charge(kind, 120);
            wr16(MAP_COLS, 7);
            wr16(SCROLLED2_Y, rd16(0x02A438 + 2u * (round - 0xDu)));
        } else {
            charge(kind, 50);
            if (kind == 0x02A3F6)
                wr16(MAP_GROUPS, 1);
        }
        charge(0x02A108, 40);
        wr16(MAP1_WIDE, 0);
        wr16(MAP2_WIDE, 0);
    }

    charge(0x02A114, 158);
    uint32_t rec = rd32(0x02AB08 + 4u * round), map = rd32(MAP2);
    wr32(MAP2_RIGHT, map);
    map += (uint32_t)(int16_t)(rd16(rec) + rd16(rec + 2));
    if (map >= SCROLL3_RAM) {
        charge(0x02A148, -2 + 60);
        map = SCROLL2_RAM;
        wr32(MAP2_RIGHT, 0x097800);
        wr16(MAP2_WIDE, 0);
    }
    charge(0x02A15E, 46);
    wr32(MAP2, map);
    if (rd16(MAP2_WIDE)) {
        charge(0x02A16C, -2 + 28);
        wr32(MAP2_RIGHT, map + 0x400);
    }
    charge(0x02A176, 80);
    map = rd32(MAP1_DRAW) + (uint32_t)(int16_t)(rd16(rec + 4) + rd16(rec + 6));
    if (map >= SCROLL2_RAM) {
        charge(0x02A190, -2 + 32);
        map = SCROLL1_RAM;
        wr16(MAP1_WIDE, 0);
    }
    charge(0x02A19C, 176);
    wr32(MAP1_DRAW, map);
    wr32(MAP1, rd32(MAP1) + rd32(rec + 8));
    wr32(MAP1_RIGHT, rd32(MAP1) + rd32(rec + 12));

    uint32_t src = rd32(rec + 16);
    for (uint32_t c = rd16(MAP_COLS) + 1u; c--;) {
        for (uint32_t g = 0; g <= rd16(MAP_GROUPS); g++, src += 8) {
            charge(0x02A1CE, 90);
            draw_four(map + 0x80 * g, src, 0x20);
        }
        charge(0x02A1EA, 4 + 54);
        map += 2;
        for (int t = 0; t < 2; t++) { /* these two go on in another page */
            if (round == Turn[t].round) {
                charge(MapBlk[t], 2 + 24);
                if (map == Turn[t].end) {
                    charge(MapPast[t], -2 + 12);
                    map = Turn[t].to;
                }
            }
            charge(t ? 0x02A228 : 0x02A20E, t ? 14 : 30);
        }
    }
    charge(0x02A22E, 4 + 44);
    draw_map2(0x02A23C, rd32(rec + 20));
    charge(0x02A264, 4 + 130);
    wr16(SCROLL_IN_X, rd16(rec + 24));
    wr16(SCROLL_IN_Y, rd16(rec + 26));
    draw_flowers(0x02AC1C, 0x02AB94);
}

static bool scroll_in_step2(void)
{
    charge(0x02A292, 38);
    uint16_t x = rd16(SCROLL_IN_X), x2 = x, end = 0x100, round = rd16(SCROLL_IN_ROUND);
    if (x & 0x8000) {
        charge(0x02A2A0, -2 + 4);
        end = 0xFF00;
    }
    charge(0x02A2A2, 34);
    if (round != 0x1E) {
        charge(0x02A2AE, -2 + 30);
        if (round >= 2) {
            charge(0x02A2B8, -2 + 8);
            x2 = (uint16_t)(2 * x);
        }
    }
    charge(0x02A2BA, 214);
    scroll_in_move(x, x2, rd16(SCROLL_IN_Y));
    if (rd16(SCROLLED2_X) != end) {
        charge(0x02A2FE, 2 + 26);
        if (rd16(SCROLLED2_Y)) {
            charge(0x02A308, 2 + 16);
            return false;
        }
    }
    return scroll_in_done();
}

/* $29D2C: draws the round's map and starts it scrolling in, or runs one tick
   of that. True once it's in. The original takes start and returns the end in
   D7. */
bool round_scroll_in(bool start)
{
    bool one = rd16(EPISODE) == 1;
    charge(0x029D2C, 124);
    wr16(SCROLL_IN_ROUND, (uint16_t)(rd16(ROUND) - 1));
    charge(one ? 0x029D5E : 0x02A036, 14);
    if (!start) {
        charge(one ? 0x029D62 : 0x02A03A, -2 + 26);
        if (rd16(SCROLL_IN_ON)) {
            bool (*step)(void) = one ? scroll_in_step1 : scroll_in_step2;
            return step() || (FastTransition && step());
        }
    }
    charge(one ? 0x029D6C : 0x02A044, (start ? 0 : 2) + (one ? 182 : 208));
    if (one)
        scroll_in_start1();
    else
        scroll_in_start2();
    return false;
}

/* $4F5C6, $4F600: 20 sprites from a, 16 bytes each, off screen. */
static void objects_hide(uint32_t entry, uint32_t a)
{
    charge(entry, 18);
    for (uint32_t end = a + 20 * 16; a < end; a += 16) {
        charge(entry + 8, 102);
        wr32(a, 0);
        wr32(a + 4, 0);
        wr32(a + 8, 0x180);
        wr32(a + 12, 0x1800000);
    }
}

/* $4F5C6: the objects' sprites, and none of the objects. */
void objects_hide_1(void)
{
    objects_hide(0x04F5C6, OBJECT_SPRITES);
    charge(0x04F5E6, -2 + 18);
    for (uint32_t i = 0; i < OBJECT_COUNT; i++) {
        charge(0x04F5EE, 58);
        wr32(object(i), 0);
    }
    charge(0x04F5FE, -2 + 16);
}

/* $4F600 */
void objects_hide_2(void)
{
    objects_hide(0x04F600, PART_SPRITES);
    charge(0x04F620, -2 + 16);
}

/* $4E228: the round's objects, none, and their sprites. */
void objects_init(void)
{
    static const struct {
        uint32_t blk, start, end;
        unsigned next_c;
    } Clear[2] = {{0x04E238, 0x0F58D2, 0x0F6062, 24}, {0x04E24A, 0x0F5652, 0x0F58D2, 18}};
    charge(0x04E228, 144);
    for (int i = 0; i < 2; i++) {
        for (uint32_t a = Clear[i].start; a <= Clear[i].end; a += 2) {
            charge(Clear[i].blk, 28);
            wr16(a, 0);
        }
        charge(Clear[i].blk + 6, -2 + Clear[i].next_c);
    }
    objects_hide_1();
    charge(0x04E254, 18);
    objects_hide_2();
    charge(0x04E258, 140);
}

/* $4E25E: none of the 16 flowers' points show any more. It clears a word too many. */
void objects_other(void)
{
    charge(0x04E25E, 48);
    for (uint32_t a = FLOWER_SHOWN; a <= FLOWER_SHOWN + 32; a += 2) {
        charge(0x04E26E, 28);
        wr16(a, 0xFFFF);
    }
    charge(0x04E276, -2 + 44);
}

/* The enemies. */
static uint16_t up_to_5(uint16_t n) { return (int16_t)n < 5 ? n : 5; }

/* $12DB0: the round's enemies, up to 5, from its list of records: where the
   enemy's state and sprite go, 0, then x, y, colour, 0, kind and three speeds.
   Each goes after a player, one at random when there are two. */
void enemies_init(void)
{
    static const uint16_t Extra[6] = {0x40B, 0x40C, 0x50D, 0x50E, 0x130B, 0x130C};
    charge(0x012DB0, 100);
    for (uint32_t e = 0; e < 10; e++) {
        charge(0x012DBE, 8);
        for (uint32_t i = 0; i < 0xA0; i += 2) {
            charge(0x012DC2, 22);
            wr16(ENEMIES + 0xA0 * e + i, 0);
        }
        charge(0x012DC8, 4 + 10);
    }
    charge(0x012DCC, 4 + 20);
    for (uint32_t e = 0; e < 10; e++) {
        charge(0x012DD6, 8);
        for (uint32_t i = 0; i < 16; i += 2) {
            charge(0x012DDA, 22);
            wr16(ENEMY_SPRITES + 16 * e + i, 0);
        }
        charge(0x012DE0, 4 + 10);
    }
    charge(0x012DE4, 4 + 42);
    uint32_t list = by_episode(0x012DF4, 0x041B3C, 0x041BBC);
    charge(0x012DFA, 94);
    list = of_round(list);
    uint16_t count = rd16(list);
    list += 2;
    if ((int16_t)count >= 5)
        charge(0x012E16, -2 + 20);
    count = up_to_5(count);
    wr16(ENEMY_COUNT, count);
    charge(0x012E1E, 58);
    if (count == 5)
        charge(0x012E32, -2 + 20);
    wr16(ENEMIES_LEFT, count);
    charge(0x012E3A, 36);
    wr16(0x0F48AE, 0);
    uint32_t part = 0x0F8260; /* two sprites more, for the kinds that have them */
    uint32_t i = 0;
    do {
        charge(0x012E48, 56);
        uint32_t rec = rd32(list + 4 * i), e = rd32(rec), sprite = rd32(rec + 4);
        for (uint32_t b = 0; b < 0xA0; b += 2) {
            charge(0x012E58, 22);
            wr16(e + b, 0);
        }
        charge(0x012E5E, 4 + 338);
        wr32(e + 0x10, sprite);
        wr32(e + 0x14, rec);
        wr32(e + 0x18, rec);
        for (uint32_t w = 0; w < 6; w += 2) {
            wr16(sprite + 8 + w, rd16(rec + 12 + w));
            wr16(e + 8 + w, rd16(rec + 12 + w));
        }
        wr16(sprite + 14, 0x2D7);
        wr16(e + 14, 0x2D7);
        uint16_t kind = rd16(rec + 20);
        wr16(e + 0x20, kind);
        wr16(e + 0x30, rd16(rec + 22));
        wr16(e + 0x36, rd16(rec + 24));
        wr16(e + 0x44, rd16(rec + 26));
        int k = 0;
        while (k < 6 && kind != Extra[k]) {
            k++;
            charge(k < 6 ? 0x012EBA + 8u * (unsigned)k : 0x012EEA, k < 6 ? -2 + 26 : -2 + 10);
        }
        if (k < 6) {
            charge(0x012EEC, 48);
            wr32(e + E_SHOT, part);
            wr16(e + E_PARTS, 4);
            part += 0x40;
        }
        charge(0x012EFC, 94);
        wr16(sprite, 0x8061);
        wr16(e + 0x1C, 1);
        wr16(e + 0x1E, 1);
        wr16(e + 0x52, 0x11);
        uint16_t after = rd16(PLAYERS_ON);
        if (after == 3) {
            charge(0x012F1E, -2 + 28);
            after = game_random(2) + 1;
            charge(0x012F28, 4);
        }
        charge(0x012F2A, 42);
        wr16(e + 0x26, after);
    } while ((int16_t)++i < (int16_t)rd16(ENEMIES_LEFT));
    charge(0x012F3A, 2 + 100);
}

/* $12F84: no enemies. */
void enemies_clear(void)
{
    charge(0x012F84, 72);
    for (uint32_t e = 0; e < 10; e++) {
        charge(0x012F98, 124);
        for (uint32_t i = 0; i < 16; i += 2)
            wr16(ENEMY_SPRITES + 16 * e + i, i == X || i == Y ? 0x180 : 0);
        for (uint32_t i = 0; i < 0xA0; i += 2) {
            charge(0x012FC6, 22);
            wr16(ENEMIES + 0xA0 * e + i, 0);
        }
        charge(0x012FCC, 4 + 26);
    }
    charge(0x012FD6, 4 + 60);
}

/* The ladders, which grow in when a round starts: up to 8 of 3 sprites. */
#define LADDER_COUNT 0x0F4108u
#define LADDERS_FRAME 0x0F410Au
#define LADDERS_CLOCK 0x0F410Cu /* its high word turns 1 every other tick */

/* $7E24, once a tick. The original adds the frame's offset as a long whose high
   word it never sets. It's 0 because $4B968, before it in the tick, clears the
   data registers, so here it's always 0. */
void ladders_step(void)
{
    charge(0x007E24, 106);
    int16_t state = (int16_t)rd16(LADDERS_STATE);
    if (state < 0) {
        charge(0x007F6E, 100);
        return;
    }
    charge(0x007E32, 2 + 10);
    if (!state) {
        charge(0x007E36, 2 + 8);
        for (uint32_t n = 8; n--;) {
            charge(0x007E3A, 68);
            wr16(LADDER_SPRITES + 48 * n, 0);
            for (uint32_t s = LADDER_SPRITES + 48 * n; s < LADDER_SPRITES + 48 * n + 48; s += 16) {
                charge(0x007E54, 80);
                wr16(s + 10, 0x180);
                wr16(s + 12, 0x180);
                wr16(s + 14, 0);
            }
            charge(0x007E70, 4 + 10);
        }
        charge(0x007E74, 4 + 42);
        uint32_t list = by_episode(0x007E84, 0x0468A2, 0x046C58);
        charge(0x007E8A, 84);
        list = of_round(list);
        wr16(LADDER_COUNT, rd16(list));
        list += 2;
        for (uint32_t n = rd16(LADDER_COUNT); n--;) {
            charge(0x007EA4, 110);
            wr16(LADDER_SPRITES + 48 * n, 0x8051);
            for (uint32_t s = 0; s < 3; s++) {
                charge(0x007ECA, 62);
                wr16(LADDER_SPRITES + 48 * n + 16 * s + 10, rd16(list + 4 * n));
                wr16(LADDER_SPRITES + 48 * n + 16 * s + 12,
                     (uint16_t)(rd16(list + 4 * n + 2) - 16 * s));
            }
            charge(0x007EE0, 4 + 10);
        }
        charge(0x007EE4, 4 + 40);
        wr16(LADDERS_STATE, 1);
        wr16(LADDERS_CLOCK, 1); /* at once */
    }
    charge(0x007EF4, 62);
    wr32(LADDERS_CLOCK, rd32(LADDERS_CLOCK) + 0x8000);
    if (rd16(LADDERS_CLOCK)) {
        charge(0x007F06, -2 + 40);
        wr16(LADDERS_CLOCK, 0);
        /* a frame: the colour, then each sprite's tile. A negative one ends it. */
        uint32_t frame = 0x007F74 + 8u * rd16(LADDERS_FRAME);
        for (uint32_t n = rd16(LADDER_COUNT); n--;) {
            charge(0x007F14, 104);
            if (rd16(frame) & 0x8000) {
                charge(0x007F5A, 68);
                wr32(LADDERS_CLOCK, 0);
                wr16(LADDERS_FRAME, 0);
                wr16(LADDERS_STATE, 0xFFFF);
                charge(0x007F6E, 100);
                return;
            }
            charge(0x007F36, -2 + 16);
            for (uint32_t s = 0; s < 3; s++) {
                charge(0x007F3C, 58);
                wr16(LADDER_SPRITES + 48 * n + 16 * s + 8, rd16(frame));
                wr16(LADDER_SPRITES + 48 * n + 16 * s + 14, rd16(frame + 2 + 2 * s));
            }
            charge(0x007F4E, 4 + 10);
        }
        charge(0x007F52, 4 + 30);
        add16(LADDERS_FRAME, 1);
    }
    charge(0x007F6E, 100);
}

/* The warp doors, two pairs in rounds 15, 17 and 20. */
#define WARP_SPRITES 0x0F8600u
#define WARP_LISTS_1 0x017628u /* each round's: the count, then x and y; or -1 */
#define WARP_LISTS_2 0x0176F0u

/* The round's list of warps, or 0 if it has none. Blocks from blk. */
static uint32_t warp_list(uint32_t blk)
{
    uint32_t list = by_episode(blk, WARP_LISTS_1, WARP_LISTS_2);
    charge(blk + 6, 26);
    if (rd16(ROUND) & 0x8000)
        return 0;
    charge(blk + 0xE, -2 + 46);
    list = of_round(list);
    return rd16(list) & 0x8000 ? 0 : list;
}

/* $17524 */
void warps_init(void)
{
    charge(0x017524, 52);
    for (uint32_t s = WARP_SPRITES; s < WARP_SPRITES + 4 * 16; s += 16) {
        charge(0x017532, 90);
        wr16(s + 8, 0);
        wr16(s + 10, 0x180);
        wr16(s + 12, 0x180);
        wr16(s + 14, 0);
    }
    charge(0x017550, 4 + 42);
    uint32_t list = warp_list(0x017560);
    if (list) {
        charge(0x017578, -2 + 16);
        uint32_t count = rd16(list);
        for (uint32_t i = 0; i < count; i++) {
            uint32_t s = WARP_SPRITES + 16 * i;
            charge(0x017580, 90);
            wr16(s + 8, 1);
            wr16(s + 10, rd16(list + 2 + 4 * i));
            wr16(s + 12, rd16(list + 4 + 4 * i));
            wr16(s + 14, 0x340);
        }
    }
    charge(0x01759E, (list ? 4 : 0) + 52);
}

/* $175A4: where the door at pos leads, or pos if there's none within 8 of it.
   x is in the high word. The original takes and returns it in D7. */
uint32_t warp_find(uint32_t pos)
{
    int16_t x = (int16_t)(pos >> 16);
    charge(0x0175A4, 106);
    uint32_t list = warp_list(0x0175C0);
    unsigned extra = 0;
    if (list) {
        charge(0x0175D8, -2 + 4);
        uint16_t count = rd16(list);
        extra = 4;
        for (uint32_t door = list + 2; count--; door += 4) {
            int16_t at = (int16_t)rd16(door);
            charge(0x0175DA, 30);
            if (x >= at - 8) {
                charge(0x0175E4, -2 + 22);
                if (x <= at + 8) {
                    charge(0x0175EC, -2 + 22);
                    if ((uint16_t)pos == rd16(door + 2)) {
                        charge(0x0175F2, -2 + 20);
                        /* the pair's other one */
                        charge(count & 1 ? 0x0175F8 : 0x017608, count & 1 ? -2 + 50 : 50);
                        pos = rd32(count & 1 ? door + 4 : door - 4);
                        extra = 0;
                        break;
                    }
                }
            }
            charge(0x017618, 26);
        }
    }
    charge(0x017622, extra + 68);
    return pos;
}

/* $7FAE: a round's own sprites off: the ladders, the movers and the warp doors. */
void round_sprites_clear(void)
{
    static const struct {
        uint32_t blk, a, n;
        unsigned next_c;
    } Clear[3] = {{0x007FBC, LADDER_SPRITES, 24, 20},
                  {0x007FDE, MOVER_SPRITES, 4, 20},
                  {0x008000, WARP_SPRITES, 4, 44}};
    charge(0x007FAE, 44);
    for (int k = 0; k < 3; k++) {
        for (uint32_t i = 0; i < 16 * Clear[k].n; i += 4) {
            if (i % 16 == 0)
                charge(Clear[k].blk, 118);
            wr32(Clear[k].a + i, 0);
        }
        charge(Clear[k].blk + 0x18, 4 + Clear[k].next_c);
    }
}

/* Three kinds of decoration that move by themselves, two of each at most, on
   the same two sprites: no round has more than one kind. */

/* $177B8, $17A7A, $17E26: none yet. Each one's state is words long. */
static void movers_init(uint32_t entry, uint32_t state, unsigned words, bool below)
{
    charge(entry, 72);
    for (uint32_t s = MOVER_SPRITES; s < MOVER_SPRITES + 32; s += 16) {
        charge(entry + 0x14, below ? 148 : 100);
        for (uint32_t i = 0; i < 16; i += 4)
            wr32(s + i, 0);
        if (below) {
            wr32(s + 0x28, 0);
            wr32(s + 0x2C, 0);
        }
        uint32_t next = entry + (below ? 0x2E : 0x26);
        for (unsigned w = 0; w < words; w++, state += 2) {
            charge(next, 22);
            wr16(state, 0);
        }
        charge(next + 6, 4 + 26);
    }
    charge(entry + (below ? 0x3E : 0x36), 4 + 60);
}

void risers_init(void) { movers_init(0x0177B8, RISERS, 18, false); }
void drifters_init(void) { movers_init(0x017A7A, DRIFTERS, 25, false); }
void bobbers_init(void) { movers_init(0x017E26, BOBBERS, 16, true); }

/* The round's list of a kind of mover, or 0 if it has none. Blocks from blk. */
static uint32_t movers_list(uint32_t blk, uint32_t episode1, uint32_t episode2)
{
    charge(blk, 2 + 42);
    uint32_t list = by_episode(blk + 0x10, episode1, episode2);
    charge(blk + 0x16, 26);
    if (rd16(ROUND) & 0x8000)
        return 0;
    charge(blk + 0x20, 2 + 46);
    list = of_round(list);
    return rd16(list) & 0x8000 ? 0 : list;
}

/* The next tile of a mover's animation, which a negative one sends back to its
   start: the number, then the flip in its top bits. Blocks from blk. */
static void mover_animate(uint32_t blk, uint32_t frames, uint32_t frame, uint32_t sprite)
{
    uint16_t tile = rd16(frames + 2u * rd16(frame));
    if (tile & 0x8000) {
        charge(blk, -2 + 34);
        wr16(frame, 0);
        tile = rd16(frames);
    }
    charge(blk + 0x0A, 94);
    wr16(sprite + 14, tile & 0xFFF);
    wr16(sprite + 8, (uint16_t)((rd16(sprite + 8) & ~0x40u) | (tile & 0xF000) >> 8));
}

/* A mover's sprite, kept in its state too. */
static void mover_keep(uint32_t state, uint32_t sprite)
{
    for (uint32_t i = 8; i < 16; i += 2)
        wr16(state + i, rd16(sprite + i));
}

/* $177F4, once a tick: the bubbles that rise from the bottom of the screen in
   rounds 5, 7 and 10, at one of three speeds and in its colours. */
void risers_step(void)
{
    charge(0x0177F4, 96);
    unsigned extra = 4;
    for (uint32_t n = 0; n < 2; n++) {
        uint32_t a = RISERS + 0x24 * n, s = MOVER_SPRITES + 16 * n;
        charge(0x017808, 22);
        if (!rd16(a + 0x10)) {
            uint32_t list = movers_list(0x017810, 0x017934, 0x0179C2);
            if (!list) {
                extra = 0;
                break;
            }
            charge(0x01783C, 2 + 44);
            wr16(a + 0x10, 1);
            uint32_t speed = 0x017A50 + 8u * game_random(3);
            charge(0x01784C, 186);
            wr32(a + 0x12, rd32(speed));
            wr32(a + 0x16, rd32(speed + 4));
            wr32(a + 0x1E, 0x10000);
            wr16(a, 0x8081);
            wr16(s + 8, 1);
            wr16(s + 10, rd16(list + 2 * (1 - n)));
            wr16(s + 12, 0x110);
        }
        charge(0x017882, 62);
        wr32(a + 0x1A, rd32(a + 0x1A) + rd32(a + 0x16));
        uint16_t up = rd16(a + 0x1A);
        if (up) {
            charge(0x017890, -2 + 58);
            wr16(a + 0x1A, 0);
            wr16(s + 12, (uint16_t)(rd16(s + 12) - up));
            if ((int16_t)rd16(s + 12) <= 0x4D) {
                charge(0x0178A0, -2 + 12);
                wr16(a, 0);
            }
            charge(0x0178A2, 26);
            if ((int16_t)rd16(s + 12) <= -16) { /* gone: another next tick */
                charge(0x0178AA, -2 + 8);
                for (uint32_t i = 0; i < 0x24; i += 2) {
                    charge(0x0178AE, 22);
                    wr16(a + i, 0);
                }
                charge(0x0178B4, 4 + 10);
                extra = 0;
                break;
            }
        }
        charge(0x0178B8, 54);
        wr32(a + 0x1E, rd32(a + 0x1E) + 0x51E);
        if (rd16(a + 0x1E)) {
            charge(0x0178C6, -2 + 92);
            wr16(a + 0x1E, 0);
            add16(a + 0x22, 1);
            mover_animate(0x0178DE, rd32(a + 0x12), a + 0x22, s);
        }
        charge(0x017906, 122);
        mover_keep(a, s);
    }
    charge(0x01792E, extra + 84);
}

/* $17AB6, once a tick: movers across the screen, which no round has. The
   original's code for one is left out. */
void drifters_step(void)
{
    charge(0x017AB6, 96);
    charge(0x017ACA, 22);
    movers_list(0x017AD2, 0x017C02, 0x017C84);
    charge(0x017BFC, 84);
}

/* $17E6A, once a tick: the clouds that bob up and down on a sine in rounds
   25, 28, 29 and 30, each over a sprite that stays. */
void bobbers_step(void)
{
    charge(0x017E6A, 96);
    unsigned extra = 4;
    for (uint32_t n = 0; n < 2; n++) {
        uint32_t a = BOBBERS + 0x20 * n, s = MOVER_SPRITES + 16 * n;
        charge(0x017E7E, 22);
        if (!rd16(a + 0x10)) {
            uint32_t list = movers_list(0x017E86, 0x017FE0, 0x01807A);
            if (!list) {
                extra = 0;
                break;
            }
            charge(0x017EB2, 2 + 246);
            wr16(a + 0x10, 1);
            wr16(s + 10, rd16(list + 4 * (1 - n)));
            wr16(s + 12, rd16(list + 4 * (1 - n) + 2));
            wr16(a + 0x12, 0);
            wr16(a + 0x1C, 0);
            wr32(a + 0x18, 0x10000);
            wr16(a, 0x8081);
            wr16(s + 8, 1);
            wr16(s + 0x28, 1);
            wr16(s + 0x2A, rd16(s + 10));
            wr16(s + 0x2C, (uint16_t)(rd16(s + 12) - 0x18));
            wr16(s + 0x2E, 0x388);
        }
        /* the angle, 256 to the circle, in the cosine table at $2F10 */
        charge(0x017F02, 98);
        uint16_t angle = rd16(a + 0x12) & 0xFF, i = (uint16_t)(angle - 0x40);
        if (angle < 0x40) {
            charge(0x017F22, -2 + 4);
            i = 0x40 - angle;
        }
        charge(0x017F24, 18);
        if (angle >= 0xC0) {
            charge(0x017F2A, -2 + 16);
            i = 0x100 - i;
        }
        charge(0x017F32, 170);
        int32_t v = (int32_t)rd32(0x002F10 + 4u * i) >> 1; /* and by 1 + 1/4 - 1/16 */
        v = v + (v >> 2) - (v >> 4);
        wr32(a + 0x14, rd32(a + 0x14) - (uint32_t)v);
        uint16_t down = rd16(a + 0x14);
        if (down) {
            charge(0x017F54, -2 + 32);
            wr16(a + 0x14, 0);
            add16(s + 12, down);
        }
        charge(0x017F5C, 54);
        wr32(a + 0x18, rd32(a + 0x18) + 0x10000);
        if (rd16(a + 0x18)) {
            charge(0x017F6A, -2 + 88);
            wr16(a + 0x18, 0);
            add16(a + 0x1C, 1);
            mover_animate(0x017F84, 0x018114, a + 0x1C, s);
        }
        charge(0x017FAC, 142);
        mover_keep(a, s);
        add16(a + 0x12, 1);
    }
    charge(0x017FDA, extra + 84);
}
