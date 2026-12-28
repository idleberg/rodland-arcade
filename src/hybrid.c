/* The hybrid dev build (ADR 0009), from ticket 03's prototype, with ADR 0008's
   clock and sync. Never shipped. */
#include "hybrid.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "cover.h"
#include "game.h"
#include "m68k.h"
#include "mem.h"
#include "soundcpu.h"
#include "timing.h"

#define SENTINEL 0xFFFFF0u /* return address past the 20-bit bus: never real code */
#define ROM_END 0x060000u
#define IO_SOUND_ECHO 0x080008u /* the sound CPU's echo of VREG_SOUND_LATCH */
#define WAIT_VBLANK 0x00071Eu   /* its first instruction clears VBLANK_FLAG */
#define WAIT_CLR 20             /* ...and takes this long */
#define IRQ2_HANDLER 0x000420u  /* its first instruction writes VBLANK_FLAG */
#define IRQ2_JSR 20             /* the C charges the jsr after that write with it */
#define STAMP_SKEW 8            /* from that write, as MAME stamps it, to its instruction's end */

/* Where in an instruction its register access is. Main's, on Musashi, comes after two
   words, as a rule, and the clock is still at its start then. */
#define MUSASHI_ACCESS 8
#define HANDSHAKE_GAP 257 /* a handshake sends its command every 102 cycles or so */

hybrid_sync Sync;
long Frame, Misses, Frontier;
long SndMisses, SndSettled, SndFrontier, Handshakes, HandshakeMisses;
bool SndPolling;
bool Traps = true;
const bool HasEpisode2 = true;
void (*Frontend)(void);

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }
static bool Jumped; /* the C has gone on in the original: no rts for it */

/* Where Musashi goes on in C: at the reset, and at the interrupts that come in the test mode, which
   is all that's still on it. C calls the rest itself. */
static const struct {
    uint32_t addr;
    void (*fn)(void);
    bool rte; /* an interrupt handler */
} Translated[] = {
    {0x000400, reset, false},
    {0x000418, irq1_handler, true},
    {0x000420, irq2_handler, true},
    {0x000430, irq3_handler, true},
};

static int64_t Line240;          /* when frame Frame's line 240 came; the next is a frame on */
static unsigned Pending;         /* bit n: IRQ n raised and not yet taken (MAME's HOLD_LINE) */
static unsigned Raised;          /* bit n: this frame's IRQ n was raised */
static int SpinLag;              /* cycles more the reference spun after this line 240 */
static bool Late;                /* this frame is already a model miss */
static size_t EchoRead;          /* of Sync.echo */
static uint16_t Command;         /* the latch main last wrote, $84308 */
static int64_t Sent;             /* when */
static size_t CommandRead;       /* of Sync.command */
static size_t ResetRead;         /* of Sync.reset */
static bool MainHold;            /* $84300 bit 4 as main last wrote it */
static long ResetsAhead;         /* main's changes of it, less the reference's so far */
static long ResetsCounted;       /* ...as a miss was last counted for it */
static bool Ran;                 /* Musashi has run some of the main program */
static bool SndRan;              /* ...and of the sound program */
static bool SndActive;           /* Musashi is the sound CPU now */
static long Last;                /* the frame host_run runs to... */
static jmp_buf Reached;          /* ...and its way out: attract_loop never returns */
static int8_t Trap[ROM_END / 2]; /* 1 + the translation of each address, or 0 */

static int translated(uint32_t addr) { return addr < ROM_END ? Trap[addr / 2] - 1 : -1; }

/* Catches the sound side up to main's cycle, but not past the next line 240,
   which sync can put later than the grid has it. With a trace, the resets are the
   reference's, at its cycles. */
static void sound_catch_up(int64_t cycle)
{
    if (cycle > Line240 + FRAME_CYCLES)
        cycle = Line240 + FRAME_CYCLES;
    for (; ResetRead < Sync.reset_len; ResetRead++) {
        const hybrid_hold *h = &Sync.reset[ResetRead];
        if (Line240 + h->cycle > cycle)
            break;
        soundcpu_hold(h->held, Line240 + h->cycle);
        ResetsAhead--;
    }
    soundcpu_run_to(cycle);
}

/* Main's $80008 reads. The reference's echo decides, where there is one. A new
   echo comes up to a 120 kHz slice late in MAME, so it may show one read later there. */
uint16_t sound_echo(int after)
{
    sound_catch_up(Clock - after - SOUND_ACCESS);
    uint16_t echo = soundcpu_echo();
    if (EchoRead >= Sync.echo_len)
        return echo;
    uint16_t ref = Sync.echo[EchoRead++];
    if (echo != ref && !(EchoRead < Sync.echo_left && Sync.echo[EchoRead] == echo))
        HandshakeMisses++;
    return ref;
}

/* The sound program's $40000 reads, likewise from the reference. One begun before
   line 240 can be over after it, so it's the next frame's there: line 240 carries it
   over. */
uint16_t soundcpu_command(void)
{
    if (CommandRead >= Sync.command_left)
        return Command;
    uint16_t ref = Sync.command[CommandRead++];
    if (ref != Command)
        HandshakeMisses++;
    return ref;
}

void sound_command(uint16_t code, int after)
{
    sound_catch_up(Clock - after - SOUND_ACCESS);
    if (code != Command || Clock - Sent > HANDSHAKE_GAP)
        Handshakes++;
    Command = code, Sent = Clock;
    wr16(VREG_SOUND_LATCH, code);
}

void screen_flag(uint16_t flags, int after)
{
    wr16(VREG_SCREEN_FLAG, flags);
    if (MainHold == (flags >> 4 & 1))
        return;
    MainHold = !MainHold;
    ResetsAhead++;
    if (!Sync.traced) {
        sound_catch_up(Clock - after);
        soundcpu_hold(MainHold, Clock - after);
    }
}

/* The bus: mem, with ROM writes dropped and the sound side's registers acting. The
   inputs and DIPs are in mem at their addresses, put there by the frontend. */
static unsigned bus_read(unsigned a, int n)
{
    a &= MEM_SIZE - 1;
    if (a - IO_SOUND_ECHO < 2) {
        unsigned w = sound_echo(-MUSASHI_ACCESS);
        return n == 2 ? w : a & 1 ? w & 0xFF : w >> 8;
    }
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | mem[(a + (unsigned)i) & (MEM_SIZE - 1)];
    return v;
}

static void bus_write(unsigned a, unsigned v, int n)
{
    for (int i = n; i--; v >>= 8) {
        unsigned b = (a + (unsigned)i) & (MEM_SIZE - 1);
        if (b >= ROM_END)
            mem[b] = (uint8_t)v;
    }
    a &= MEM_SIZE - 2;
    if (a == VREG_SCREEN_FLAG)
        screen_flag(rd16(a), -MUSASHI_ACCESS);
    else if (a == VREG_SOUND_LATCH)
        sound_command(rd16(a), -MUSASHI_ACCESS);
}

/* Musashi's, for whichever CPU it's running. */
static unsigned cpu_read(unsigned a, int n)
{
    return SndActive ? soundcpu_read(a, n) : bus_read(a, n);
}
static void cpu_write(unsigned a, unsigned v, int n)
{
    if (SndActive)
        soundcpu_write(a, v, n);
    else
        bus_write(a, v, n);
}

unsigned int m68k_read_memory_8(unsigned int a) { return cpu_read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return cpu_read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return cpu_read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { cpu_write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { cpu_write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { cpu_write(a, v, 4); }

/* Musashi's count of the instruction it's in, which running the other CPU inside it would
   lose. */
extern int m68ki_initial_cycles, m68ki_remaining_cycles;
static int Initial, Remaining;
static void *Main, *Sound; /* its contexts, each while the other runs */

static void sound_enter(void)
{
    Initial = m68ki_initial_cycles, Remaining = m68ki_remaining_cycles;
    m68k_get_context(Main);
    m68k_set_context(Sound);
    SndActive = true;
}

static void sound_leave(void)
{
    m68k_get_context(Sound);
    m68k_set_context(Main);
    SndActive = false;
    m68ki_initial_cycles = Initial, m68ki_remaining_cycles = Remaining;
}

/* The original sound program on Musashi, from its reset. It's on the sound thread, and Musashi
   is main's while that waits. */
static void sound_original(void)
{
    sound_enter();
    m68k_pulse_reset();
    timing_step(); /* only the reset exception: no instruction runs */
    for (;;) {
        if (soundcpu_caught_up()) {
            sound_leave();
            soundcpu_wait();
            sound_enter();
        }
        SndRan = true;
        SndPc = reg(M68K_REG_PC);
        SndClock += timing_step();
    }
}

void snd_charge(uint32_t block, unsigned cycles)
{
    cover(COVER_SOUND, block);
    soundcpu_charge(block, cycles);
}

/* Musashi's set_reg(SR) leaves A7 alone; this swaps stacks as the 68000 does. */
static void set_sr(unsigned sr)
{
    unsigned usp = reg(M68K_REG_USP), ssp = reg(M68K_REG_ISP);
    set_reg(M68K_REG_SR, sr);
    set_reg(M68K_REG_USP, usp);
    set_reg(M68K_REG_ISP, ssp);
}

static void push(unsigned v, int n)
{
    unsigned sp = reg(M68K_REG_A7) - (unsigned)n;
    bus_write(sp, v, n);
    set_reg(M68K_REG_A7, sp);
}

static unsigned pop32(void)
{
    unsigned sp = reg(M68K_REG_A7);
    set_reg(M68K_REG_A7, sp + 4);
    return bus_read(sp, 4);
}

/* The highest raised IRQ above the mask, or 0. */
static int deliverable(void)
{
    unsigned mask = reg(M68K_REG_SR) >> 8 & 7;
    for (int level = 3; level > 0; level--)
        if (Pending >> level & 1 && (unsigned)level > mask)
            return level;
    return 0;
}

/* An autovectored interrupt as the 68000 takes it: SR and PC onto the
   supervisor stack, then the vector. Taken here, not through Musashi's IRQ
   line, so a handler in C would be entered like any trapped address. */
static void take_irq(int level)
{
    unsigned sr = reg(M68K_REG_SR), pc = reg(M68K_REG_PC);
    set_sr((sr & ~0x8700u) | 0x2000u | (unsigned)level << 8);
    push(pc, 4);
    push(sr, 2);
    set_reg(M68K_REG_PC, bus_read(0x60 + 4u * (unsigned)level, 4));
    Pending &= ~(1u << level);
    Clock += IRQ_ENTRY;
}

static void raise_irqs(void)
{
    if (!(Raised & 8) && Clock >= Line240 + IRQ3_AT)
        Pending |= 8, Raised |= 8;
    if (!(Raised & 2) && Clock >= Line240 + IRQ1_AT)
        Pending |= 2, Raised |= 2;
}

/* True if line 240 comes here: at an instruction boundary on Musashi at pc
   with usp, or in C at block. The model puts it where the clock reaches it,
   sync where the reference had it, within SYNC_WINDOW (ADR 0008). Where sync
   has to override the model, that's a model miss. */
static bool due(uint32_t pc, uint32_t usp, uint32_t block)
{
    int64_t t = Clock - (Line240 + FRAME_CYCLES);
    if (t < -SYNC_WINDOW)
        return false;
    int kind = Sync.kind;
    if (kind == SYNC_OVERRUN && (reg(M68K_REG_SR) >> 8 & 7) >= 2)
        kind = SYNC_NONE; /* masked, as in the power-on test: IRQ 2 waits anyway */
    uint32_t at = block ? block : pc;
    switch (kind) {
    case SYNC_SETTLED:
        if (t < 0)
            return false;
        if (at >= WAIT_SPIN && at <= WAIT_END)
            return true;
        if (block == WAIT_VBLANK && t < WAIT_CLR)
            return false; /* it was waiting by then: in time, if not in the spin yet */
        if (!Late)
            Late = true, Misses++; /* the model overran */
        return t >= SYNC_WINDOW;
    case SYNC_OVERRUN:
        if (block ? block == Sync.block : pc == Sync.pc && usp == Sync.usp)
            return true;
        if (t < SYNC_WINDOW)
            return false;
        Misses++;
        return true;
    default:
        return t >= 0;
    }
}

/* What's left of wait_vblank once line 240 has come at pc in its spin: in the
   original, and in C, which goes on from the end of the block charged. The cycles
   are tools/charges' for $71E-$738 (docs/research/cpu-timing.md). */
static int spin_left(uint32_t pc, bool in_c)
{
    switch (pc) {
    case WAIT_SPIN:
        return in_c ? 38 : 68;
    case WAIT_SPIN + 0x08:
        return 48;
    case WAIT_SPIN + 0x0A:
        return in_c ? 14 : 40;
    case WAIT_SPIN + 0x10:
        return 78; /* its tst came before the flag */
    default:
        return in_c ? 0 : 16; /* WAIT_END's rts */
    }
}

/* Sync where the original's addr has just run: one instruction on Musashi,
   or a block in C. */
static void sync_at(uint32_t addr, bool in_c)
{
    if (addr == IRQ2_HANDLER && Sync.irq_cycle) { /* re-anchor on the reference */
        Clock = Line240 + Sync.irq_cycle + STAMP_SKEW + (in_c ? IRQ2_JSR : 0) + SpinLag;
        Sync.irq_cycle = 0;
    }
    if (addr == WAIT_VBLANK && Sync.wait_cycle) { /* the tick's length */
        int64_t off = Clock - Line240 - Sync.wait_cycle;
        if ((off > SYNC_WINDOW || off < -SYNC_WINDOW) && !Late)
            Late = true, Misses++;
        Sync.wait_cycle = 0;
    }
}

/* The sound side at line 240, and how it stands against the reference. */
static void sound_line240(void)
{
    sound_catch_up(Line240 + FRAME_CYCLES);
    soundcpu_line240(Line240 + FRAME_CYCLES);
    SndPolling = snd_polling(SndPc);
    if (Sync.traced) {
        bool polling = snd_polling(Sync.snd_pc);
        SndSettled += polling;
        SndMisses += SndPolling != polling;
        /* one of main's resets came in another frame, or never: once for each */
        HandshakeMisses += ResetsAhead && ResetsAhead != ResetsCounted;
        ResetsCounted = ResetsAhead;
    }
    CommandRead = CommandRead > Sync.command_len ? CommandRead - Sync.command_len : 0;
    ResetRead = 0;
    if (!SndRan)
        SndFrontier = Frame + 1;
    else if (Frame && SndFrontier == Frame)
        SndFrontier--; /* it ran in the frame that ends here */
}

/* Line 240: the frontend, then IRQ 2. The grid stays put; with sync, the
   clock re-anchors on the reference at IRQ 2's flag write. */
static void line240(uint32_t at, bool in_c)
{
    sound_line240();
    SpinLag = Sync.kind == SYNC_SETTLED && at >= WAIT_SPIN && at <= WAIT_END
                  ? spin_left(Sync.pc, false) - spin_left(at, in_c)
                  : 0;
    Frame++;
    Line240 += FRAME_CYCLES;
    Raised = 0;
    Late = false;
    Pending |= 4;
    EchoRead = 0;
    if (!Ran)
        Frontier = Frame;
    if (Frontend)
        Frontend();
    if (Frame >= Last)
        longjmp(Reached, 1);
}

static void step(void);

/* Steps until the PC comes back to the sentinel. */
static void run_to_sentinel(void)
{
    while (reg(M68K_REG_PC) != SENTINEL)
        step();
}

/* Takes each interrupt the mask lets through, and runs its handler, in C or
   on Musashi, to its rte. The handler returns to a sentinel, which the dead
   stack keeps where the original has the interrupted PC. */
static void interrupts(void)
{
    for (int level; (level = deliverable());) {
        unsigned pc = reg(M68K_REG_PC);
        set_reg(M68K_REG_PC, SENTINEL);
        take_irq(level);
        run_to_sentinel();
        set_reg(M68K_REG_PC, pc);
    }
}

/* One step: an interrupt, a translated routine, or one instruction. */
static void step(void)
{
    int level = deliverable(), t;
    unsigned pc = reg(M68K_REG_PC);
    if (level)
        take_irq(level);
    else if (Traps && (t = translated(pc)) >= 0) {
        Translated[t].fn(); /* it charges its own rts or rte */
        if (Jumped)
            Jumped = false;
        else if (Translated[t].rte) {
            unsigned sp = reg(M68K_REG_A7), sr = bus_read(sp, 2);
            set_reg(M68K_REG_A7, sp + 2);
            set_reg(M68K_REG_PC, pop32());
            set_sr(sr);
        } else
            set_reg(M68K_REG_PC, pop32());
    } else {
        if (!Ran)
            Ran = true, Frontier = Frame > 0 ? Frame - 1 : 0;
        cover(COVER_ORIGINAL, pc);
        Clock += timing_step();
        sync_at(pc, false);
    }
    raise_irqs();
    if (due(reg(M68K_REG_PC), reg(M68K_REG_USP), 0))
        line240(reg(M68K_REG_PC), false);
}

/* From charge(): line 240 and interrupts come at C's block boundaries too. */
void at_block(uint32_t block)
{
    cover(COVER_MAIN, block);
    sync_at(block, true);
    raise_irqs();
    if (due(0, 0, block))
        line240(block, true);
    interrupts();
}

/* Only from C that Musashi trapped to (step), which unwinds straight to it. */
void jump_original(uint32_t addr, const uint32_t regs[15])
{
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, regs[r]);
    set_reg(M68K_REG_PC, addr);
    Jumped = true;
}

void user_mode(uint32_t usp)
{
    set_reg(M68K_REG_USP, usp);
    set_sr(0);
    interrupts();
}

void host_init(const romset *rs, uint16_t dsw)
{
    memset(mem, 0, MEM_SIZE);
    memcpy(mem, rs->main, sizeof rs->main);
    wr16(IO_DSW, dsw);
    for (int i = 0; i < (int)(sizeof Translated / sizeof *Translated); i++)
        Trap[Translated[i].addr / 2] = (int8_t)(i + 1);
    timing_init();
    if (!Main && (!(Main = malloc(m68k_context_size())) || !(Sound = malloc(m68k_context_size()))))
        abort();
    m68k_get_context(Sound); /* as initialised: a 68000 */
    SndProgram = Traps ? snd_reset : sound_original;
    soundcpu_init(rs->sound, sizeof rs->sound, rs->oki1, rs->oki2);
    host_reset();
}

void host_reset(void)
{
    Line240 = 0; /* MAME powers on at line 240 */
    Frame = Misses = Frontier = 0;
    Pending = Raised = 0;
    Late = Ran = SndRan = Jumped = MainHold = false;
    SndMisses = SndSettled = SndFrontier = Handshakes = HandshakeMisses = 0;
    ResetsAhead = ResetsCounted = 0;
    CommandRead = ResetRead = 0;
    Command = 0;
    Sent = -HANDSHAKE_GAP - 1;
    soundcpu_power_on();
    m68k_pulse_reset();
    Clock = timing_step(); /* the reset exception's cycles: no instruction runs */
}

void host_run(long last)
{
    Last = last;
    if (!setjmp(Reached))
        for (;;)
            step();
}
