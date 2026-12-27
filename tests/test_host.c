/* Either host as it's played: no trace, so the two programs only have each
   other. Needs the romset: 77 (skip) without it. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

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
    wr16(IO_SYSTEM, system);
    if (Frame == HoldAt)
        screen_flag(0x10, 0);
    wr16(IO_P1, 0x00FF);
    wr16(IO_P2, 0xFFFF);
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
    return 0;
}
