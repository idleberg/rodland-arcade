/* The sound side (ADR 0011), for either host. */
#include "soundcpu.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "chips.h"
#include "ym.h"

#define CHIP_SIZE 4     /* each chip's registers: two words, on their low bytes */
#define RESET_CYCLES 35 /* the reset exception: Musashi has 40 */

uint32_t SndPc;
int64_t SndClock;
void (*SndProgram)(void) = snd_reset;

static uint16_t Echo;
static bool Held;
static const uint8_t *Oki1, *Oki2; /* their samples */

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
    if (a >= LATCH_IN && a < OKI2 + CHIP_SIZE) {
        if (a - LATCH_IN < 2)
            return soundcpu_command();
        if (a - YM2151 < CHIP_SIZE)
            return a & 2 ? ym_status(SndClock) : 0xFF;
        return 0; /* the OKIs' status too, as MAME has it (docs/research/sound-chip-cores.md) */
    }
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | snd_mem[snd_addr(a + (unsigned)i)];
    return v;
}

void soundcpu_write(unsigned a, unsigned v, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a < SND_RAM) {
        if (a - LATCH_OUT < 2)
            Echo = (uint16_t)v;
        else if (a - YM2151 < CHIP_SIZE)
            chips_ym_write(a >> 1 & 1, (uint8_t)v, SndClock);
        else if (a - OKI1 < CHIP_SIZE)
            chips_oki_write(0, (uint8_t)v, SndClock);
        else if (a - OKI2 < CHIP_SIZE)
            chips_oki_write(1, (uint8_t)v, SndClock);
        return; /* else ROM */
    }
    for (int i = n; i--; v >>= 8) {
        unsigned b = snd_addr(a + (unsigned)i);
        if (b >= SND_RAM)
            snd_mem[b] = (uint8_t)v;
    }
}

uint16_t soundcpu_echo(void) { return Echo; }

bool soundcpu_caught_up(void) { return SndClock >= Until; }

/* The sound thread's: gives way to main until there's something to run. */
void soundcpu_wait(void)
{
    while (soundcpu_caught_up()) {
        SDL_SignalSemaphore(ToMain);
        SDL_WaitSemaphore(ToSound);
        if (Restart)
            longjmp(PowerOn, 1);
    }
}

void soundcpu_charge(uint32_t block, unsigned cycles)
{
    soundcpu_wait();
    SndPc = block;
    SndClock += cycles;
}

/* The bus, at the access's own cycle. */
uint16_t snd_read(uint32_t reg, unsigned after)
{
    SndClock -= after;
    uint16_t v = (uint16_t)soundcpu_read(reg, 2);
    SndClock += after;
    return v;
}

void snd_write(uint32_t reg, uint16_t v, unsigned after)
{
    SndClock -= after;
    soundcpu_write(reg, v, 2);
    SndClock += after;
}

static int SDLCALL sound_thread(void *unused)
{
    (void)unused;
    SDL_WaitSemaphore(ToSound);
    setjmp(PowerOn);
    Restart = false;
    SndProgram();
    return 0; /* never */
}

void soundcpu_run_to(int64_t cycle)
{
    int64_t until = sound_cycle(cycle);
    if (SndClock >= until)
        return;
    if (Held) {
        SndClock = until;
        return;
    }
    Until = until;
    SDL_SignalSemaphore(ToSound);
    SDL_WaitSemaphore(ToMain);
}

/* The program starts over at sound cycle at. */
static void start(int64_t at)
{
    SndClock = at + RESET_CYCLES;
    Restart = true;
}

void soundcpu_hold(bool held, int64_t cycle)
{
    if (held == Held)
        return;
    soundcpu_run_to(cycle);
    Held = held, SndPc = 0;
    int64_t at = cycle * 7 / 6; /* not where the instruction it was held in would end */
    chips_reset(at);            /* silent from here on: while it's held, nothing writes to them */
    if (!held)
        start(at);
}

void soundcpu_line240(int64_t cycle) { chips_line240(sound_cycle(cycle)); }

void soundcpu_power_on(void)
{
    Echo = 0, SndPc = 0;
    Held = false;
    start(0);
    chips_power_on(Oki1, Oki2);
}

void soundcpu_init(const uint8_t *program, size_t size, const uint8_t *oki1, const uint8_t *oki2)
{
    Oki1 = oki1, Oki2 = oki2;
    if (!ToSound) {
        ToSound = SDL_CreateSemaphore(0), ToMain = SDL_CreateSemaphore(0);
        SDL_Thread *t = NULL;
        if (ToSound && ToMain)
            t = SDL_CreateThread(sound_thread, "sound program", NULL);
        if (!t)
            abort();
        SDL_DetachThread(t); /* it's asleep when the process exits */
    }
    memset(snd_mem, 0, sizeof snd_mem);
    memcpy(snd_mem, program, size);
}
