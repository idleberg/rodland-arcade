/* The hybrid dev build (ADR 0009), from ticket 03's prototype, with ADR 0008's
   clock and sync. Never shipped. */
#include "hybrid.h"

#include <string.h>

#include "game.h"
#include "m68k.h"
#include "mem.h"
#include "timing.h"

#define SENTINEL 0xFFFFF0u /* return address past the 20-bit bus: never real code */
#define ROM_END 0x060000u
#define IO_DSW 0x080006u
#define IO_SOUND_ECHO 0x080008u /* the sound CPU's reply... */
#define IO_SOUND_CMD 0x084308u  /* ...to main's command */
#define IRQ_ENTRY (44 + 9)      /* MAME's is 44 + 6..15 (docs/research/cpu-timing.md) */
#define IRQ3_AT (39 * 406)      /* line 16, from line 240 */
#define IRQ1_AT (119 * 406)     /* line 96 */
#define WAIT_VBLANK 0x00071Eu /* its first instruction clears VBLANK_FLAG */
#define IRQ2_HANDLER 0x000420u /* its first instruction writes VBLANK_FLAG */
#define STAMP_SKEW 2 /* the hybrid stamps that write later than MAME's tap: the median */

hybrid_sync Sync;
long Frame, Misses;
bool Traps = true;
void (*Frontend)(void);

static const struct {
    uint32_t addr;
    void (*fn)(void);
} Translated[] = {
    {0x016ED2, clear_sprites},
};

static int64_t Line240;  /* when frame Frame's line 240 came; the next is a frame on */
static unsigned Pending; /* bit n: IRQ n raised and not yet taken (MAME's HOLD_LINE) */
static unsigned Raised;  /* bit n: this frame's IRQ n was raised */
static bool Late;        /* this frame is already a model miss */
static size_t EchoRead;  /* of Sync.echo */

void (*hybrid_translation(uint32_t addr))(void)
{
    for (size_t i = 0; i < sizeof Translated / sizeof *Translated; i++)
        if (Translated[i].addr == addr)
            return Translated[i].fn;
    return NULL;
}

/* The sound echo stub: the reference's reads while there are any, else the
   last command, at once. The sound program's own timing is ticket 10's. */
static unsigned echo(void)
{
    return EchoRead < Sync.echo_len ? Sync.echo[EchoRead++] : rd16(IO_SOUND_CMD);
}

/* The bus: mem, with ROM writes dropped and the echo stubbed. The inputs and
   DIPs are in mem at their addresses, put there by the frontend. */
static unsigned bus_read(unsigned a, int n)
{
    a &= MEM_SIZE - 1;
    if (a - IO_SOUND_ECHO < 2) {
        unsigned w = echo();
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
}

unsigned int m68k_read_memory_8(unsigned int a) { return bus_read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return bus_read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return bus_read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { bus_write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { bus_write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { bus_write(a, v, 4); }

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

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
    switch (kind) {
    case SYNC_SETTLED:
        if (t < 0)
            return false;
        if (!block && pc >= WAIT_SPIN && pc <= WAIT_END)
            return true;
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

/* Line 240: the frontend, then IRQ 2. The grid stays put; with sync, the
   clock re-anchors on the reference at IRQ 2's flag write. */
static void line240(void)
{
    Frame++;
    Line240 += FRAME_CYCLES;
    Raised = 0;
    Late = false;
    Pending |= 4;
    EchoRead = 0;
    if (Frontend)
        Frontend();
}

/* One step: an interrupt, a translated routine, or one instruction. */
static void step(void)
{
    int level = deliverable();
    void (*fn)(void);
    if (level)
        take_irq(level);
    else if (Traps && (fn = hybrid_translation(reg(M68K_REG_PC)))) {
        fn(); /* it charges its own rts */
        set_reg(M68K_REG_PC, pop32());
    } else {
        unsigned pc = reg(M68K_REG_PC);
        Clock += timing_step();
        if (pc == IRQ2_HANDLER && Sync.irq_cycle) { /* re-anchor on the reference */
            Clock = Line240 + Sync.irq_cycle + STAMP_SKEW;
            Sync.irq_cycle = 0;
        }
        if (pc == WAIT_VBLANK && Sync.wait_cycle) { /* the tick's length */
            int64_t off = Clock - Line240 - Sync.wait_cycle;
            if ((off > SYNC_WINDOW || off < -SYNC_WINDOW) && !Late)
                Late = true, Misses++;
            Sync.wait_cycle = 0;
        }
    }
    raise_irqs();
    if (due(reg(M68K_REG_PC), reg(M68K_REG_USP), 0))
        line240();
}

/* From charge(): line 240 and interrupts come at C's block boundaries too.
   A handler runs on Musashi and returns to a sentinel, which the dead stack
   keeps where the original has the interrupted PC. */
void at_block(uint32_t block)
{
    raise_irqs();
    if (due(0, 0, block))
        line240();
    for (int level; (level = deliverable());) {
        unsigned pc = reg(M68K_REG_PC);
        set_reg(M68K_REG_PC, SENTINEL);
        take_irq(level);
        while (reg(M68K_REG_PC) != SENTINEL)
            step();
        set_reg(M68K_REG_PC, pc);
    }
}

void hybrid_init(const uint8_t *program, size_t size, uint16_t dsw)
{
    memset(mem, 0, MEM_SIZE);
    memcpy(mem, program, size);
    wr16(IO_DSW, dsw);
    Clock = Line240 = 0; /* MAME powers on at line 240 */
    Frame = Misses = 0;
    Pending = Raised = 0;
    Late = false;
    timing_init();
    m68k_pulse_reset(); /* the first step takes the reset exception's cycles */
}

void hybrid_run(long last)
{
    while (Frame < last)
        step();
}
