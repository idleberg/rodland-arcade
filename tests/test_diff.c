/* Per-routine differential tests (ADR 0005): Musashi runs an original routine
   from the decrypted program on one copy of memory, its C translation runs on
   another, identical copy, and the test compares all of memory but the dead
   stacks, the registers, and the cycles. Needs the romset: 77 (skip)
   without it. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "m68k.h"
#include "mem.h"
#include "romset.h"
#include "timing.h"

#define SENTINEL 0xFFFFF0u /* return address past the 20-bit bus: never real code */
#define MAX_STEPS 100000000L
#define STACK_DEAD 0x200u
#define USER_STACK 0x0F8000u /* enter_user_mode's */
#define ALL_REGS 0x7FFFu

static romset Rs;
static uint8_t Orig[MEM_SIZE]; /* the original's memory, as Musashi sees it */

static unsigned orig_read(unsigned a, int n)
{
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | Orig[(a + i) & (MEM_SIZE - 1)];
    return v;
}

static void orig_write(unsigned a, unsigned v, int n)
{
    for (int i = n; i--; v >>= 8)
        Orig[(a + i) & (MEM_SIZE - 1)] = (uint8_t)v;
}

unsigned int m68k_read_memory_8(unsigned int a) { return orig_read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return orig_read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return orig_read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { orig_write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { orig_write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { orig_write(a, v, 4); }

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }

/* The board around a test, if it needs one: called before each instruction
   the original runs and at each block the port charges, with its address.
   It may change memory as an interrupt or a switch would, and returns true
   where the run stops. Both sides reach a block's first address before its
   work, so it sees them at the same points. */
static bool (*Board)(bool port, uint32_t at);
static int Visits[2]; /* for the board: the original's, the port's */
static uint32_t Stop; /* the original stops here, where the port goes on in it */
static uint32_t In[15];
static jmp_buf Out;
static bool Jumped, UserMode;
static uint32_t JumpTo, JumpRegs[15], Usp;

static uint8_t *side(bool port) { return port ? mem : Orig; }

/* The port's host. */
void at_block(uint32_t block)
{
    if (Board && Board(true, block))
        longjmp(Out, 1);
}

void call_original(uint32_t addr)
{
    fprintf(stderr, "diff: the port calls the original at $%06X\n", addr);
    exit(1);
}

void jump_original(uint32_t addr, const uint32_t regs[15])
{
    Jumped = true;
    JumpTo = addr;
    memcpy(JumpRegs, regs, sizeof JumpRegs);
    longjmp(Out, 1);
}

void user_mode(uint32_t usp)
{
    UserMode = true;
    Usp = usp;
}

/* Fresh memory for a test: noise, so a missed write shows, then the
   program. The test then writes what it needs into mem. */
static void setup(void)
{
    uint32_t x = 1;
    for (uint32_t a = 0; a < MEM_SIZE; a++) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        mem[a] = (uint8_t)x;
    }
    memcpy(mem, Rs.main, sizeof Rs.main);
    Board = NULL;
    Stop = 0;
    for (int r = 0; r < 15; r++)
        In[r] = 0x11111111u * (uint32_t)(r + 1);
}

/* Calls the original at entry with D0-A6 from In, on the reset stack, until
   it returns (rts, or rte if rte), reaches Stop, or the board stops it.
   Leaves the registers in Musashi, and returns the cycles it took. */
static int64_t orig_call(uint32_t entry, bool rte)
{
    m68k_pulse_reset(); /* supervisor, A7 from the reset vector */
    m68k_execute(1);    /* only takes the reset exception's cycles */
    for (int r = 0; r < 15; r++)
        m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), In[r]);
    unsigned sp = reg(M68K_REG_A7) - 4;
    orig_write(sp, SENTINEL, 4);
    if (rte)
        orig_write(sp -= 2, reg(M68K_REG_SR), 2);
    m68k_set_reg(M68K_REG_A7, sp);
    m68k_set_reg(M68K_REG_PC, entry);
    int64_t cycles = 0;
    for (long n = 0;; n++) {
        uint32_t pc = reg(M68K_REG_PC);
        if (pc == SENTINEL || pc == Stop || (Board && Board(false, pc)))
            return cycles;
        if (n == MAX_STEPS) {
            fprintf(stderr, "diff: $%06X doesn't return, pc $%06X\n", entry, pc);
            exit(1);
        }
        cycles += timing_step();
    }
}

static bool dead(uint32_t a, uint32_t sp) { return a < sp && a >= sp - STACK_DEAD; }

/* Runs the original at entry and the port's fn on the memory the test set
   up, and compares. The port leaves the registers as they were, but for
   those the original changes and nothing reads (bit n of clobbers: D0-A6);
   where it goes on in the original, the registers it hands over. */
static bool run(const char *name, uint32_t entry, void (*fn)(void), uint16_t clobbers, bool rte)
{
    memcpy(Orig, mem, MEM_SIZE);
    Visits[0] = Visits[1] = 0;
    uint32_t ssp = orig_read(0, 4);
    int64_t orig = orig_call(entry, rte);
    Clock = 0;
    Jumped = UserMode = false;
    if (!setjmp(Out))
        fn();

    static const char *names[] = {"D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
                                  "A0", "A1", "A2", "A3", "A4", "A5", "A6"};
    const char *why = NULL;
    char buf[128];
    if (Stop && !(Jumped && JumpTo == Stop))
        why = "the port doesn't go on in the original there";
    for (int r = 0; r < 15 && !why; r++) {
        uint32_t port = Stop ? JumpRegs[r] : In[r];
        if (!(clobbers >> r & 1) && reg(M68K_REG_D0 + r) != port)
            snprintf(buf, sizeof buf, "%s: original $%08X, port $%08X", names[r],
                     reg(M68K_REG_D0 + r), port),
                why = buf;
    }
    if (!why && UserMode && reg(M68K_REG_USP) != Usp)
        snprintf(buf, sizeof buf, "USP: original $%06X, port $%06X", reg(M68K_REG_USP), Usp),
            why = buf;
    for (uint32_t a = 0; a < MEM_SIZE && !why; a++)
        if (mem[a] != Orig[a] && !dead(a, ssp) && !dead(a, USER_STACK))
            snprintf(buf, sizeof buf, "$%06X: original $%02X, port $%02X", a, Orig[a], mem[a]),
                why = buf;
    if (!why && Clock != orig)
        snprintf(buf, sizeof buf, "original %lld cycles, port %lld", (long long)orig,
                 (long long)Clock),
            why = buf;
    if (why)
        fprintf(stderr, "diff: %s: %s\n", name, why);
    return !why;
}

static void port_fill_words(void) { fill_words(In[8], In[9], (uint16_t)In[0]); }
static void port_obj_ram_build(void) { obj_ram_build(In[8]); }

static bool test_leaves(void)
{
    bool ok = true;
    setup();
    ok &= run("clear_sprites", 0x016ED2, clear_sprites, 0, false);
    static const uint32_t Fill[][2] = {{0x090000, 0x090100}, {0x090000, 0x090002},
                                       {0x090000, 0x090000}};
    for (int i = 0; i < 3; i++) {
        setup();
        In[0] = 0x1234ABCD, In[8] = Fill[i][0], In[9] = Fill[i][1];
        ok &= run("fill_words", 0x00085A, port_fill_words, 0, false);
    }
    setup();
    In[8] = 0x04B7DA; /* OBJ_LAYOUT */
    ok &= run("obj_ram_build", 0x000D5A, port_obj_ram_build, 0, false);
    for (int i = 0; i < 4; i++) {
        setup();
        wr16(0x0F3012, (uint16_t)(i & 1));
        wr16(0x0F3046, (uint16_t)(1 + (i >> 1)));
        ok &= run("palette_load_banks", 0x016F0A, palette_load_banks, 0, false);
    }
    for (int banks = 0; banks < 16; banks += 5) {
        setup();
        for (int b = 0; b < 4; b++) {
            wr16(0x0F496C + 6u * b, banks >> b & 1 ? 0xFFFF : 0);
            wr32(0x0F496E + 6u * b, 0x046FBA + 0x200u * b);
        }
        ok &= run("palette_upload", 0x016F8C, palette_upload, 0, false);
    }
    static const struct {
        const char *name;
        uint32_t entry, flag;
        void (*fn)(void);
    } Off[] = {{"palette_fade_step", 0x017056, 0x0F4984, palette_fade_step},
               {"palette_fade_out_step", 0x017200, 0x0F498E, palette_fade_out_step},
               {"palette_blink_step", 0x0172B6, 0x0F4996, palette_blink_step},
               {"palette_cycle_step", 0x0173A2, 0x0F519C, palette_cycle_step}};
    for (int i = 0; i < 4; i++) {
        setup();
        wr16(Off[i].flag, 0);
        ok &= run(Off[i].name, Off[i].entry, Off[i].fn, 0, false);
    }
    setup();
    ok &= run("rng_step", 0x0039BE, rng_step, 0, false);
    setup();
    ok &= run("irq1_nop", 0x00390C, irq1_nop, 0, false);
    setup();
    ok &= run("irq3_handler", 0x000430, irq3_handler, 0, true);
    for (int i = 0; i < 2; i++) {
        setup();
        wr16(0x0F0D7A, (uint16_t)i);
        ok &= run("hiscore_init", 0x01EDC0, hiscore_init, 0, false);
        setup();
        wr16(FLIP_SCREEN, (uint16_t)i);
        ok &= run("sound_reset", 0x003CBE, sound_reset, 0, false);
    }
    setup(); /* its only caller, bookkeeping_call, keeps every register */
    ok &= run("bookkeeping_clear", 0x00136E, bookkeeping_clear, 1 | 1 << 8 | 1 << 9, false);
    for (int i = 0; i < 4; i++) {
        setup();
        wr16(0x0F22D6, (uint16_t)(i & 1));
        wr16(0x0F22D8, (uint16_t)(i & 2));
        wr32(0x0F22CE, 0xFFFFFFFF);
        ok &= run("bookkeeping_tick", 0x001B2C, bookkeeping_tick, 0, false);
    }
    return ok;
}

/* The inputs, coins and credits, read once a frame in vblank. */
static bool test_inputs(void)
{
    bool ok = true;
    static const uint16_t System[] = {0xFFFF, 0xFFDF, 0x0000, 0x1234};
    for (int i = 0; i < 4; i++) {
        setup();
        wr16(IO_SYSTEM, System[i]);
        ok &= run("read_system_inputs", 0x000738, read_system_inputs, 0, false);
        setup();
        wr16(IO_P1, System[i]);
        wr16(IO_P1 + 2, System[3 - i]);
        ok &= run("read_player_inputs", 0x0006A4, read_player_inputs, 0, false);
    }
    /* every coinage, latched or not, so free play too */
    for (unsigned sw1 = 0; sw1 < 0x40; sw1++)
        for (int latched = 0; latched < 2; latched++) {
            setup();
            mem[IO_DSW] = (uint8_t)(0xC0 | sw1);
            wr16(0x0F0D74, (uint16_t)latched);
            ok &= run("coinage_read", 0x003868, coinage_read, 0, false);
        }
    /* each coin switch pressed or not, with its held flag set or not */
    for (unsigned sys = 0; sys < 8; sys++)
        for (unsigned held = 0; held < 8; held++) {
            setup();
            wr16(IO_SYSTEM, (uint16_t)(0xFF1F | sys << 5));
            for (unsigned k = 0; k < 3; k++)
                wr16(0x0F0D66 + 4 * k, held >> k & 1 ? 0xFFFF : 0);
            ok &= run("coin_switches", 0x003714, coin_switches, 0, false);
        }
    /* the credits at, below and near 99, with coins short of a ratio or not */
    static const uint16_t Credits[] = {0x00, 0x45, 0x98, 0x99};
    for (int c = 0; c < 4; c++)
        for (unsigned pending = 0; pending < 4; pending++) {
            setup();
            wr16(0x0F0D62, Credits[c]);
            wr16(0x0F0D68, (uint16_t)(pending & 1));
            wr16(0x0F0D6C, (uint16_t)pending);
            wr16(0x0F0D70, (uint16_t)(3 - pending));
            wr32(0x0F0D72, 0x00020001); /* coin A: 2 coins 1 credit */
            wr32(0x0F0D76, 0x00010004); /* coin B: 1 coin 4 credits */
            ok &= run("credits_update", 0x0037C6, credits_update, 0, false);
        }
    setup(); /* no coinage latched yet */
    wr32(0x0F0D72, 0);
    ok &= run("credits_update", 0x0037C6, credits_update, 0, false);
    return ok;
}

/* IRQ 2's flag, set at the original's first arrival at wait_vblank's flag
   test, and at the port's first charge there. */
static bool board_frame(bool port, uint32_t at)
{
    if (at == 0x00072E && !Visits[port]++)
        side(port)[VBLANK_FLAG] = 0xFF;
    return false;
}

/* The service switch on at the start: IRQ 2 at the third pass of the switch
   test, the switch off at the fifth. */
static bool board_service(bool port, uint32_t at)
{
    if (at != 0x000724)
        return false;
    int n = ++Visits[port];
    if (n == 3)
        side(port)[VBLANK_FLAG] = 0xFF;
    if (n == 5)
        side(port)[IO_DSW] |= 0x80;
    return false;
}

/* ram_error hangs: the port is stopped at its first charge of the hang
   loop, the original once it's been round it. */
static bool board_hang(bool port, uint32_t at)
{
    return at == 0x0215C2 && ++Visits[port] == (port ? 1 : 2);
}

static unsigned RamTest, RamPos, RamStride;
static void port_ram_error(void) { ram_error(RamTest, In[9], RamPos, RamStride); }

/* wait_vblank, the service switch's freeze in it, and ram_error, which no
   run reaches. */
static bool test_waits(void)
{
    bool ok = true;
    setup();
    mem[IO_DSW] = 0xBF;
    Board = board_frame;
    ok &= run("wait_vblank", 0x00071E, wait_vblank, 0, false);
    setup();
    mem[IO_DSW] = 0x3F;
    Board = board_service;
    ok &= run("wait_vblank, service switch", 0x00071E, wait_vblank, 0, false);
    for (RamTest = 0; RamTest < 4; RamTest++)
        for (int layout = 0; layout < 2; layout++) {
            setup();
            Board = board_hang;
            RamPos = layout ? 2 : 0, RamStride = layout ? 2 : 0x40;
            In[3] = In[5] = RamPos, In[4] = In[6] = RamStride, In[7] = RamTest;
            In[9] = 0x08E124;
            ok &= run("ram_error", 0x021502, port_ram_error, ALL_REGS, false);
        }
    return ok;
}

/* The registers as the power-on test leaves them for main. */
static const uint32_t AtMain[15] = {0, 0x180, 0x1800000, 0, 0x40, 0, 0x40, 3,
                                    0x0F8000, 0x09BFFF, 0x0FFFFF, 0, 0, 0, 0};

/* main with every SW2 setting, which covers the difficulty with SW2 1-2's
   carry, flip screen and the default episode, and with the service switch,
   which goes on in the original into test mode. Then boot from reset. */
static bool test_boot(void)
{
    bool ok = true;
    for (unsigned dsw = 0; dsw < 0x200; dsw++) {
        setup();
        memcpy(In, AtMain, sizeof In);
        mem[IO_DSW] = dsw & 0x100 ? 0x3F : 0xBF;
        mem[IO_DSW + 1] = (uint8_t)dsw;
        Board = board_frame;
        Stop = dsw & 0x100 ? 0x002322 : 0x0023F2;
        char name[32];
        snprintf(name, sizeof name, "main, DSW $%02X%02X", mem[IO_DSW], mem[IO_DSW + 1]);
        ok &= run(name, 0x0022FA, game_main, 0, false);
    }
    setup();
    memset(In, 0, sizeof In); /* Musashi's at reset */
    wr16(IO_DSW, 0xBFFF);
    Board = board_frame;
    Stop = 0x0023F2;
    ok &= run("boot", 0x000400, reset, 0, false);
    return ok;
}

int main(void)
{
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir)
        return 77; /* as in CI (ADR 0002) */
    char err[1024];
    if (!romset_load(dir, &Rs, err, sizeof err)) {
        fprintf(stderr, "diff: %s\n", err);
        return 1;
    }
    timing_init();
    bool ok = true;
    ok &= test_leaves();
    ok &= test_inputs();
    ok &= test_waits();
    ok &= test_boot();
    return ok ? 0 : 1;
}
