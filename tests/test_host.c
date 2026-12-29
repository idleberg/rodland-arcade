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

static void test_the_code_for_episode_2_works_only_where_it_can_be_played(void)
{
    Frontend = choose_episode;
    host_init(&Rs, FREE_PLAY);
    host_run(400);
    assert(rd16(GAME_ACTIVE)); /* the second START was taken either way */
    assert(rd16(EPISODE) == (HasEpisode2 ? 2 : 1));
    assert(rd16(OTHER_EPISODE) == HasEpisode2);
    assert(rd16(INPUT_CODE_STEP) == 0);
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

#define SCROLLS 0x0F0018u      /* x and y of layers 1 and 2, a long each */
#define SCROLL_IN_ON 0x0F63A2u /* 1 while the next round's map scrolls in */
static const uint16_t Dsw[2] = {FREE_PLAY, FREE_PLAY & ~0x10}; /* each episode's */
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
    test_the_code_for_episode_2_works_only_where_it_can_be_played();
    test_without_slowdown_every_tick_is_a_frame();
    test_without_slowdown_nothing_changes_until_a_tick_is_too_long();
    test_without_slowdown_a_delay_is_as_long_as_before();
    test_the_fast_transition_takes_half_the_time_to_the_same_place();
    test_steady_enemies_have_one_speed_all_through_a_round();
    test_steady_enemies_land_sooner();
    return 0;
}
