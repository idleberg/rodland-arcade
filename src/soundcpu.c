/* The hybrid's sound side (ADR 0011). Never shipped. */
#include "soundcpu.h"

#include <stdlib.h>
#include <string.h>

#include "m68k.h"
#include "timing.h"
#include "ym.h"

#define SND_SIZE 0x100000u
#define RAM_MIRROR 0x0F0000u
#define COMMAND 0x040000u
#define ECHO 0x060000u
#define YM 0x080000u
#define OKI2_END 0x0C0004u
#define RESET_CYCLES 35 /* the reset exception: Musashi has 40 */

uint8_t snd_mem[SND_SIZE];
uint32_t SndPc;
bool SndRan, SndActive;

/* Musashi's count of the instruction it's in, which running the other CPU inside it would
   lose. */
extern int m68ki_initial_cycles, m68ki_remaining_cycles;
static int Initial, Remaining;

static int64_t Clock7; /* 7 MHz cycles since power-on */
static uint16_t Echo;
static bool Held;
static void *Main, *Sound; /* Musashi's contexts, each while the other runs */

/* Main's cycle on the sound clock: the exact 7/6, rounded up. This, RESET_CYCLES and the
   rounding down in soundcpu_hold are measured: with them the PC at every one of attract's 8,000
   dumps is MAME's, and each of its 96,019 command reads is the same distance from MAME's
   (docs/research/sound-program.md). */
static int64_t sound_cycle(int64_t cycle) { return (cycle * 7 + 5) / 6; }

unsigned soundcpu_read(unsigned a, int n)
{
    a &= SND_SIZE - 1;
    if (a >= COMMAND && a < OKI2_END) {
        if (a - COMMAND < 2)
            return soundcpu_command();
        if (a - YM < 4) /* a word, on its low byte */
            return a & 2 ? ym_status(Clock7) : 0xFF;
        return 0; /* the OKIs' status too, as MAME has it (docs/research/sound-chip-cores.md) */
    }
    unsigned v = 0;
    for (int i = 0; i < n; i++) {
        unsigned b = (a + (unsigned)i) & (SND_SIZE - 1);
        v = v << 8 | snd_mem[b >= RAM_MIRROR ? b - SND_RAM_SIZE : b];
    }
    return v;
}

void soundcpu_write(unsigned a, unsigned v, int n)
{
    a &= SND_SIZE - 1;
    if (a < SND_RAM) {
        if (a - ECHO < 2)
            Echo = (uint16_t)v;
        else if (a - YM < 4)
            ym_write(a >> 1 & 1, (uint8_t)v, Clock7);
        return; /* ROM, and the OKIs until ticket 19 */
    }
    for (int i = n; i--; v >>= 8) {
        unsigned b = (a + (unsigned)i) & (SND_SIZE - 1);
        if (b >= SND_RAM)
            snd_mem[b >= RAM_MIRROR ? b - SND_RAM_SIZE : b] = (uint8_t)v;
    }
}

uint16_t soundcpu_echo(void) { return Echo; }

static void enter(void)
{
    Initial = m68ki_initial_cycles, Remaining = m68ki_remaining_cycles;
    m68k_get_context(Main);
    m68k_set_context(Sound);
    SndActive = true;
}

static void leave(void)
{
    m68k_get_context(Sound);
    m68k_set_context(Main);
    SndActive = false;
    m68ki_initial_cycles = Initial, m68ki_remaining_cycles = Remaining;
}

void soundcpu_run_to(int64_t cycle)
{
    int64_t until = sound_cycle(cycle);
    if (Clock7 >= until)
        return;
    if (Held) {
        Clock7 = until;
        return;
    }
    enter();
    SndRan = true;
    while (Clock7 < until) {
        SndPc = m68k_get_reg(NULL, M68K_REG_PC);
        Clock7 += timing_step();
    }
    leave();
}

/* The program starts over at sound cycle at. */
static void start(int64_t at)
{
    enter();
    m68k_pulse_reset();
    timing_step(); /* only the reset exception: no instruction runs */
    Clock7 = at + RESET_CYCLES;
    leave();
    ym_reset();
}

void soundcpu_hold(bool held, int64_t cycle)
{
    if (held == Held)
        return;
    soundcpu_run_to(cycle);
    Held = held, SndPc = 0;
    if (!held)
        start(cycle * 7 / 6); /* not where the instruction it was held in would end */
}

void soundcpu_power_on(void)
{
    Echo = 0, SndPc = 0;
    Held = SndRan = false;
    start(0);
}

void soundcpu_init(const uint8_t *program, size_t size)
{
    if (!Main && (!(Main = malloc(m68k_context_size())) || !(Sound = malloc(m68k_context_size()))))
        abort();
    memset(snd_mem, 0, sizeof snd_mem);
    memcpy(snd_mem, program, size);
    m68k_get_context(Sound); /* as initialised: a 68000 */
}
