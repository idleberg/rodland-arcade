/* The hybrid dev build (ADR 0009), from ticket 03's prototype, with ADR 0008's
   clock and sync. Never shipped. */
#include "hybrid.h"

#include <setjmp.h>
#include <string.h>

#include "game.h"
#include "m68k.h"
#include "mem.h"
#include "timing.h"

#define SENTINEL 0xFFFFF0u /* return address past the 20-bit bus: never real code */
#define ROM_END 0x060000u
#define IO_SOUND_ECHO 0x080008u /* the sound CPU's echo of VREG_SOUND_LATCH */
#define IRQ_ENTRY (44 + 9)      /* MAME's is 44 + 6..15 (docs/research/cpu-timing.md) */
#define IRQ3_AT (39 * 406)      /* line 16, from line 240 */
#define IRQ1_AT (119 * 406)     /* line 96 */
#define WAIT_VBLANK 0x00071Eu   /* its first instruction clears VBLANK_FLAG */
#define IRQ2_HANDLER 0x000420u  /* its first instruction writes VBLANK_FLAG */
#define IRQ2_JSR 20             /* the C charges the jsr after that write with it */
#define STAMP_SKEW 2            /* the hybrid stamps that write later than MAME's tap: the median */

hybrid_sync Sync;
long Frame, Misses, Frontier;
bool Traps = true;
void (*Frontend)(void);

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

/* Routines that take their arguments in registers, called from Musashi. */
static void fill_words_regs(void)
{
    fill_words(reg(M68K_REG_A0), reg(M68K_REG_A1), (uint16_t)reg(M68K_REG_D0));
}
static void obj_ram_build_regs(void) { obj_ram_build(reg(M68K_REG_A0)); }
static void match_input_code_regs(void) { match_input_code(reg(M68K_REG_A0)); }
static void draw_text_regs(void)
{
    set_reg(M68K_REG_D7, draw_text(reg(M68K_REG_A0), (uint16_t)reg(M68K_REG_D0),
                                   (uint16_t)reg(M68K_REG_D1), (uint16_t)reg(M68K_REG_D2)));
}
static void draw_number_regs(void)
{
    draw_number(reg(M68K_REG_A0), (uint16_t)reg(M68K_REG_D0), (uint16_t)reg(M68K_REG_D1),
                (uint16_t)reg(M68K_REG_D2), reg(M68K_REG_D3) & 15);
}
static void draw_credits_regs(void) { draw_credits((uint16_t)reg(M68K_REG_D5)); }
static void warp_find_regs(void) { set_reg(M68K_REG_D7, warp_find(reg(M68K_REG_D7))); }
static void round_scroll_in_regs(void)
{
    set_reg(M68K_REG_D7, round_scroll_in(reg(M68K_REG_D7) & 0xFFFF));
}

/* Three longs on the stack above the return address. */
static uint32_t arg(unsigned n) { return rd32(reg(M68K_REG_A7) + 4 + 4 * n); }
static void draw_map16_args(void) { draw_map16(arg(0), arg(1), (uint16_t)arg(2)); }
static void draw_map32_args(void) { draw_map32(arg(0), arg(1), (uint16_t)arg(2)); }

/* Whole translations, which Musashi's calls and interrupts are trapped to.
   Those only part translated or called from C alone aren't here. */
static const struct {
    uint32_t addr;
    void (*fn)(void);
    bool rte; /* an interrupt handler */
} Translated[] = {
    {0x000400, reset, false},
    {0x000406, enter_user_mode, false},
    {0x000418, irq1_handler, true},
    {0x000420, irq2_handler, true},
    {0x000430, irq3_handler, true},
    {0x00071E, wait_vblank, false},
    {0x00085A, fill_words_regs, false},
    {0x000D5A, obj_ram_build_regs, false},
    {0x000E78, draw_text_regs, false},
    {0x000EEC, draw_number_regs, false},
    {0x00136E, bookkeeping_clear, false},
    {0x0022FA, game_main, false},
    {0x002B00, match_input_code_regs, false},
    {0x0039EC, sound_update, false},
    {0x003CBE, sound_reset, false},
    {0x0078F2, draw_credits_regs, false},
    {0x0079E4, draw_high_score, false},
    {0x007A7E, high_score_load, false},
    {0x007A8A, high_name_load, false},
    {0x007ADE, draw_scene, false},
    {0x007E24, ladders_step, false},
    {0x00E3EC, player1_init, false},
    {0x00E49E, player1_clear, false},
    {0x00E4F8, player2_init, false},
    {0x00E5AA, player2_clear, false},
    {0x012DB0, enemies_init, false},
    {0x016B20, clear_scroll1, false},
    {0x016B40, clear_scroll2, false},
    {0x016B60, clear_scroll3, false},
    {0x016B80, draw_map16_args, false},
    {0x016C98, draw_map32_args, false},
    {0x016E74, sprites_init, false},
    {0x016ED2, clear_sprites, false},
    {0x016F0A, palette_load_banks, false},
    {0x017524, warps_init, false},
    {0x0175A4, warp_find_regs, false},
    {0x0177B8, risers_init, false},
    {0x0177F4, risers_step, false},
    {0x017A7A, drifters_init, false},
    {0x017AB6, drifters_step, false},
    {0x017E26, bobbers_init, false},
    {0x017E6A, bobbers_step, false},
    {0x01EDC0, hiscore_init, false},
    {0x01F830, hiscore_check, false},
    {0x0215E2, power_on_test, false},
    {0x029D2C, round_scroll_in_regs, false},
    {0x04E228, objects_init, false},
};

static int64_t Line240;          /* when frame Frame's line 240 came; the next is a frame on */
static unsigned Pending;         /* bit n: IRQ n raised and not yet taken (MAME's HOLD_LINE) */
static unsigned Raised;          /* bit n: this frame's IRQ n was raised */
static bool Late;                /* this frame is already a model miss */
static size_t EchoRead;          /* of Sync.echo */
static bool Ran;                 /* Musashi has run some of the main program */
static bool Jumped;              /* the C has gone on in the original: no rts for it */
static long Last;                /* the frame hybrid_run runs to... */
static jmp_buf Reached;          /* ...and its way out: attract_loop never returns */
static int8_t Trap[ROM_END / 2]; /* 1 + the translation of each address, or 0 */

static int translated(uint32_t addr) { return addr < ROM_END ? Trap[addr / 2] - 1 : -1; }

/* The sound echo stub: the reference's reads while there are any, else the
   last command, at once. The sound program's own timing is ticket 10's. */
uint16_t sound_echo(void)
{
    return EchoRead < Sync.echo_len ? Sync.echo[EchoRead++] : rd16(VREG_SOUND_LATCH);
}

/* The bus: mem, with ROM writes dropped and the echo stubbed. The inputs and
   DIPs are in mem at their addresses, put there by the frontend. */
static unsigned bus_read(unsigned a, int n)
{
    a &= MEM_SIZE - 1;
    if (a - IO_SOUND_ECHO < 2) {
        unsigned w = sound_echo();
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

/* Sync where the original's addr has just run: one instruction on Musashi,
   or a block in C. */
static void sync_at(uint32_t addr, bool in_c)
{
    if (addr == IRQ2_HANDLER && Sync.irq_cycle) { /* re-anchor on the reference */
        Clock = Line240 + Sync.irq_cycle + STAMP_SKEW + (in_c ? IRQ2_JSR : 0);
        Sync.irq_cycle = 0;
    }
    if (addr == WAIT_VBLANK && Sync.wait_cycle) { /* the tick's length */
        int64_t off = Clock - Line240 - Sync.wait_cycle;
        if ((off > SYNC_WINDOW || off < -SYNC_WINDOW) && !Late)
            Late = true, Misses++;
        Sync.wait_cycle = 0;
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
        Clock += timing_step();
        sync_at(pc, false);
    }
    raise_irqs();
    if (due(reg(M68K_REG_PC), reg(M68K_REG_USP), 0))
        line240();
}

/* From charge(): line 240 and interrupts come at C's block boundaries too. */
void at_block(uint32_t block)
{
    sync_at(block, true);
    raise_irqs();
    if (due(0, 0, block))
        line240();
    interrupts();
}

void call_original(uint32_t addr, uint32_t ret)
{
    unsigned pc = reg(M68K_REG_PC), sp = reg(M68K_REG_A7);
    push(ret, 4);
    set_reg(M68K_REG_PC, addr);
    while (reg(M68K_REG_PC) != ret || reg(M68K_REG_A7) != sp)
        step();
    set_reg(M68K_REG_PC, pc);
}

/* The registers go on the stack as movem.l D0-D6/A0-A6, -(A7) has them. */
void call_original_saved(uint32_t addr, uint32_t ret)
{
    unsigned sp = reg(M68K_REG_A7), r[15];
    for (int i = 15; i--;) {
        r[i] = reg(M68K_REG_D0 + i);
        if (i != 7)
            push(r[i], 4);
    }
    call_original(addr, ret);
    for (int i = 0; i < 15; i++)
        if (i != 7)
            set_reg(M68K_REG_D0 + i, r[i]);
    set_reg(M68K_REG_A7, sp);
}

void push_return(uint32_t ret) { push(ret, 4); }
void pop_return(void) { pop32(); }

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

void hybrid_init(const uint8_t *program, size_t size, uint16_t dsw)
{
    memset(mem, 0, MEM_SIZE);
    memcpy(mem, program, size);
    wr16(IO_DSW, dsw);
    for (int i = 0; i < (int)(sizeof Translated / sizeof *Translated); i++)
        Trap[Translated[i].addr / 2] = (int8_t)(i + 1);
    timing_init();
    hybrid_reset();
}

void hybrid_reset(void)
{
    Line240 = 0; /* MAME powers on at line 240 */
    Frame = Misses = Frontier = 0;
    Pending = Raised = 0;
    Late = Ran = Jumped = false;
    m68k_pulse_reset();
    Clock = timing_step(); /* the reset exception's cycles: no instruction runs */
}

void hybrid_run(long last)
{
    Last = last;
    if (!setjmp(Reached))
        for (;;)
            step();
}
