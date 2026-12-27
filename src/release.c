/* The release build's host: the clock's frames and interrupts around the game, all of it in C.
   It does what the hybrid does with no trace, less Musashi and the stacks, and
   tests/test_release.c holds it to that. */
#include "host.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "mem.h"
#include "soundcpu.h"

#define RESET_CYCLES 40 /* the reset exception, before the first instruction */

long Frame;
void (*Frontend)(void);
const bool HasEpisode2 = false;

static int64_t Line240;  /* when frame Frame's line 240 came; the next is a frame on */
static unsigned Pending; /* bit n: IRQ n raised and not yet taken */
static unsigned Raised;  /* bit n: this frame's IRQ n was raised */
static unsigned Mask;    /* the level of the interrupts that wait */
static uint16_t Command; /* the latch main last wrote */
static long Last;        /* the frame host_run runs to... */
static jmp_buf Reached;  /* ...and its way out: attract_loop never returns */

static void raise_irqs(void)
{
    if (!(Raised & 8) && Clock >= Line240 + IRQ3_AT)
        Pending |= 8, Raised |= 8;
    if (!(Raised & 2) && Clock >= Line240 + IRQ1_AT)
        Pending |= 2, Raised |= 2;
}

static void line240(void)
{
    Line240 += FRAME_CYCLES;
    soundcpu_run_to(Line240);
    soundcpu_line240(Line240);
    Frame++;
    Raised = 0;
    Pending |= 4;
    if (Frontend)
        Frontend();
    if (Frame >= Last)
        longjmp(Reached, 1);
}

/* Takes each interrupt the mask lets through, the highest first. */
static void interrupts(void)
{
    static void (*const Handler[4])(void) = {NULL, irq1_handler, irq2_handler, irq3_handler};
    unsigned was = Mask;
    for (unsigned level = 3; level > was;) {
        if (!(Pending >> level & 1)) {
            level--;
            continue;
        }
        Pending &= ~(1u << level);
        Clock += IRQ_ENTRY;
        Mask = level;
        Handler[level]();
        Mask = was;
        level = 3;
    }
}

void at_block(uint32_t block)
{
    (void)block;
    raise_irqs();
    if (Clock >= Line240 + FRAME_CYCLES)
        line240();
    interrupts();
}

void user_mode(uint32_t usp)
{
    (void)usp;
    Mask = 0;
    interrupts();
}

/* The sound side runs up to main's cycle, but not past the next line 240. */
static void sound_catch_up(int64_t cycle)
{
    int64_t end = Line240 + FRAME_CYCLES;
    soundcpu_run_to(cycle < end ? cycle : end);
}

uint16_t sound_echo(int after)
{
    sound_catch_up(Clock - after - SOUND_ACCESS);
    return soundcpu_echo();
}

void sound_command(uint16_t code, int after)
{
    sound_catch_up(Clock - after - SOUND_ACCESS);
    Command = code;
    wr16(VREG_SOUND_LATCH, code);
}

uint16_t soundcpu_command(void) { return Command; }

void screen_flag(uint16_t flags, int after)
{
    wr16(VREG_SCREEN_FLAG, flags);
    soundcpu_hold(flags >> 4 & 1, Clock - after);
}

void snd_charge(uint32_t block, unsigned cycles) { soundcpu_charge(block, cycles); }

/* There's no original here. Nothing the player can do gets to what's still on it: DSW is fixed,
   and the start screen's code for the other episode is off (HasEpisode2). */
static void left_out(uint32_t addr)
{
    SDL_Log("rodland: $%06X isn't in this build", (unsigned)addr);
    abort();
}

/* One call is for the game too, not only for what's left out of it. */
void call_original(uint32_t addr, uint32_t ret)
{
    (void)ret;
    uint32_t on = addr == GAME_START ? game_session(addr) : addr;
    if (on)
        left_out(on);
}

void call_original_cleared(uint32_t addr, uint32_t ret) { call_original(addr, ret); }

uint32_t call_original_object(uint32_t addr, uint32_t ret, uint16_t i, uint32_t a, uint32_t s)
{
    (void)i, (void)a;
    call_original(addr, ret);
    return s;
}

void call_original_enemy(uint32_t addr, uint32_t ret, unsigned depth, const uint32_t d[5],
                         const uint32_t a[4])
{
    (void)depth, (void)d, (void)a;
    call_original(addr, ret);
}

void jump_original(uint32_t addr, const uint32_t regs[15])
{
    (void)regs;
    left_out(addr);
}

/* No stack to keep for it either. */
void push_return(uint32_t ret) { (void)ret; }
void pop_return(void) {}

void host_init(const romset *rs, uint16_t dsw)
{
    memset(mem, 0, MEM_SIZE);
    memcpy(mem, rs->main, sizeof rs->main);
    wr16(IO_DSW, dsw);
    soundcpu_init(rs->sound, sizeof rs->sound, rs->oki1, rs->oki2);
    host_reset();
}

void host_reset(void)
{
    Line240 = 0;
    Frame = 0;
    Pending = Raised = 0;
    Mask = 7;
    Command = 0;
    soundcpu_power_on();
    Clock = RESET_CYCLES;
}

void host_run(long last)
{
    Last = last;
    if (!setjmp(Reached))
        reset();
}
