/* A game, from the start screen to the game over. Charges as in game.c.
   The version flags are as attract.c has them. */
#include "actors.h"
#include "game.h"

/* cols columns of rows tiles into layer 3 at dst, down each in turn, from src, or
   cleared without one. The outer loop's head is at blk. */
static void tile_columns(uint32_t blk, uint32_t dst, unsigned cols, unsigned rows, uint32_t src)
{
    for (uint32_t c = 0; c < cols; c++) {
        charge(blk, 12);
        for (uint32_t r = 0; r < rows; r++) {
            charge(blk + 6, 38);
            wr16(dst + 2 * c + 0x40 * r, src ? rd16(src + 2 * (rows * c + r)) : 0);
        }
        charge(blk + 0x12, 4 + 26);
    }
}

/* $29D2, once a tick of the start screen: three inputs choose the other episode, and
   put its number on the title. */
void episode_select(void)
{
    charge(0x0029D2, 30);
    bool two = rd16(EPISODE_SELECT) == 2;
    uint32_t blk = two ? 0x002A70 : 0x0029DE;
    charge(blk, (two ? 0 : 2) + 42);
    charge(blk + 0x10, -2 + 12);
    charge(blk + 0x16, 18);
    match_input_code(two ? 0x002B7E : 0x002B84);
    charge(blk + 0x1A, 34);
    if (rd16(INPUT_CODE_STEP) >= 3) {
        charge(blk + 0x28, 2 + 98);
        charge(blk + 0x40, -2 + 46);
        charge(blk + 0x52, -2 + 20);
        charge(blk + 0x5C, 8);
        tile_columns(blk + 0x60, 0x09821A, 2, 16, two ? 0x002910 : 0x002950);
        charge(blk + 0x7C, 4 + (two ? 92 : 102));
        wr16(EPISODE_SELECT, two ? 1 : 2);
        wr16(INPUT_CODE_STEP, 0);
    }
    charge(0x002AFE, 16);
}

/* The game's scenes, by where the original has them. Each returns the next, and
   game_session runs them until one it doesn't have. */
#define GAME_START 0x003D06u
#define ROUND_START 0x004166u
#define ROUND_LOOP 0x004382u
#define ROUND_OVER 0x0044D2u
#define FLOWERS_START 0x005398u
#define FLOWERS_LOOP 0x00550Au /* unnamed in symbols.txt: $5502, before it, is part of its loop */
#define ALL_OUT 0x007514u
/* and still on the original: */
#define STORY_SCENES 0x004506u /* those between the rounds, and the ending */
#define SPECIAL_START 0x0047E0u
#define SPECIAL_LOOP 0x004E2Cu
#define EXTRA_P1 0x005818u /* extra_bonus_p1 and p2, with all five letters */
#define EXTRA_P2 0x006694u

#define OTHER_EPISODE 0x0F3044u   /* 1: not the default one, so it goes on to the other */
#define SPECIALS_DONE 0x0F3066u   /* a bit for each special round there has been */
#define FLOWERS_TIMES 0x0F3074u   /* how often the last flower was picked... */
#define FLOWERS_SECONDS 0x0F3076u /* ...and what's left of what that brings */
#define FLOWERS_TICKS 0x0F3078u
#define SECOND_WARNED 0x0F307Au
#define COUNTDOWN 0x0F307Cu /* of the seconds to go on in */
#define ROUND_MUSIC 0x0F408Au
#define MUSIC_WAS 0x0F408Cu
#define PALETTE_WAS 0x0F347Eu /* both of the game's own copies of the palette */
#define PALETTE_WAS_OUT 0x0F3C7Eu
#define SIDE_DIGITS 0x0983DCu /* two by two tiles, in layer 3 */

static bool lives(uint32_t p) { return rd16(player(p) + P_LIVES); }
static bool all_letters(uint32_t p) { return (rd16(EXTRA_LETTERS + 2 * p) & 0x1F) == 0x1F; }

static void clear_layers(uint32_t blk)
{
    charge(blk, 20);
    clear_scroll1();
    charge(blk + 0x06, 20);
    clear_scroll2();
    charge(blk + 0x0C, 20);
    clear_scroll3();
}

/* Who's done and the enemies' counts, at a round's end. */
static void clear_counts(void)
{
    wr16(PLAYERS_DONE, 0);
    wr16(ENEMY_COUNT, 0);
    wr16(ENEMIES_LEFT, 0);
    wr16(ENEMIES_GONE, 0);
}

/* What each loop starts with. */
static void next_frame(uint32_t blk)
{
    charge(blk, 20);
    wait_vblank();
    charge(blk + 6, 20);
    sound_update();
}

/* The four digits' tiles of a number at SIDE_DIGITS, down each column. */
static void side_digits(uint32_t src, uint16_t colour)
{
    for (uint32_t i = 0; i < 4; i++)
        wr16(SIDE_DIGITS + 2 * (i >> 1) + 0x40 * (i & 1), rd16(src + 2 * i) | colour);
}

/* $7B38: HURRY and the seconds left, or spaces over them for less than 0. */
static void draw_hurry(int left)
{
    charge(0x007B38, 74);
    if (left < 0)
        charge(0x007B46, -2 + 12);
    charge(0x007B4C, 72);
    draw_text_at(left < 0 ? 0x007BC6 : 0x007BAA);
    charge(0x007B5C, 316);
    side_digits((uint32_t)(0x007BEA + 8 * left), 0xA000);
}

/* cols columns of rows tiles from src, each down layer 3 from dst. */
static void draw_words(uint32_t blk, uint32_t dst, unsigned cols, unsigned rows, uint32_t src)
{
    for (uint32_t c = 0; c < cols; c++) {
        charge(blk, 24);
        for (uint32_t r = 0; r < rows; r++, src += 2) {
            charge(blk + 8, 38);
            wr16(dst + 2 * c + 0x40 * r, rd16(src));
        }
        charge(blk + 0x14, 4 + 46);
    }
}

/* $7C3A: CONTINUE, its countdown and the credits. */
static void draw_continue(void)
{
    charge(0x007C3A, 32);
    draw_words(0x007C4A, 0x0982D4, 2, 10, 0x007CCE);
    charge(0x007C6C, 4 + 248);
    side_digits(0x007CF6 + 8u * rd16(COUNTDOWN), 0);
    draw_text_at(0x0079A6);
    charge(0x007CB8, 88);
    draw_number_at(0x0079BA);
    charge(0x007CCC, 16);
}

/* $7D46: GAME OVER. */
static void draw_game_over(void)
{
    charge(0x007D46, 80);
    draw_words(0x007D5A, 0x098254, 4, 14, 0x007DB4);
    charge(0x007D7C, 4 + 10);
    charge(0x007D90, 68);
}

/* $3D06: the title again, with either START to play and a code for the episode. Then
   the episode's story. */
static uint32_t game_start(void)
{
    static const uint32_t Scroll[3] = {VREG_SCROLL1, VREG_SCROLL2, VREG_SCROLL3};
    charge(0x003D06, 200);
    for (int i = 0; i < 3; i++) {
        wr32(Scroll[i], 0);
        wr16(Scroll[i] + 4, i == 2 ? 0x13 : 3);
    }
    clear_scroll1();
    charge(0x003D54, 20);
    clear_scroll2();
    charge(0x003D5A, 20);
    clear_scroll3();
    charge(0x003D60, 20);
    clear_sprites();
    charge(0x003D66, 20);
    player1_clear();
    charge(0x003D6C, 20);
    player2_clear();
    charge(0x003D72, 26);
    charge(0x003D7A, -2 + 30);
    bool one = rd16(EPISODE) == 1;
    charge(one ? 0x003D84 : 0x003DA4, (one ? -2 : 0) + 80);
    draw_map16(one ? 0x04A1BA : 0x04A3BA, SCROLL1_RAM, 0xC00);
    charge(one ? 0x003D9C : 0x003DBC, one ? 26 : 16);
    charge(0x003DC2, 70);
    charge(0x003DE0, 26);
    charge(0x003DE8, -2 + 30);
    charge(0x003DF6, 20);
    draw_map32(0x0491BA, SCROLL3_RAM, 0);
    charge(0x003DFC, 46);
    uint32_t blk = one ? 0x003E0C : 0x003E6C;
    charge(blk, (one ? -2 : 0) + 102);
    charge(blk + 0x1A, -2 + 50);
    charge(blk + 0x2E, -2 + 24);
    charge(blk + 0x3A, 8);
    tile_columns(blk + 0x3E, 0x09821A, 2, 16, one ? 0x002910 : 0x002950);
    charge(blk + 0x5A, 4 + (one ? 62 : 52));
    charge(0x003ECA, 60);
    tile_columns(0x003ED8, 0x09812C, 5, 24, 0);
    charge(0x003EF4, 4 + 74);
    charge(0x003F02, -2 + 26);
    charge(0x003F0A, -2 + 60);
    tile_columns(0x003F18, 0x098284, 3, 12, 0);
    charge(0x003F34, 4 + 44);
    charge(0x003F38, 74);
    queue_palette(0, 0x01DEE6);
    wr16(PALETTE_CYCLE, 1);

    uint32_t p = 0;
    for (uint16_t ticks = 0;; charge(0x003F80, -2 + 10)) {
        next_frame(0x003F54);
        charge(0x003F60, 18);
        draw_credits(ticks);
        charge(0x003F64, 20);
        episode_select();
        charge(0x003F6A, 34);
        ticks++;
        if (mem[SYSTEM_HELD + 1] & 1)
            break;
        charge(0x003F76, -2 + 30);
        if (mem[SYSTEM_HELD + 1] & 2) {
            p = 1;
            break;
        }
    }
    blk = p ? 0x003FE8 : 0x003F82;
    charge(blk, 84);
    wr16(DROP_TURNS + 2 * p, 0);
    wr16(DROP_TURNS + 4 + 2 * p, 0);
    bookkeeping_call(1);
    charge(blk + 0x1A, 64);
    bookkeeping_call(p ? 14 : 11);
    charge(blk + 0x2C, 64);
    bookkeeping_call(p ? 15 : 12);
    charge(blk + 0x3E, 68);
    wr16(HISCORE_PLAYERS, rd16(HISCORE_PLAYERS) | (uint16_t)(p + 1));
    if (p)
        player2_init();
    else
        player1_init();
    charge(blk + 0x52, p ? 46 : 56);
    credits_take();

    charge(0x00404C, 42);
    unsigned extra = 0;
    if (rd16(EPISODE_SELECT) != rd16(EPISODE)) {
        charge(0x00405A, -2 + 48);
        wr16(EPISODE, rd16(EPISODE_SELECT));
        wr16(OTHER_EPISODE, 1);
    }
    charge(0x00406C, 252);
    wr16(PALETTE_CYCLE, 0);
    wr32(P1_SCORE, 0);
    wr32(P2_SCORE, 0);
    wr32(PLAYER_ROUND, 0);
    wr16(HISCORE_STEP, 0);
    wr32(HISCORE_BEST, 0);
    wr32(HISCORE_BEST + 4, 0);
    wr16(HISCORE_ROUND, 0); /* the original clears it twice, and never player 2's */
    clear_scroll1();
    charge(0x0040AE, 20);
    clear_scroll2();
    charge(0x0040B4, 20);
    clear_scroll3();
    charge(0x0040BA, 20);
    sound_reset();
    charge(0x0040C0, 30);
    one = rd16(EPISODE) == 1;
    blk = one ? 0x0040CA : 0x0040F6;
    charge(blk, (one ? -2 : 0) + 48);
    wr16(SOUND_REQUEST, one ? 1 : 0x19);
    story_step(one ? 1 : 6, true);
    bool done;
    do {
        next_frame(blk + 0x12);
        charge(blk + 0x1E, 24);
        done = story_step(one ? 1 : 6, false);
        charge(blk + 0x26, 14);
    } while (!done);
    if (one)
        charge(0x0040F4, -2 + 10);
    else
        extra = (unsigned)-2;
    charge(0x004120, extra + 20);
    palette_load_banks();
    clear_layers(0x004126);
    charge(0x004138, 78);
    wr16(ROUND, 0);
    wr16(ROUND_BCD, 0);
    wr16(SPECIALS_DONE, 0);
    high_score_load();
    charge(0x00414E, 18);
    high_name_load();
    charge(0x004152, 56);
    wr32(MAP1, SCROLL1_RAM);
    wr32(MAP1 + 4, SCROLL1_RAM + 0x10);
    return ROUND_START;
}

/* The round's music, if it isn't on already: it changes after each stretch of rounds.
   From blk, 42 bytes a stretch. */
static void round_music(void)
{
    static const struct {
        uint16_t last, code;
    } Music[2][4] = {{{2, 0x14}, {9, 7}, {19, 8}, {31, 0x15}},
                     {{2, 0x16}, {12, 9}, {23, 6}, {31, 0x15}}};
    bool one = rd16(EPISODE) == 1;
    uint32_t blk = one ? 0x00421A : 0x0042D0;
    charge(0x00420E, 30);
    int16_t round = (int16_t)rd16(ROUND);
    for (int i = 0; i < 4; i++) {
        uint32_t far = i ? 0 : 2; /* the first one's beq is a word longer */
        charge(blk, (one && !i ? 2 : 0) + 30);
        if (round <= Music[!one][i].last) {
            uint16_t code = Music[!one][i].code;
            charge(blk + 0x0A, -2 + 30);
            if (rd16(SOUND_MUSIC) != code) {
                charge(blk + 0x14 + far, (i ? -2 : 2) + 20);
                sound_reset();
                charge(blk + 0x1A + far, 40);
                wr16(SOUND_REQUEST, code);
                sound_update();
                charge(blk + 0x28 + far, 10);
            }
            break;
        }
        blk += i ? 0x2A : 0x2E;
    }
    if (one)
        charge(0x0042CC, 10);
}

/* $4166: the next round, scrolled in. */
static uint32_t round_start(void)
{
    charge(0x004166, 84);
    add16(ROUND, 1);
    uint16_t bcd = rd16(ROUND_BCD);
    wr16(ROUND_BCD, (uint16_t)((bcd & 0xFF00) | abcd(1, bcd)));
    draw_scene();
    charge(0x004182, 36);
    uint16_t on = rd16(PLAYERS_ON);
    if (on & 1) {
        charge(0x00418E, -2 + 20);
        player1_init();
    }
    charge(0x004194, 20);
    if (on & 2) {
        charge(0x00419A, -2 + 20);
        player2_init();
    }
    charge(0x0041A0, 28);
    round_scroll_in(true);
    charge(0x0041AA, 20);
    objects_init();
    bool done;
    do {
        next_frame(0x0041B0);
        charge(0x0041BC, 20);
        done = round_scroll_in(false);
        charge(0x0041C2, 14);
    } while (!done);
    charge(0x0041C6, -2 + 68);
    wr16(ROUND_SECONDS, 0);
    wr16(ROUND_TICKS, 0);
    wr16(ROUND_SECONDS_BCD, 0);
    enemies_init();
    charge(0x0041D8, 120);
    wr16(FLOWERS_DONE, 0);
    wr16(ENEMIES_TURN, 0);
    wr16(LATE_ENEMIES, 0);
    wr16(LADDERS_STATE, 0);
    wr16(PLAYERS_DONE, 0);
    warps_init();
    charge(0x0041FC, 20);
    risers_init();
    charge(0x004202, 20);
    drifters_init();
    charge(0x004208, 20);
    bobbers_init();
    round_music();
    return ROUND_LOOP;
}

/* What a tick does with the round, in four copies: from the high score on. Some of the
   objects' and the enemies' own steps are still on the original, at the original's
   depth. */
static void round_parts(uint32_t blk)
{
    charge(blk, 18);
    draw_high_score();
    charge(blk + 0x04, 18);
    draw_scene();
    charge(blk + 0x08, 20);
    push_return(blk + 0x0E);
    players_step();
    pop_return();
    charge(blk + 0x0E, 20);
    push_return(blk + 0x14);
    objects_step();
    pop_return();
    charge(blk + 0x14, 20);
    push_return(blk + 0x1A);
    enemies_step();
    pop_return();
    charge(blk + 0x1A, 20);
    push_return(blk + 0x20);
    collisions_step();
    pop_return();
    charge(blk + 0x20, 18);
    ladders_step();
    charge(blk + 0x24, 20);
    risers_step();
    charge(blk + 0x2A, 20);
    drifters_step();
    charge(blk + 0x30, 20);
    bobbers_step();
}

static void round_tick(uint32_t blk)
{
    next_frame(blk);
    round_parts(blk + 0x0C);
}

/* The round's clock, and from 55 seconds the last five counted down. */
static void round_clock(void)
{
    charge(0x0043C4, 50);
    add16(ROUND_TICKS, 1);
    if ((int16_t)rd16(ROUND_TICKS) >= 60) {
        charge(0x0043D4, -2 + 60);
        add16(ROUND_SECONDS, 1);
        uint16_t bcd = rd16(ROUND_SECONDS_BCD);
        bcd = (uint16_t)((bcd & 0xFF00) | abcd(1, bcd));
        if (!bcd) { /* after 99 comes 10 */
            charge(0x0043E8, -2 + 34);
            bcd = 0x10;
        }
        charge(0x0043EE, 36);
        wr16(ROUND_SECONDS_BCD, bcd);
        wr16(ROUND_TICKS, 0);
    }
    charge(0x0043FA, 30);
    int16_t seconds = (int16_t)rd16(ROUND_SECONDS);
    if (seconds < 55)
        return;
    charge(0x004404, -2 + 30);
    if (seconds <= 60) {
        charge(0x00440E, -2 + 42);
        if (rd16(ROUND_SECONDS) != rd16(SECOND_WARNED)) {
            charge(0x00441C, -2 + 36);
            wr16(SECOND_WARNED, (uint16_t)seconds);
            wr16(SOUND_REQUEST, 0x33D);
        }
        charge(0x00442A, 42);
        draw_hurry(60 - seconds);
        charge(0x004438, 10);
        return;
    }
    charge(0x00443A, 30);
    if (seconds == 61) {
        charge(0x004444, -2 + 26);
        draw_hurry(-1);
    }
}

/* $4382: a tick of the round. */
static uint32_t round_loop(void)
{
    round_tick(0x004382);
    round_clock();
    charge(0x00444C, 38);
    bool cleared = rd16(player(0) + P_CLEARED) & 0x8000;
    if (!cleared) {
        charge(0x00445A, -2 + 38);
        cleared = rd16(player(1) + P_CLEARED) & 0x8000;
    }
    bool late = !cleared;
    unsigned extra = 0;
    if (cleared) { /* they dance, and it's over once each has */
        charge(0x00446A, 26);
        draw_hurry(-1);
        charge(0x004472, 62);
        wr16(ROUND_SECONDS, 0);
        if (rd16(PLAYERS_ON) | rd16(PLAYERS_DONE)) {
            charge(0x00448A, 2 + 42);
            if (rd16(PLAYERS_ON) == rd16(PLAYERS_DONE))
                return ROUND_OVER;
            late = true;
            extra = (unsigned)-2;
        }
    } else
        charge(0x004468, -2 + 10);
    if (late) {
        charge(0x004498, extra + 26);
        if (rd16(LATE_ENEMIES)) {
            charge(0x0044A2, 2 + 20);
            wr16(FLOWERS_DONE, 0);
        }
    }
    charge(0x0044A8, 26);
    if (rd16(FLOWERS_DONE))
        return FLOWERS_START;
    charge(0x0044B2, 2 + 34);
    if (lives(0))
        return ROUND_LOOP;
    charge(0x0044C0, 2 + 34);
    if (lives(1))
        return ROUND_LOOP;
    charge(0x0044CE, 2 + 10);
    return ALL_OUT;
}

/* The special rounds: one before the end of each stretch of rounds, from the score that
   brings it on early, or after the stretch's last. */
static const struct {
    int32_t score;
    int16_t first, last;
} Special[2][3] = {{{0x30000, 3, 7}, {0x40000, 8, 17}, {0x60000, 18, 27}},
                   {{0x30000, 3, 10}, {0x60000, 11, 15}, {0x80000, 16, 27}}};

/* Whether a scene of the story comes after a round. */
static bool story_due(bool one, int16_t round)
{
    if (round == 2 || round == 31)
        return true;
    return one ? round == 9 : round == 7 || round == 12 || round == 23;
}

static bool special_reached(bool one, int i, int16_t round)
{
    int32_t score = Special[!one][i].score;
    if ((int32_t)rd32(P1_SCORE) >= score || (int32_t)rd32(P2_SCORE) >= score)
        return round >= Special[!one][i].first && round <= Special[!one][i].last;
    return round == Special[!one][i].last;
}

static bool special_due(bool one, int16_t round)
{
    for (int i = 0; i < 3; i++)
        if (special_reached(one, i, round) && !(rd16(SPECIALS_DONE) >> (i + 1) & 1))
            return true;
    return false;
}

/* $44D2: the round's over. What comes before the next, if anything does, is on the
   original from its first test on, so nothing is charged for that here. */
static uint32_t round_over(void)
{
    charge(0x0044D2, 18);
    round_sprites_clear();
    charge(0x0044D6, 20);
    enemies_clear();
    charge(0x0044DC, 20);
    risers_init();
    charge(0x0044E2, 20);
    drifters_init();
    charge(0x0044E8, 20);
    bobbers_init();
    charge(0x0044EE, 80);
    clear_counts();

    bool one = rd16(EPISODE) == 1;
    int16_t round = (int16_t)rd16(ROUND);
    if (story_due(one, round))
        return STORY_SCENES;
    static const uint16_t Tests[2][6] = {{0x4512, 0x4532, 0x4552, 0x4572},
                                         {0x45AC, 0x45CE, 0x45F0, 0x4610, 0x4630, 0x4650}};
    charge(STORY_SCENES, 30);
    for (int i = 0; i < 6 && Tests[!one][i]; i++)
        charge(Tests[!one][i], (one && !i ? 2 : 0) + 30);
    charge(0x00468A, 26);
    if (rd16(OTHER_EPISODE)) {
        charge(0x004694, 2 + 30);
        charge(0x0046BE, 30);
    }

    if (special_due(one, round))
        return SPECIAL_START;
    charge(SPECIAL_START, 30);
    unsigned extra = one ? 2 : 0;
    for (int i = 0; i < 3; i++) {
        uint32_t blk = (one ? 0x0047EC + 0x64u * i : 0x00494E + 0x68u * i);
        int32_t score = Special[!one][i].score;
        charge(blk, extra + 38);
        extra = 0;
        bool there = (int32_t)rd32(P1_SCORE) >= score;
        if (!there) {
            charge(blk + 0x0C, -2 + 38);
            there = (int32_t)rd32(P2_SCORE) >= score;
        }
        if (!there) {
            charge(blk + 0x18, -2 + 30);
            if (round != Special[!one][i].last)
                continue;
            charge(blk + 0x22, -2 + 10);
        } else {
            charge(blk + 0x24, 30);
            if (round < Special[!one][i].first)
                continue;
            charge(blk + 0x2E, -2 + 30);
            if (round > Special[!one][i].last)
                continue;
            extra = (unsigned)-2;
        }
        charge(blk + 0x38, extra + (one ? 40 : 48)); /* there has been one */
        extra = 0;
    }
    charge(one ? 0x004916 : 0x004A84, 30);
    charge(one ? 0x004946 : 0x004AB8, 10);
    charge(0x004AC0, 30);
    charge(0x004AE2, 10);
    return ROUND_START;
}

static void music_back(uint32_t was)
{
    wr16(SOUND_MUSIC, rd16(was));
    wr16(SOUND_REQUEST, rd16(SOUND_MUSIC));
}

static void save_colours(uint32_t blk, uint32_t dst, uint32_t n)
{
    for (uint32_t i = 0; i < 2 * n; i += 2) {
        charge(blk, 22);
        wr16(dst + i, rd16(PALETTE_RAM + i));
    }
}

/* Fades the first two banks back up to what save_colours kept at src. */
static void fade_back(uint16_t passes, uint32_t src)
{
    wr16(FADE_PASSES, passes);
    wr32(FADE_TO, src);
    wr32(FADE_TO + 4, src + 0x200);
    wr16(FADE_ON, 1);
}

/* $5398: the last flower picked. The screen fades out for a moment, and the enemies
   turn into what TURNED says, for a while that's shorter every time. */
static uint32_t flowers_start(void)
{
    charge(FLOWERS_START, 26);
    if (rd16(FLOWERS_DONE) & 0x8000)
        return FLOWERS_LOOP;
    charge(0x0053A2, 2 + 100);
    wr16(ROUND_MUSIC, rd16(SOUND_MUSIC));
    wr16(SOUND_REQUEST, 0xFF);
    wr16(FLOWERS_DONE, 0xFFFF);
    save_colours(0x0053CC, PALETTE_WAS, 0x400);
    charge(0x0053D2, 4 + 20);
    objects_init();
    charge(0x0053D8, 20);
    objects_other();
    charge(0x0053DE, 40);
    wr16(FADE_PASSES, 4);
    wr16(FADE_OUT, 1);
    do {
        next_frame(0x0053EE);
        charge(0x0053FA, 26);
    } while (rd16(FADE_OUT));
    charge(0x005402, -2 + 80);
    draw_map32(0x04ABBA, SCROLL3_RAM, 0x400);
    charge(0x00541A, 24);
    for (int i = 0; i < 60; i++) {
        next_frame(0x005424);
        charge(0x005430, 10);
    }
    charge(0x005434, 4 + 54);
    charge(0x005450, 28);
    queue_palette(3, 0x0485BA);
    for (int i = 0; i < 5; i++) {
        next_frame(0x00545C);
        charge(0x005468, 10);
    }
    charge(0x00546C, 4 + 20);
    clear_scroll3();
    charge(0x005472, 74);
    wr16(ENEMIES_TURN, 1);
    charge(0x005496, 30);
    bool one = rd16(EPISODE) == 1;
    if (!one)
        charge(0x0054A0, -2 + 54);
    charge(0x0054BC, 20);
    queue_palette(3, one ? 0x047DBA : 0x0481BA);
    do {
        next_frame(0x0054C4);
        charge(0x0054D0, 20);
        push_return(0x0054D6);
        enemies_step();
        pop_return();
        charge(0x0054D6, 26);
    } while (rd16(PALETTE_BANKS + 18));
    charge(0x0054DE, -2 + 20);
    shots_clear();
    charge(0x0054E4, 82);
    wr16(SOUND_REQUEST, 0xD);
    wr16(FLOWERS_SECONDS, rd16(0x0057D8 + (uint32_t)(int16_t)(rd16(FLOWERS_TIMES) << 1)));
    charge(0x005502, 20);
    wr16(FLOWERS_TICKS, 60);
    return FLOWERS_LOOP;
}

/* Whether a player who's in has all of EXTRA's letters: returns 1 or 2 for whose, or 0.
   The tests of each are 30 bytes, but the first ones at $5648 have one more branch.
   extra: what's left to charge from the last. */
static unsigned extra_won(uint32_t blk, unsigned *extra)
{
    *extra = 0;
    for (uint32_t p = 0; p < 2; p++) {
        charge(blk, *extra + 34);
        *extra = 0;
        if (lives(p)) {
            charge(blk + 0x0C, -2 + 42);
            if (all_letters(p))
                return p + 1;
            *extra = 2;
            if (blk == 0x005648) {
                charge(0x005666, 2 + 10);
                blk += 4;
            }
        } else if (blk == 0x005648)
            blk += 4;
        blk += 0x1E;
    }
    return 0;
}

/* The round is over with the enemies still turned. */
static uint32_t flowers_round_over(void)
{
    charge(0x005714, 124);
    wr16(SOUND_REQUEST, 0xFF);
    fade_back(4, PALETTE_WAS);
    do {
        round_tick(0x005744);
        charge(0x005786, 26);
    } while (rd16(FADE_ON));
    charge(0x00578E, -2 + 20);
    objects_init();
    charge(0x005794, 20);
    objects_other();
    charge(0x00579A, 206);
    clear_counts();
    wr32(FLOWERS_SECONDS, 0);
    wr16(FLOWERS_DONE, 0);
    add16(FLOWERS_TIMES, 1);
    wr16(ENEMIES_TURN, 0);
    wr16(SOUND_MUSIC, rd16(ROUND_MUSIC));
    return ROUND_OVER;
}

/* $550A: the round with the enemies turned, until the time for that is up. */
static uint32_t flowers_loop(void)
{
    static const uint32_t Extra[2] = {EXTRA_P1, EXTRA_P2};
    unsigned extra, won;
    for (;;) {
        round_tick(FLOWERS_LOOP);
        if ((won = extra_won(0x00554C, &extra)))
            return Extra[won - 1];
        charge(0x005588, extra + 42);
        if (rd16(PLAYERS_ON) | rd16(PLAYERS_DONE)) {
            charge(0x005596, -2 + 42);
            if (rd16(PLAYERS_ON) == rd16(PLAYERS_DONE))
                return flowers_round_over();
            extra = 2;
        } else
            extra = 0;
        charge(0x0055A6, extra + 34);
        extra = 0;
        if (!lives(0)) {
            charge(0x0055B4, 2 + 34);
            if (!lives(1))
                return ALL_OUT;
            extra = 2;
        }
        charge(0x0055C2, extra + 30);
        add16(FLOWERS_TICKS, 0xFFFF);
        if (rd16(FLOWERS_TICKS))
            continue;
        charge(0x0055CC, 2 + 30);
        add16(FLOWERS_SECONDS, 0xFFFF);
        if (!rd16(FLOWERS_SECONDS))
            break;
        charge(0x005502, 20);
        wr16(FLOWERS_TICKS, 60);
    }
    charge(0x0055D6, 2 + 124);
    wr16(SOUND_REQUEST, 0xFF);
    fade_back(4, PALETTE_WAS);
    do {
        round_tick(0x005606);
        if ((won = extra_won(0x005648, &extra)))
            return Extra[won - 1];
        charge(0x005688, extra + 26);
    } while (rd16(FADE_ON));
    charge(0x005692, 2 + 168);
    wr32(FLOWERS_SECONDS, 0);
    wr16(FLOWERS_DONE, 0);
    add16(FLOWERS_TIMES, 1);
    wr16(ENEMIES_TURN, 0xFFFF);
    music_back(ROUND_MUSIC);
    wait_vblank();
    charge(0x0056C8, 20);
    sound_update();
    round_parts(0x0056CE);
    charge(0x005704, 20);
    objects_init();
    charge(0x00570A, 20);
    objects_other();
    charge(0x005710, 10);
    return ROUND_LOOP;
}

/* A credit for a player to go on with, from 0 again. */
static void go_on(uint32_t p)
{
    uint32_t blk = p ? 0x00760E : 0x00759A;
    charge(blk - 6, (p ? 2 : -2) + 20);
    if (p)
        player2_init();
    else
        player1_init();
    charge(blk, 118);
    wr32(P1_SCORE + 4 * p, 0);
    credits_take();
    bookkeeping_call(1);
    charge(blk + 0x26, 64);
    bookkeeping_call(p ? 14 : 11);
    charge(blk + 0x38, 64);
    bookkeeping_call(p ? 15 : 12);
    charge(blk + 0x4A, 64);
    bookkeeping_call(3);
    charge(blk + 0x5C, p ? 20 : 30);
}

/* On with the round where it was. */
static uint32_t went_on(void)
{
    charge(0x00766E, 30);
    if (rd16(SPECIAL_ROUND) != 0x10) {
        charge(0x007678, -2 + 136);
        wr16(FADE_PASSES, 0);
        wr16(FADE_OUT, 0);
        queue_palette(0, PALETTE_WAS_OUT);
        queue_palette(1, PALETTE_WAS_OUT + 0x200);
    }
    charge(0x0076AC, 20);
    wait_vblank();
    charge(0x0076B2, 20);
    clear_scroll3();
    charge(0x0076B8, 26);
    uint32_t next = SPECIAL_LOOP, blk = 0x0076E2;
    int extra = 0;
    if (!rd16(SPECIAL_ROUND)) {
        charge(0x0076C0, -2 + 26);
        next = FLOWERS_LOOP, blk = 0x0076FC;
        if (!rd16(FLOWERS_DONE))
            next = ROUND_LOOP, blk = 0x0076C8, extra = -2;
    }
    charge(blk, (unsigned)(extra + 70));
    music_back(MUSIC_WAS);
    return next;
}

/* The end of the game: nothing left on, then the high scores if there's a new one. */
static void game_end(void)
{
    static const struct {
        uint32_t a, n;
    } Clear[] = {{ROUND, 24},         {PLAYERS_DONE, 10}, {FLOWERS_TIMES, 6}, {COUNTDOWN, 2},
                 {EXTRA_LETTERS, 24}, {PLAYERS_ON, 2},    {ENEMIES_TURN, 4}};
    static const uint32_t Scroll[6] = {0x0F0018, 0x0F001C, 0x0F0020, 0x0F0024, 0x0F0028, 0x0F002C};
    charge(0x0077A6, 20);
    objects_init();
    charge(0x0077AC, 856);
    for (unsigned i = 0; i < sizeof Clear / sizeof *Clear; i++)
        for (uint32_t b = 0; b < Clear[i].n; b += 2)
            wr16(Clear[i].a + b, 0);
    for (int i = 0; i < 6; i++)
        wr16(Scroll[i], 0);
    wr16(SOUND_REQUEST, 0x11);
    wr16(HISCORE_DUE, 1);
    do {
        next_frame(0x0078B8);
        charge(0x0078C4, 20);
        push_return(0x0078CA);
        hiscore_check();
        pop_return();
        charge(0x0078CA, 26);
    } while (rd16(HISCORE_STEP));
    charge(0x0078D2, -2 + 20);
    palette_load_banks();
    clear_layers(0x0078D8);
    charge(0x0078EA, 20);
    clear_sprites();
    charge(0x0078F0, 16);
}

/* $7514: nobody's left in. Ten seconds to go on with a credit, which button 1 hurries
   along, then the game is over: returns 0. */
static uint32_t all_out(void)
{
    charge(ALL_OUT, 74);
    wr16(MUSIC_WAS, rd16(SOUND_MUSIC));
    wr16(SOUND_REQUEST, 0xB);
    draw_hurry(-1);
    charge(0x00752E, 30);
    if (rd16(SPECIAL_ROUND) != 0x10) {
        charge(0x007538, -2 + 32);
        save_colours(0x007548, PALETTE_WAS_OUT, 0x200);
        charge(0x00754E, 4 + 40);
        wr16(FADE_PASSES, 4);
        wr16(FADE_OUT, 1);
    }
    charge(0x00755E, 20);
    wr16(COUNTDOWN, 9);
    unsigned extra;
    do {
        charge(0x007566, 8);
        for (int ticks = 60;;) {
            next_frame(0x00756A);
            charge(0x007576, 18);
            draw_continue();
            charge(0x00757A, 20);
            players_step();
            charge(0x007580, 26);
            if (rd16(CREDITS)) {
                charge(0x00758A, 2 + 30);
                if (mem[SYSTEM_HELD + 1] & 1) {
                    go_on(0);
                    return went_on();
                }
                charge(0x0075FC, 30);
                if (mem[SYSTEM_HELD + 1] & 2) {
                    go_on(1);
                    return went_on();
                }
            }
            extra = 0;
            charge(0x007716, 34);
            if (rd16(P1_PRESSED) & 0x10)
                break;
            charge(0x007722, -2 + 34);
            if (rd16(P2_PRESSED) & 0x10)
                break;
            charge(0x00772E, -2 + 10);
            extra = 4;
            if (!--ticks)
                break;
        }
        charge(0x007732, extra + 30);
        add16(COUNTDOWN, 0xFFFF);
    } while (!(rd16(COUNTDOWN) & 0x8000));

    charge(0x00773C, 2 + 40);
    wr16(SOUND_REQUEST, 0);
    sound_update();
    charge(0x00774A, 40);
    wr16(SOUND_REQUEST, 0xC);
    palette_load_banks();
    clear_layers(0x007758);
    charge(0x00776A, 20);
    clear_sprites();
    charge(0x007770, 18);
    draw_game_over();
    charge(0x007774, 8);
    for (int i = 0; i < 181; i++) {
        next_frame(0x007778);
        charge(0x007784, 10);
    }
    charge(0x007788, 4 + 10);
    game_end();
    return 0;
}

/* $3D06: the game, from its scene at at. Returns 0 at its end, or where the original
   goes on: the story between the rounds, the special rounds and the EXTRA bonuses are
   still there. The hybrid is called again where they lead back. */
uint32_t game_session(uint32_t at)
{
    for (;;) {
        switch (at) {
        case GAME_START:
            at = game_start();
            break;
        case ROUND_START:
            at = round_start();
            break;
        case ROUND_LOOP:
            at = round_loop();
            break;
        case ROUND_OVER:
            at = round_over();
            break;
        case FLOWERS_START:
            at = flowers_start();
            break;
        case FLOWERS_LOOP:
            at = flowers_loop();
            break;
        case ALL_OUT:
            at = all_out();
            break;
        default:
            return at;
        }
    }
}
