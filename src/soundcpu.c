/* The hybrid's sound side (ADR 0011). Never shipped. */
#include "soundcpu.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "hybrid.h"
#include "m68k.h"
#include "timing.h"
#include "ym.h"

#define RAM_MIRROR 0x0F0000u
#define OKI2_END 0x0C0004u
#define RESET_CYCLES 35    /* the reset exception: Musashi has 40 */
#define SENTINEL 0xFFFFF0u /* return address past the 20-bit bus: never real code */
#define STACK_TOP 0x0F0000u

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

/* The sound program has a thread of its own, because the C stops wherever it's
   caught up, however deep in its calls. The two threads never run at once: each
   wakes the other, then waits.
   ponytail: a switch costs a few microseconds, and there are a handful a frame. A
   coroutine library would make it free, if it ever shows. */
static SDL_Semaphore *ToSound, *ToMain;
static int64_t Until;   /* it runs up to here, on its clock */
static bool Restart;    /* the reset line was released: it starts over when it next runs */
static jmp_buf PowerOn; /* ...from here */

/* Main's cycle on the sound clock: the exact 7/6, rounded up. This, RESET_CYCLES and the
   rounding down in soundcpu_hold are measured: with them the PC at every one of attract's 8,000
   dumps is MAME's, and each of its 96,019 command reads is the same distance from MAME's
   (docs/research/sound-program.md). */
static int64_t sound_cycle(int64_t cycle) { return (cycle * 7 + 5) / 6; }

unsigned soundcpu_read(unsigned a, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a >= LATCH_IN && a < OKI2_END) {
        if (a - LATCH_IN < 2)
            return soundcpu_command();
        if (a - YM2151 < 4) /* a word, on its low byte */
            return a & 2 ? ym_status(Clock7) : 0xFF;
        return 0; /* the OKIs' status too, as MAME has it (docs/research/sound-chip-cores.md) */
    }
    unsigned v = 0;
    for (int i = 0; i < n; i++) {
        unsigned b = (a + (unsigned)i) & (SND_MEM_SIZE - 1);
        v = v << 8 | snd_mem[b >= RAM_MIRROR ? b - SND_RAM_SIZE : b];
    }
    return v;
}

void soundcpu_write(unsigned a, unsigned v, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a < SND_RAM) {
        if (a - LATCH_OUT < 2)
            Echo = (uint16_t)v;
        else if (a - YM2151 < 4)
            ym_write(a >> 1 & 1, (uint8_t)v, Clock7);
        return; /* ROM, and the OKIs until ticket 19 */
    }
    for (int i = n; i--; v >>= 8) {
        unsigned b = (a + (unsigned)i) & (SND_MEM_SIZE - 1);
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

/* The sound thread's: gives way to main until there's something to run. */
static void wait_for_main(void)
{
    while (Clock7 >= Until) {
        SDL_SignalSemaphore(ToMain);
        SDL_WaitSemaphore(ToSound);
        if (Restart)
            longjmp(PowerOn, 1);
    }
}

void snd_charge(uint32_t block, unsigned cycles)
{
    wait_for_main();
    SndPc = block;
    Clock7 += cycles;
}

/* The bus, at the access's own cycle. */
uint16_t snd_read(uint32_t reg, unsigned after)
{
    Clock7 -= after;
    uint16_t v = (uint16_t)soundcpu_read(reg, 2);
    Clock7 += after;
    return v;
}

void snd_write(uint32_t reg, uint16_t v, unsigned after)
{
    Clock7 -= after;
    soundcpu_write(reg, v, 2);
    Clock7 += after;
}

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

/* ym_write, called from Musashi. It leaves D3 and A3 as the original does. D6, its
   last status, nothing reads. */
static void ym_write_regs(void)
{
    uint16_t channel = (uint16_t)reg(M68K_REG_D7);
    if (!snd_rd16(G1_MUTED)) {
        set_reg(M68K_REG_D3, 2u * channel);
        set_reg(M68K_REG_A3, FM_CLAIMED + 2u * channel);
    }
    snd_ym_write((uint16_t)reg(M68K_REG_D0), (uint16_t)reg(M68K_REG_D1), channel);
}

/* Whole translations, which Musashi's calls are trapped to. Those called from C
   alone aren't here. */
static void (*translated(uint32_t pc))(void)
{
    switch (pc) {
    case 0x000400:
        return snd_reset;
    case 0x001866:
        return ym_write_regs;
    default:
        return NULL;
    }
}

/* One step: a translated routine, or one instruction. */
static void step(void)
{
    uint32_t pc = reg(M68K_REG_PC);
    void (*fn)(void) = Traps ? translated(pc) : NULL;
    if (fn) {
        fn(); /* it charges its own rts */
        unsigned sp = reg(M68K_REG_A7);
        set_reg(M68K_REG_PC, soundcpu_read(sp, 4));
        set_reg(M68K_REG_A7, sp + 4);
        return;
    }
    wait_for_main();
    SndRan = true;
    SndPc = pc;
    Clock7 += timing_step();
}

void snd_call_original(uint32_t addr)
{
    unsigned sp = reg(M68K_REG_A7);
    soundcpu_write(sp - 4, SENTINEL, 4);
    set_reg(M68K_REG_A7, sp - 4);
    set_reg(M68K_REG_PC, addr);
    while (reg(M68K_REG_PC) != SENTINEL)
        step();
}

void snd_call_original_saved(uint32_t addr, uint32_t track, uint16_t channel)
{
    unsigned r[15];
    for (int i = 0; i < 15; i++)
        r[i] = reg(M68K_REG_D0 + i);
    set_reg(M68K_REG_A1, track);
    set_reg(M68K_REG_D7, channel);
    snd_call_original(addr);
    for (int i = 0; i < 15; i++)
        set_reg(M68K_REG_D0 + i, r[i]);
}

static int SDLCALL sound_thread(void *unused)
{
    (void)unused;
    SDL_WaitSemaphore(ToSound);
    setjmp(PowerOn);
    Restart = false;
    for (;;)
        step();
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
    Until = until;
    SDL_SignalSemaphore(ToSound);
    SDL_WaitSemaphore(ToMain);
    leave();
}

/* The program starts over at sound cycle at. */
static void start(int64_t at)
{
    enter();
    m68k_pulse_reset();
    timing_step();                   /* only the reset exception: no instruction runs */
    set_reg(M68K_REG_A7, STACK_TOP); /* sound_init's: in C it leaves the registers alone */
    Clock7 = at + RESET_CYCLES;
    Restart = true;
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
    if (!Main) {
        Main = malloc(m68k_context_size()), Sound = malloc(m68k_context_size());
        ToSound = SDL_CreateSemaphore(0), ToMain = SDL_CreateSemaphore(0);
        SDL_Thread *t = NULL;
        if (Main && Sound && ToSound && ToMain)
            t = SDL_CreateThread(sound_thread, "sound program", NULL);
        if (!t)
            abort();
        SDL_DetachThread(t); /* it's asleep when the process exits */
    }
    memset(snd_mem, 0, sizeof snd_mem);
    memcpy(snd_mem, program, size);
    m68k_get_context(Sound); /* as initialised: a 68000 */
}
