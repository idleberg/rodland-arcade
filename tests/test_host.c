/* Either host as it's played: no trace, so the two programs only have each
   other. Needs the romset: 77 (skip) without it. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "actors.h"
#include "chips.h"
#include "game.h"
#include "host.h"
#include "mem.h"
#include "soundprog.h"

#define SOUND_ECHO 0x0F301Eu /* what main last read from $80008 */
#define STACK (SPRITE_TABLE - 0x200)
#define LAST 1740
#define COIN1 0x40
#define START1 0x01
#define DOWN 0x04
#define DSW 0xBFFF
#define FREE_PLAY 0xB8FF

static const uint16_t Dsw[2] = {FREE_PLAY, FREE_PLAY & ~0x10}; /* each episode's */

static romset Rs;
static uint16_t Echo[LAST + 1]; /* by line 240 of each frame */
static long YmSamples, OkiSamples[2];
static int YmLoud, OkiLoud; /* frames where the YM2151 and the first OKI are heard */
static long HoldAt;         /* the frame main puts the sound side in reset at, for good */
static bool Playing;        /* a coin, then START, whose sound is the first OKI's */

static void nothing_held(void)
{
    wr16(IO_SYSTEM, 0xFFFF);
    wr16(IO_P1, 0x00FF); /* as MAME has it */
    wr16(IO_P2, 0xFFFF);
}

static bool heard(const float *samples, int n)
{
    while (n--)
        if (samples[n] != 0)
            return true;
    return false;
}

static void line240(void)
{
    YmSamples += ChipsAudio.ym_len;
    YmLoud += heard(ChipsAudio.ym[0], 2 * ChipsAudio.ym_len);
    OkiLoud += heard(ChipsAudio.oki[0], ChipsAudio.oki_len[0]);
    for (int i = 0; i < 2; i++)
        OkiSamples[i] += ChipsAudio.oki_len[i];
    uint16_t system = 0xFFFF;
    if (Playing && Frame >= 200 && Frame < 208)
        system &= (uint16_t)~COIN1;
    if (Playing && Frame >= 312 && Frame < 318)
        system &= (uint16_t)~START1;
    nothing_held();
    wr16(IO_SYSTEM, system);
    if (Frame == HoldAt)
        screen_flag(0x10, 0);
    Echo[Frame] = rd16(SOUND_ECHO);
}

/* The first demo resets the sound CPU in frame 1726. MAME's main program goes on
   reading the echo from before that, $001A, giving up three times, while the
   sound program clears its RAM. The demo's own $0014 comes back in frame 1733. */
static void test_after_a_sound_reset_the_echo_takes_as_long_as_in_mame(void)
{
    assert(Echo[1727] == 0x001A);
    assert(Echo[1733] == 0x001A);
    assert(Echo[1734] == 0x0014);
}

/* LAST frames of 106,778 main-CPU cycles are 30.966 s. The sound program may be caught up
   to a few samples past the last. */
static void test_every_frame_has_its_audio(void)
{
    assert(YmSamples >= 1693432 && YmSamples < 1693442);
    assert(OkiSamples[0] >= 938352 && OkiSamples[0] < 938358);
    assert(OkiSamples[1] >= 938352 && OkiSamples[1] < 938358);
    assert(YmLoud);
}

/* START from the title, the code for the other episode on the start screen, and START. */
static void choose_episode(void)
{
    static const long Downs[3] = {260, 270, 280};
    uint16_t p1 = 0xFFFF;
    for (int i = 0; i < 3; i++)
        if (Frame >= Downs[i] && Frame < Downs[i] + 4)
            p1 &= (uint16_t)~DOWN;
    bool start = (Frame >= 200 && Frame < 206) || (Frame >= 300 && Frame < 306);
    wr16(IO_SYSTEM, start ? (uint16_t)~START1 : 0xFFFF);
    wr16(IO_P1, p1);
    wr16(IO_P2, 0xFFFF);
}

static void test_the_code_on_the_start_screen_chooses_episode_2(void)
{
    Frontend = choose_episode;
    host_init(&Rs, FREE_PLAY);
    host_run(400);
    assert(rd16(GAME_ACTIVE));
    assert(rd16(EPISODE) == 2);
    assert(rd16(OTHER_EPISODE) == 1);
    assert(rd16(INPUT_CODE_STEP) == 0);
    Frontend = line240;
}

/* With EpisodeBySwitch, as in the two programs that are played. */
static void test_with_the_switch_alone_the_code_does_nothing(void)
{
    EpisodeBySwitch = true;
    for (int e = 0; e < 2; e++) {
        Frontend = choose_episode;
        host_init(&Rs, Dsw[e]);
        host_run(400);
        assert(rd16(GAME_ACTIVE));
        assert(rd16(EPISODE) == e + 1);
        assert(rd16(OTHER_EPISODE) == e); /* there's more after episode 2's ending alone */
    }
    EpisodeBySwitch = false;
    Frontend = line240;
}

static void start_a_game(bool audio)
{
    YmSamples = OkiSamples[0] = OkiSamples[1] = 0;
    YmLoud = OkiLoud = 0;
    Playing = true;
    ChipsRender = audio;
    host_init(&Rs, DSW);
    host_run(400);
}

/* Off, as parity runs it. The dead part of main's stack, which ends at SPRITE_TABLE, keeps
   registers from the run before. */
static void test_with_audio_or_without_both_programs_run_the_same(void)
{
    static uint8_t main_mem[MEM_SIZE], sound_mem[SND_MEM_SIZE];
    start_a_game(true);
    assert(YmSamples && YmLoud && OkiLoud);
    memcpy(main_mem, mem, MEM_SIZE);
    memcpy(sound_mem, snd_mem, SND_MEM_SIZE);
    start_a_game(false);
    assert(!YmSamples);
    memcpy(main_mem + STACK, mem + STACK, SPRITE_TABLE - STACK);
    assert(!memcmp(main_mem, mem, MEM_SIZE));
    assert(!memcmp(sound_mem, snd_mem, SND_MEM_SIZE));
}

static void test_the_chips_are_silent_while_held_in_reset(void)
{
    start_a_game(true); /* START's sound is on by frame 330 */
    int loud = OkiLoud;
    HoldAt = 330;
    start_a_game(true);
    assert(OkiLoud && OkiLoud <= 330 - 312 && OkiLoud < loud);
}

/* A new game or attract, to a frame, with what the shell changes in it or without. */
static void run_with(bool no_slowdown, bool fast_transition, void (*frontend)(void), uint16_t dsw,
                     long last)
{
    NoSlowdown = no_slowdown, FastTransition = fast_transition;
    Playing = ChipsRender = false;
    Frontend = frontend;
    host_init(&Rs, dsw);
    host_run(last);
    NoSlowdown = FastTransition = false;
    Frontend = line240;
}

/* The second demo, but for the tick that sets it up. */
#define ATTRACT_STATE 0x0F2FE6u /* 2 in the demos */
#define ATTRACT_TICKS 0x0F2FE8u /* the state's ticks left */
#define ATTRACT_DEMO 0x0F2FEAu
#define DEMO_TICKS 999
static long DemoFrames;

static void second_demo(void)
{
    uint16_t left = rd16(ATTRACT_TICKS);
    nothing_held();
    DemoFrames += rd16(ATTRACT_STATE) == 2 && rd16(ATTRACT_DEMO) == 1 && left && left <= DEMO_TICKS;
}

/* In MAME these ticks take about 1,440 frames. With no trace, a sound wait before them is a frame
   off, and the demo plays out differently, but it slows down too. */
static void test_without_slowdown_every_tick_is_a_frame(void)
{
    DemoFrames = 0;
    run_with(false, false, second_demo, DSW, 7000);
    assert(DemoFrames > DEMO_TICKS * 5 / 4);
    DemoFrames = 0;
    run_with(true, false, second_demo, DSW, 7000);
    assert(DemoFrames == DEMO_TICKS);
}

/* The first is the one that clears the screen for the title, from frame 1415 on, as in MAME. */
static void test_without_slowdown_nothing_changes_until_a_tick_is_too_long(void)
{
    static uint8_t as_the_original[MEM_SIZE];
    run_with(false, false, nothing_held, DSW, 1415);
    memcpy(as_the_original, mem, MEM_SIZE);
    int64_t clock = Clock;
    run_with(true, false, nothing_held, DSW, 1415);
    memcpy(as_the_original + STACK, mem + STACK, SPRITE_TABLE - STACK);
    assert(!memcmp(as_the_original, mem, MEM_SIZE));
    assert(Clock == clock);
}

/* START until round 1 is on. True once that has gone on for 5 seconds. */
static bool in_round_1(void)
{
    nothing_held();
    if (Frame > 200 && Frame % 64 < 8 && !rd16(PLAYERS_ON))
        wr16(IO_SYSTEM, (uint16_t)~START1);
    return rd16(PLAYERS_ON) && rd16(ROUND) == 1 && rd16(ROUND_SECONDS) == 5;
}

static bool Lettered;     /* player 1 got their letters */
static int Tick, Longest; /* the frames of the tick that is on, and of the longest since then */

/* The last flower of round 1 is picked, and player 1 has all of EXTRA. */
static void all_letters(void)
{
    if (in_round_1() && !Lettered) {
        wr16(FLOWERS_DONE, 1);
        wr16(EXTRA_LETTERS, 0x1F);
        Lettered = true;
    }
    Tick = rd16(VBLANK_FLAG) ? Tick + 1 : 1; /* off while main waits for this line 240 */
    if (Lettered && Tick > Longest)
        Longest = Tick;
}

/* The letters light up one after the other in a single tick, which is all delays. In MAME it takes
   102 frames (12108 to 12209 of episode1). */
static void test_without_slowdown_a_delay_is_as_long_as_before(void)
{
    for (int no_slowdown = 0; no_slowdown < 2; no_slowdown++) {
        Lettered = false, Tick = Longest = 0;
        run_with(no_slowdown, false, all_letters, FREE_PLAY, 2500);
        assert(Lettered && !rd16(EXTRA_LETTERS)); /* the bonus is over */
        assert(Longest == 102);
    }
}

/* The same bonus, with button 1 held for some ticks of its picture. They count from 1, the first
   after FADE_ON shows here. */
#define BUTTON1 0x10
#define PICTURE_TICKS 1101 /* until it gives the life */
#define BACK 215           /* ticks from then on until what comes next is there, but hasn't moved */
typedef struct {
    int from, ticks;
    uint32_t pad; /* IO_P1 or IO_P2 */
} press;
static press Press;
static uint16_t RoundWas; /* the bonus is in this one, for the story that comes after it */
static long Picture;      /* the frame before its first tick */
static int Life;          /* the tick that gives the life */
static uint16_t LivesWere;
static uint8_t After[MEM_SIZE];

static void hold_in_the_bonus(void)
{
    all_letters();
    if (!Lettered)
        return;
    if (!Picture) {
        LivesWere = rd16(player(0) + P_LIVES);
        if (rd16(FADE_ON) != 0xFFFF)
            return;
        Picture = Frame;
        wr16(ROUND, RoundWas);
    }
    assert(!rd16(FADE_ON) || !rd16(FADE_OUT)); /* they share their counters */
    int tick = (int)(Frame - Picture) + 1;     /* the one that comes */
    if (tick >= Press.from && tick < Press.from + Press.ticks)
        wr16(Press.pad, (uint16_t)~BUTTON1);
    if (!Life && rd16(player(0) + P_LIVES) != LivesWere) {
        Life = tick - 1;
        assert(rd16(PART_SPRITES + X) == 0x180); /* what's left of the letters is off the screen */
    }
    if (!Life || tick != Life + BACK)
        return;
    assert(rd16(player(0) + P_LIVES) == LivesWere + 1);
    assert(rd32(P1_SCORE) == 0x10000 && !rd16(EXTRA_LETTERS));
    memcpy(After, mem, MEM_SIZE);
}

/* Returns the tick that gives the life. */
static int bonus_with(bool fast, int e, uint16_t round, press held)
{
    Lettered = false, Picture = Life = 0;
    Press = held, RoundWas = round;
    run_with(true, fast, hold_in_the_bonus, Dsw[e], 4000);
    assert(Life && Frame > Picture + Life + BACK);
    return Life;
}

static void leaves_the_same(const uint8_t *as)
{
    assert(!memcmp(After + SCROLL1_RAM, as + SCROLL1_RAM, 0xC000)); /* all three layers */
    assert(!memcmp(After + PALETTE_RAM, as + PALETTE_RAM, 0x800));
}

/* While the picture fades in, in the words, in the circle and in the spiral. */
static void test_button_1_skips_the_extra_bonuss_picture(void)
{
    static const struct {
        press held;
        int life;
    } Case[] = {
        {{1, 64, IO_P1}, 64},   {{61, 4, IO_P2}, 64},     {{300, 4, IO_P2}, 303},
        {{880, 4, IO_P1}, 883}, {{1000, 4, IO_P2}, 1003}, {{1, 63, IO_P1}, PICTURE_TICKS},
    };
    static uint8_t unskipped[MEM_SIZE];
    for (int e = 0; e < 2; e++) {
        assert(bonus_with(true, e, 1, (press){0}) == PICTURE_TICKS);
        memcpy(unskipped, After, MEM_SIZE);
        for (size_t i = 0; i < sizeof Case / sizeof *Case; i++) {
            assert(bonus_with(true, e, 1, Case[i].held) == Case[i].life);
            leaves_the_same(unskipped);
        }
    }
}

/* The one after round 9 of episode 1. The words count their ticks where a story has its page, and
   it would have its second page's colours after a skip at the first of them, 121. */
static void test_a_story_after_a_skipped_bonus_has_its_own_colours(void)
{
    static uint8_t unskipped[MEM_SIZE];
    assert(bonus_with(true, 0, 9, (press){0}) == PICTURE_TICKS);
    memcpy(unskipped, After, MEM_SIZE);
    assert(bonus_with(true, 0, 9, (press){118, 4, IO_P1}) == 121);
    leaves_the_same(unskipped);
}

/* The fade in takes 120 ticks more then, and the circle 8 more to get to its top. */
static void test_without_the_fast_transition_the_bonus_cant_be_skipped(void)
{
    static uint8_t left_alone[MEM_SIZE];
    const int life = PICTURE_TICKS + 128;
    assert(bonus_with(false, 0, 1, (press){0}) == life);
    memcpy(left_alone, After, MEM_SIZE);
    assert(bonus_with(false, 0, 1, (press){1, life, IO_P1}) == life);
    memcpy(left_alone + STACK, After + STACK, SPRITE_TABLE - STACK);
    assert(!memcmp(After, left_alone, MEM_SIZE));
}

#define SCROLLS 0x0F0018u      /* x and y of layers 1 and 2, a long each */
#define SCROLL_IN_ON 0x0F63A2u /* 1 while the next round's map scrolls in */
static int ScrollFrames;

/* Round 1's enemies are gone, and round 2 comes. */
static void on_to_round_2(void)
{
    if (in_round_1())
        wr16(ENEMIES_GONE, rd16(ENEMY_COUNT));
    if (rd16(ROUND) == 2)
        ScrollFrames += rd16(SCROLL_IN_ON);
}

/* Round 2 comes in sideways, which takes 256 in MAME, in episode 1 (2559 to 2814 of its run) and in
   episode 2 (3394 to 3649). Those that come from above or below take 128. */
static void test_the_fast_transition_takes_half_the_time_to_the_same_place(void)
{
    for (int e = 0; e < 2; e++) {
        uint8_t to[16];
        ScrollFrames = 0;
        run_with(false, false, on_to_round_2, Dsw[e], 2500);
        assert(rd16(EPISODE) == e + 1 && rd16(ROUND) == 2 && !rd16(SCROLL_IN_ON));
        assert(ScrollFrames == 256);
        memcpy(to, mem + SCROLLS, sizeof to);
        ScrollFrames = 0;
        run_with(false, true, on_to_round_2, Dsw[e], 2500);
        assert(rd16(ROUND) == 2 && ScrollFrames == 128);
        assert(!memcmp(to, mem + SCROLLS, sizeof to));
    }
}

#define FLOWERS_SECONDS 0x0F3076u /* what's left of the last flower's time */
static long Picked, Started; /* the frame of the last flower, and the first that play goes on in */
static int BackFrames;       /* of the fade once the time is up */

/* The last flower of round 1 is picked, for a second. */
static void last_flower(void)
{
    if (in_round_1() && !Picked) {
        wr16(FLOWERS_DONE, 1);
        Picked = Frame;
    } else if (Picked && rd16(FLOWERS_SECONDS)) {
        wr16(FLOWERS_SECONDS, 1);
        if (!Started)
            Started = Frame;
    }
    BackFrames += Started && rd16(FADE_ON);
}

static void test_the_last_flower_holds_play_up_for_half_as_long(void)
{
    for (int fast = 0; fast < 2; fast++) {
        Picked = Started = BackFrames = 0;
        run_with(true, fast, last_flower, FREE_PLAY, 2500);
        assert(Started && !rd16(FLOWERS_DONE));
        assert(BackFrames == (fast ? 32 : 64));
        assert(Started - Picked == (fast ? 42 : 83));
    }
}

/* The special round after round 10 of episode 2, whose boss is the tank. */
#define HIT_BY_P1 0x108 /* a blow of 8 by player 1, in SPECIAL_HIT */
typedef struct {
    int flashes;     /* frames before it */
    int comes, goes; /* frames of the tank's first two fades */
    int over;        /* frames of the end */
    uint32_t score;  /* when the end begins, and then what it adds */
    bool struck, back;
} tank_round;
static tank_round Tank;

static void beat_the_tank(void)
{
    bool on = in_round_1();
    if (Frame < 200) /* the power-on test is checking the RAM */
        return;
    if (on) {
        wr16(ROUND, 10);
        wr16(ENEMIES_GONE, rd16(ENEMY_COUNT));
    }
    if (rd16(player(0) + P_LIVES))
        wr16(player(0) + P_LIVES, 9);
    uint16_t from = rd16(FADE_FROM);
    Tank.flashes += rd16(BLINK_ON);
    Tank.struck |= Tank.goes && !from;
    if (Tank.over && !Tank.back && !rd16(SPECIAL_OVER)) {
        Tank.back = true;
        Tank.score = rd32(P1_SCORE) - Tank.score;
    } else if (rd16(SPECIAL_OVER)) {
        if (!Tank.over++)
            Tank.score = rd32(P1_SCORE);
    } else if (Tank.struck) {
        if (rd16(SPECIAL_ROUND) && Frame % 16 == 0 && !rd16(SPECIAL_HIT))
            wr16(SPECIAL_HIT, HIT_BY_P1);
    } else {
        Tank.comes += from == 8;
        Tank.goes += from == 2;
    }
}

static tank_round tank_with(bool fast)
{
    Tank = (tank_round){0};
    run_with(true, fast, beat_the_tank, Dsw[1], 4000);
    assert(Tank.back && rd16(ROUND) == 11);
    return Tank;
}

/* 15 passes of a fade, over 8 blocks of the palette when it comes and 2 when it goes. */
static void test_a_special_rounds_end_is_faster_but_not_the_tank(void)
{
    tank_round was = tank_with(false), now = tank_with(true);
    assert(was.comes == 120 && was.goes == 30);
    assert(now.comes == 120 && now.goes == 30);
    assert(was.flashes && now.flashes == was.flashes);
    assert(was.over == 2 * now.over);
    assert(was.score == 0x10000 && now.score == 0x10000);
}

#define TITLE_NUMBER 0x09821Au /* the episode's on the title, 2 columns of 16 in layer 3... */
#define NUMBER_2 0x002950u     /* ...and episode 2's tiles for it in the ROM, down each in turn */
static int Games;              /* that are over */
static bool Lost;              /* the one that's on, in round 1 */

static bool titled_2(void)
{
    for (uint32_t i = 0; i < 32; i++)
        if (rd16(TITLE_NUMBER + 2 * (i / 16) + 0x40 * (i % 16)) != rd16(NUMBER_2 + 2 * i))
            return false;
    return true;
}

/* START from attract until round 1 is on, which is lost at once, and again. */
static void lose_games(void)
{
    bool down = Frame > 200 && Frame % 64 < 8;
    nothing_held();
    if (Lost && !rd16(GAME_ACTIVE)) {
        Lost = false;
        Games++;
    } else if (!Lost && down && !rd16(PLAYERS_ON))
        wr16(IO_SYSTEM, (uint16_t)~START1);
    else if (Lost && down) /* the countdown goes faster */
        wr16(IO_P1, (uint16_t)~BUTTON1);
    if (rd16(GAME_ACTIVE) && rd16(ROUND) == 1 && rd16(ROUND_SECONDS) == 1) {
        assert(rd16(EPISODE) == 2 && rd16(OTHER_EPISODE) == 1);
        wr16(player(0) + P_LIVES, 0);
        Lost = true;
    }
}

static void test_the_title_and_every_game_follow_the_switch(void)
{
    EpisodeBySwitch = true;
    Games = 0, Lost = false;
    run_with(true, true, nothing_held, Dsw[1], 1600);
    assert(titled_2());
    run_with(true, true, lose_games, Dsw[1], 6000);
    assert(Games >= 2);
    Frontend = nothing_held;
    host_reset();
    host_run(1600);
    assert(rd16(EPISODE) == 2 && titled_2());
    Frontend = line240;
    EpisodeBySwitch = false;
}

#define ENDING 33               /* ROUND in it */
#define CODE_SHOWN 0x094014u    /* the code in its last picture, 5 columns of 16 in layer 2... */
#define CODE_PICTURE 0x02384Au  /* ...and where the ROM has them, for each episode */
static int EndingFrames, Coded; /* the ending's, and those with the code in the picture */
static bool Ended;              /* and the game with it */

/* From round 1 to episode 1's ending. */
static void to_the_ending(void)
{
    nothing_held();
    if (Ended)
        return;
    if (in_round_1()) {
        wr16(ROUND, ENDING - 1);
        wr16(ENEMIES_GONE, rd16(ENEMY_COUNT));
    }
    Ended = EndingFrames && !rd16(GAME_ACTIVE);
    if (rd16(ROUND) != ENDING)
        return;
    EndingFrames++;
    uint32_t src = rd32(CODE_PICTURE);
    bool code = true;
    for (uint32_t i = 0; i < 5 * 16; i++)
        code &= rd16(CODE_SHOWN + 2 * (i / 16) + 0x20 * (i % 16)) == rd16(src + 2 * i);
    Coded += code;
}

/* The code comes up when 320 ticks are left. */
static void test_with_the_switch_alone_the_ending_is_as_long_but_without_the_code(void)
{
    int frames[2];
    for (int alone = 0; alone < 2; alone++) {
        EndingFrames = Coded = 0, Ended = false;
        EpisodeBySwitch = alone;
        run_with(false, false, to_the_ending, FREE_PLAY, 12000);
        EpisodeBySwitch = false;
        assert(Ended);
        assert(alone ? !Coded : Coded >= 0x140);
        frames[alone] = EndingFrames;
    }
    assert(frames[0] == frames[1]);
}

static long HalfWay; /* the frame at which round 2 is half way in */

static void half_way_in(void)
{
    on_to_round_2();
    if (ScrollFrames == 64 && !HalfWay)
        HalfWay = Frame;
}

/* From the reset on, everything is as it was from power-on: in attract, before START, and at the
   same place in the scroll. */
static void test_a_reset_during_a_scroll_leaves_nothing_behind(void)
{
    static uint8_t from_power_on[MEM_SIZE];
    ScrollFrames = 0;
    run_with(true, true, half_way_in, FREE_PLAY, 2500);
    assert(HalfWay);
    const long to[2] = {250, HalfWay};
    for (int i = 0; i < 2; i++) {
        run_with(true, true, on_to_round_2, FREE_PLAY, to[i]);
        memcpy(from_power_on, mem, MEM_SIZE);
        int64_t clock = Clock;
        run_with(true, true, on_to_round_2, FREE_PLAY, HalfWay);
        assert(rd16(SCROLL_IN_ON));
        NoSlowdown = FastTransition = true;
        Frontend = on_to_round_2;
        host_reset();
        host_run(to[i]);
        NoSlowdown = FastTransition = false;
        Frontend = line240;
        memcpy(from_power_on + STACK, mem + STACK, SPRITE_TABLE - STACK);
        assert(!memcmp(from_power_on, mem, MEM_SIZE));
        assert(Clock == clock);
    }
}

/* An enemy's speeds in round 2, walking and climbing, at the end of these seconds. */
static const uint16_t Second[4] = {1, 15, 20, 30};
static uint32_t Speed[4][2];

static void speeds_in_round_2(void)
{
    on_to_round_2();
    for (int i = 0; i < 4; i++)
        if (rd16(ROUND) == 2 && rd16(ROUND_SECONDS) == Second[i]) {
            Speed[i][0] = rd32(enemy(0) + E_SPEED);
            Speed[i][1] = rd32(enemy(0) + E_CLIMB);
        }
}

/* They walk as the original's do in seconds 16 to 23, and climb and fall as in 12 to 15. */
static void test_steady_enemies_have_one_speed_all_through_a_round(void)
{
    for (int e = 0; e < 2; e++) {
        run_with(false, false, speeds_in_round_2, Dsw[e], 4400);
        assert(rd16(ROUND) == 2 && rd16(ROUND_SECONDS) > 30);
        uint32_t want[2] = {Speed[2][0], Speed[1][1]};
        assert(Speed[0][0] < want[0] && Speed[1][0] > want[0]);
        assert(Speed[0][1] < want[1] && Speed[2][1] < want[1]);
        SteadyEnemies = true;
        run_with(false, false, speeds_in_round_2, Dsw[e], 4400);
        SteadyEnemies = false;
        assert(rd16(ROUND) == 2 && rd16(ROUND_SECONDS) > 30);
        for (int i = 0; i < 4; i++)
            assert(!memcmp(Speed[i], want, sizeof want));
    }
}

/* Round 2's longest fall in episode 1 is its second enemy's, from the top as it comes in. */
#define FALLING 0xB       /* E_DOING's, in enemies.c */
static long Start, Falls; /* the last frame before the round is on, and the fall's last */

static void longest_fall(void)
{
    on_to_round_2();
    if (rd16(ROUND) != 2)
        return;
    if (rd16(SCROLL_IN_ON))
        Start = Frame;
    else if (rd16(enemy(1) + E_DOING) == FALLING && (!Falls || Falls == Frame - 1))
        Falls = Frame;
}

/* 8.6 seconds after the round's start, and 3.6, 178 frames of which are the fall itself. */
static void test_steady_enemies_land_sooner(void)
{
    for (int steady = 0; steady < 2; steady++) {
        Start = Falls = 0;
        SteadyEnemies = steady;
        run_with(false, false, longest_fall, FREE_PLAY, 2500);
        SteadyEnemies = false;
        assert(Falls - Start == (steady ? 205 : 483));
    }
}

int main(void)
{
    char err[1024];
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("host: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    if (!romset_load(dir, &Rs, err, sizeof err)) {
        fprintf(stderr, "host: %s\n", err);
        return 1;
    }
    Frontend = line240;
    host_init(&Rs, DSW);
    host_run(LAST);
    test_after_a_sound_reset_the_echo_takes_as_long_as_in_mame();
    test_every_frame_has_its_audio();
    test_with_audio_or_without_both_programs_run_the_same();
    test_the_chips_are_silent_while_held_in_reset();
    test_the_code_on_the_start_screen_chooses_episode_2();
    test_with_the_switch_alone_the_code_does_nothing();
    test_without_slowdown_every_tick_is_a_frame();
    test_without_slowdown_nothing_changes_until_a_tick_is_too_long();
    test_without_slowdown_a_delay_is_as_long_as_before();
    test_button_1_skips_the_extra_bonuss_picture();
    test_a_story_after_a_skipped_bonus_has_its_own_colours();
    test_without_the_fast_transition_the_bonus_cant_be_skipped();
    test_the_fast_transition_takes_half_the_time_to_the_same_place();
    test_the_last_flower_holds_play_up_for_half_as_long();
    test_a_special_rounds_end_is_faster_but_not_the_tank();
    test_the_title_and_every_game_follow_the_switch();
    test_with_the_switch_alone_the_ending_is_as_long_but_without_the_code();
    test_a_reset_during_a_scroll_leaves_nothing_behind();
    test_steady_enemies_have_one_speed_all_through_a_round();
    test_steady_enemies_land_sooner();
    return 0;
}
