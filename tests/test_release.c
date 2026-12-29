/* The release build's host against the hybrid: played the same input log, they have the same
   memory, sound and clock at every line 240. The hybrid is checked against MAME (tools/parity.c).
   Neither has a trace here, so where the clock's model misses, the play may leave the recorded
   one; the two still have to agree. No log gets far like that, so there's also a game made to go
   on to the ending: whatever milestone 1 leaves out, the release build would stop at. "played" is
   that game with everything that main.c turns on, and "played2" the same in episode 2. Built on
   both hosts, since a program links only one:

     frames_hybrid <run>                 prints the hybrid's frames
     test_release <run> <frames_hybrid>  compares its own with them

   where <run> is a log, game, played or played2.

   Exits 0 if they're the same, 1 if not, 77 (skip) without the romset. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "actors.h"
#include "chips.h"
#include "game.h"
#include "host.h"
#include "mem.h"
#include "soundcpu.h"

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define COMMAND "\"\"%s\" \"%s\"\"" /* cmd takes the outer quotes off */
#else
#define COMMAND "\"%s\" \"%s\""
#endif

#define STACK_DEAD 0x200u /* below each stack pointer: the release build keeps no stacks */

/* The game made to go on. */
#define FREE_PLAY 0xB8FF
#define DSW_EPISODE 0x10 /* on for episode 1 */
#define GAME_FRAMES 50000
#define GAME_2_FRAMES 70000
#define ROUND_FRAMES 300   /* each round's, before its enemies are taken for gone, */
#define LONG_ROUND 4000    /* but for two, long enough for the late ones to come */
#define SPECIAL_FRAMES 400 /* a special round's, before the blows start */
#define HIT_BY_P1 0x108    /* a blow of 8 by player 1, in SPECIAL_HIT */
#define ENDING 33          /* ROUND in it... */
#define STAFF_ROLL 35      /* ...and in what comes after episode 2's, past the last special round */
#define ORBS 0x14          /* the last special round, whose orbs only take a rod's blows: */
#define ORB_BLOWS 0x0F5CCCu
#define ORBS_PARTED 0x0F5E5Au /* 3 once there are four */

/* Main's RAM and registers, up to and from its two stacks. */
static const uint32_t Ranges[][2] = {{0x080000, 0x09C000},
                                     {WORK_RAM, SPRITE_TABLE - STACK_DEAD},
                                     {SPRITE_TABLE, 0x0FFFFE - STACK_DEAD}};

static romset Rs;
static uint16_t (*Inputs)[3]; /* SYSTEM, P1 and P2, from frame 1, or NULL for the game */
static long Last;
static unsigned Rounds, Specials; /* the last round there's been, a bit for each special one */
static FILE *Hybrid;              /* its frames, or NULL to print this host's */

static void die(const char *msg, const char *arg)
{
    fprintf(stderr, "release: %s%s\n", msg, arg);
    exit(1);
}

static uint16_t read_log(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("can't read ", path);
    char line[256];
    unsigned dsw = 0, a, b, c;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%4x %4x %4x", &a, &b, &c) != 3) {
            if (sscanf(line, "dsw %x", &a) == 1)
                dsw = a;
            else if (!strncmp(line, "NoSlowdown", 10)) /* these are a network game's */
                NoSlowdown = true;
            else if (!strncmp(line, "FastTransition", 14))
                FastTransition = true;
            else if (!strncmp(line, "SteadyEnemies", 13))
                SteadyEnemies = true;
            else if (!strncmp(line, "FreePlayContinue", 16))
                FreePlayContinue = true;
            else if (!strncmp(line, "EpisodeBySwitch", 15))
                EpisodeBySwitch = true;
            else if (!strchr("#mrS", line[0])) /* a comment, mame, run or SHOT */
                die("it can't replay a log with ", line);
            continue;
        }
        if (!(Inputs = realloc(Inputs, (size_t)(Last + 2) * sizeof *Inputs)))
            die("out of memory", "");
        Last++;
        Inputs[Last][0] = (uint16_t)a, Inputs[Last][1] = (uint16_t)b, Inputs[Last][2] = (uint16_t)c;
    }
    fclose(f);
    if (!dsw || !Last)
        die("no input log: ", path);
    return (uint16_t)dsw;
}

/* FNV-1a, a long at a time; what's over at the end goes in as bytes. */
static uint64_t hash(uint64_t h, const void *data, size_t n)
{
    const uint8_t *p = data;
    for (uint64_t v; n >= 8; n -= 8, p += 8) {
        memcpy(&v, p, 8);
        h = (h ^ v) * 0x100000001B3u;
        h ^= h >> 32;
    }
    while (n--)
        h = (h ^ *p++) * 0x100000001B3u;
    return h;
}

/* The game's inputs: START for both players, then whatever comes, changed every 8 frames.
   They don't run out of lives, and each round's enemies are gone after a while. A boss takes
   blows until it falls, through all of the last one's forms, and the orbs have had enough by the
   first one after they've parted. */
static void go_on(long n)
{
    static uint32_t rng = 1;
    static uint16_t was, was_special;
    static long since;
    if (n < 100) { /* the power-on test is checking the RAM */
        for (uint32_t i = 0; i < 3; i++)
            wr16(IO_SYSTEM + 2 * i, 0xFFFF);
        return;
    }
    uint16_t round = rd16(ROUND), special = rd16(SPECIAL_ROUND), system = 0xFFFF;
    if (!rd16(GAME_ACTIVE)) { /* it's 0 in attract alone */
        if (n < 1000)
            system = n % 64 < 8 ? 0xFFFE : 0xFFFF;
        since = n;
    } else if (!Rounds)
        system = n % 64 < 8 ? 0xFFFE : 0xFFFF;
    else if (Rounds == 1)
        system = n % 64 < 8 ? 0xFFFD : 0xFFFF; /* player 2 joins in */
    wr16(IO_SYSTEM, system);
    if (n % 8 == 0)
        rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    bool playing = (Rounds && Rounds < ENDING) || special;
    wr16(IO_P1, playing ? (uint16_t)~(rng & 0x3F) : 0xFFFF);
    wr16(IO_P2, playing ? (uint16_t)~(rng >> 8 & 0x3F) : 0xFFFF);
    if (!rd16(GAME_ACTIVE))
        return;
    if (round != was || special != was_special)
        since = n;
    was = round, was_special = special;
    if (round > Rounds && round <= STAFF_ROLL)
        Rounds = round;
    for (uint32_t p = 0; p < 2; p++)
        if (rd16(player(p) + P_LIVES))
            wr16(player(p) + P_LIVES, 9);
    if (special)
        Specials |= 1u << special;
    if (special == ORBS) {
        if (rd16(ORBS_PARTED) == 3)
            wr16(ORB_BLOWS, 0x7000);
    } else if (special) {
        for (uint32_t a = SPECIAL_HIT; a < SPECIAL_HIT + 12; a += 2)
            if (n - since > SPECIAL_FRAMES && n % 16 == 0 && !rd16(a))
                wr16(a, HIT_BY_P1);
    } else if (n - since > (round == 2 || round == 22 ? LONG_ROUND : ROUND_FRAMES))
        wr16(ENEMIES_GONE, rd16(ENEMY_COUNT));
}

static void inputs(long n)
{
    if (!Inputs) {
        go_on(n);
        return;
    }
    for (uint32_t i = 0; i < 3; i++)
        wr16(IO_SYSTEM + 2 * i, Inputs[n][i]);
}

static void frontend(void)
{
    uint64_t ram = 1, audio = 1;
    for (int i = 0; i < 3; i++)
        ram = hash(ram, mem + Ranges[i][0], Ranges[i][1] - Ranges[i][0]);
    uint64_t sound = hash(1, snd_mem + SND_RAM, SND_STACK_DEAD - SND_RAM);
    audio = hash(audio, ChipsAudio.ym, (size_t)ChipsAudio.ym_len * sizeof ChipsAudio.ym[0]);
    for (int i = 0; i < 2; i++)
        audio = hash(audio, ChipsAudio.oki[i],
                     (size_t)ChipsAudio.oki_len[i] * sizeof ChipsAudio.oki[i][0]);
    char line[128], want[128];
    snprintf(line, sizeof line, "%ld clock %lld ram %016llx sound %016llx audio %016llx\n", Frame,
             (long long)Clock, (unsigned long long)ram, (unsigned long long)sound,
             (unsigned long long)audio);
    if (!Hybrid)
        fputs(line, stdout);
    else if (!fgets(want, sizeof want, Hybrid))
        die("the hybrid stopped before frame ", line);
    else if (strcmp(line, want)) {
        fprintf(stderr, "release: they differ at a frame, round %d:\nhybrid  %srelease %s",
                rd16(ROUND), want, line);
        exit(1);
    }
    inputs(Frame);
}

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) {
        fputs("usage: frames_hybrid <log>|game|played|played2\n"
              "       test_release <log>|game|played|played2 <frames_hybrid>\n",
              stderr);
        return 2;
    }
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("release: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    char err[1024], cmd[4096];
    if (!romset_load(dir, &Rs, err, sizeof err))
        die(err, "");
    bool two = !strcmp(argv[1], "played2"), played = two || !strcmp(argv[1], "played");
    bool game = played || !strcmp(argv[1], "game");
    NoSlowdown = FastTransition = SteadyEnemies = FreePlayContinue = EpisodeBySwitch = played;
    uint16_t dsw = two ? FREE_PLAY & ~DSW_EPISODE : game ? FREE_PLAY : read_log(argv[1]);
    if (game)
        Last = two ? GAME_2_FRAMES : GAME_FRAMES;
    if (argc == 3) {
        snprintf(cmd, sizeof cmd, COMMAND, argv[2], argv[1]);
        if (!(Hybrid = popen(cmd, "r")))
            die("can't run ", cmd);
    }
    Frontend = frontend;
    host_init(&Rs, dsw);
    inputs(1);
    host_run(Last);
    if (Hybrid && pclose(Hybrid))
        die("the hybrid failed: ", cmd);
    /* episode 1 has the special rounds 1 to 7, and the other one $10 to $14 */
    if (game && (Rounds != (two ? STAFF_ROLL : ENDING) || Specials != (two ? 0x1F0000 : 0xFE) ||
                 rd16(GAME_ACTIVE))) {
        fprintf(stderr, "release: the game got to round %u, with special rounds $%02X, and is %s\n",
                Rounds, Specials, rd16(GAME_ACTIVE) ? "still on" : "over");
        return 1;
    }
    if (Hybrid)
        printf("release: %ld frames are the hybrid's\n", Last);
    return 0;
}
