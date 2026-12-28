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

#include "actors.h"
#include "cover.h"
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
#define OBJECTS_CLOBBER 0x1FFFu /* D0-A4 */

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
static bool Ran[MEM_SIZE / 2]; /* where the original has been in this run, */
static uint32_t Stray;         /* and a block the port charged where it hasn't */
static uint32_t JumpTo, JumpRegs[15], Usp;

static uint8_t *side(bool port) { return port ? mem : Orig; }

/* The port's host. */
const bool HasEpisode2 = true;

void at_block(uint32_t block)
{
    bool ran = Ran[block / 2];
    if (ran)
        cover(COVER_MAIN, block);
    if (Board && Board(true, block))
        longjmp(Out, 1);
    if (!ran)
        Stray = block;
}

uint16_t sound_echo(int after)
{
    (void)after;
    return rd16(0x080008);
}
void sound_command(uint16_t code, int after)
{
    (void)after;
    wr16(VREG_SOUND_LATCH, code);
}
void screen_flag(uint16_t flags, int after)
{
    (void)after;
    wr16(VREG_SCREEN_FLAG, flags);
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
        Ran[pc / 2] = true;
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
    memset(Ran, 0, sizeof Ran);
    Stray = 0;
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
    if (!why && Stray)
        snprintf(buf, sizeof buf, "the original never runs $%06X", Stray), why = buf;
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
    static const uint32_t Fill[][2] = {
        {0x090000, 0x090100}, {0x090000, 0x090002}, {0x090000, 0x090000}};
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

/* A switch that bounces under the loop that waits for 7 reads to agree: once, or each time. */
static bool Bounces;
static bool board_bounce(bool port, uint32_t at)
{
    if (at == 0x00074C && (Visits[port]++ == 3 || Bounces))
        side(port)[IO_SYSTEM + 1] ^= 1;
    return false;
}

/* The inputs, coins and credits, read once a frame in vblank. */
static bool test_inputs(void)
{
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        setup();
        Bounces = i;
        Board = board_bounce;
        ok &= run("read_system_inputs, a bounce", 0x000738, read_system_inputs, 0, false);
    }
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
    /* the credits at, below and near 99, with coins short of a ratio or not; and with free play
       latched and coin A off it since: 99 more a tick for no coins */
    static const uint16_t Credits[] = {0x00, 0x45, 0x98, 0x99};
    for (int c = 0; c < 8; c++)
        for (unsigned pending = 0; pending < 4; pending++) {
            setup();
            wr16(0x0F0D62, Credits[c % 4]);
            wr16(0x0F0D68, (uint16_t)(pending & 1));
            wr16(0x0F0D6C, (uint16_t)pending);
            wr16(0x0F0D70, (uint16_t)(3 - pending));
            wr32(0x0F0D72, c < 4 ? 0x00020001 : 0x00000099); /* coin A: 2 coins 1 credit */
            wr32(0x0F0D76, 0x00010004);                      /* coin B: 1 coin 4 credits */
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

/* A bit of the fifth word of a RAM goes bad as the power-on test comes to it. */
static uint32_t BadAt, BadWord;
static int Words[2];
static bool board_bad_ram(bool port, uint32_t at)
{
    if (at == BadAt && ++Words[port] == 5)
        side(port)[BadWord + 1] ^= 0x80;
    return board_hang(port, at);
}

/* In each of the four RAMs, as it's found clear and as it's read back. */
static bool test_bad_ram(void)
{
    static const uint32_t Bad[4][2] = {{0x021628, PALETTE_RAM},
                                       {0x02168C, SCROLL1_RAM},
                                       {0x0216D2, OBJ_RAM},
                                       {0x021738, WORK_RAM}};
    bool ok = true;
    for (int i = 0; i < 8; i++) {
        setup();
        Board = board_bad_ram;
        BadAt = Bad[i / 2][0] + (i & 1 ? 0x16 : 0), BadWord = Bad[i / 2][1] + 8;
        Words[0] = Words[1] = 0;
        ok &= run("power_on_test, bad RAM", 0x0215E2, power_on_test, ALL_REGS, false);
        ok &= Words[0] == 5 && Words[1] == 5;
    }
    return ok;
}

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

static void port_draw_map16(void) { draw_map16(0x04A9BA, In[1], (uint16_t)In[2]); }
static void port_draw_map16_2(void) { draw_map16_2(0x01AEE6, In[1], (uint16_t)In[2]); }
static void port_draw_map8(void) { draw_map8(WORK_RAM + 0x307E, In[1], (uint16_t)In[2]); }
static void port_save_map8(void) { save_map8(In[1], WORK_RAM + 0x307E); }
static void port_draw_map32(void) { draw_map32(0x0491BA, SCROLL3_RAM, (uint16_t)In[2]); }
static void port_match_input_code(void) { match_input_code(In[8]); }

/* The original's arguments: longs where orig_call's return address leaves A7,
   the top of the stack. Both copies of memory get them. */
static void args(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t sp = rd32(0) - 12;
    wr32(0, sp);
    wr32(sp, a);
    wr32(sp + 4, b);
    wr32(sp + 8, c);
}

/* What attract draws with: the maps, the players and the palette cycle. */
static bool test_attract_leaves(void)
{
    bool ok = true;
    static const uint32_t Dst[] = {SCROLL1_RAM, SCROLL1_RAM + 0x3FF0}; /* wraps at 16 KB */
    static const uint16_t Base[] = {0, 0xC00};
    for (int d = 0; d < 2; d++)
        for (int b = 0; b < 2; b++) {
            setup();
            In[1] = Dst[d], In[2] = Base[b];
            args(0x04A9BA, In[1], In[2]);
            ok &= run("draw_map16", 0x016B80, port_draw_map16, 0, false);
            setup();
            In[1] = Dst[d], In[2] = Base[b];
            args(WORK_RAM + 0x307E, In[1], In[2]);
            for (uint32_t i = 0; i < 0x100; i += 6) /* some of them empty */
                wr16(WORK_RAM + 0x307E + i, 0x3000);
            ok &= run("draw_map8", 0x016CFC, port_draw_map8, 0, false);
            setup();
            In[2] = Base[b];
            args(0x0491BA, SCROLL3_RAM, In[2]);
            ok &= run("draw_map32", 0x016C98, port_draw_map32, 0, false);
        }
    static const uint32_t Dst2[] = {SCROLL2_RAM, SCROLL1_RAM + 0x7FF0}; /* and at 32 KB */
    for (int d = 0; d < 2; d++) {
        setup();
        In[1] = Dst2[d], In[2] = 0xC00;
        args(0x01AEE6, In[1], In[2]);
        ok &= run("draw_map16_2", 0x016BE0, port_draw_map16_2, 0, false);
    }
    static const uint32_t Src[] = {SCROLL1_RAM, SCROLL1_RAM + 0x3C10, SCROLL1_RAM + 0x3C18};
    for (int i = 0; i < 3; i++) {
        setup();
        In[1] = Src[i];
        for (uint32_t a = Src[i]; a < Src[i] + 0x200; a += 6)
            wr16(a, 0x3000);
        args(In[1], WORK_RAM + 0x307E, 0);
        ok &= run("save_map8", 0x016D5C, port_save_map8, 0, false);
    }
    setup();
    ok &= run("player1_clear", 0x00E49E, player1_clear, 0, false);
    setup();
    ok &= run("player2_clear", 0x00E5AA, player2_clear, 0, false);
    static const uint16_t Flag[] = {0, 1, 0xFFFF}, Wait[] = {0, 1, 8};
    for (int f = 0; f < 3; f++)
        for (int w = 0; w < 3; w++)
            for (uint16_t set = 0; set < 7; set++) {
                setup();
                wr16(0x0F0D7A, 1);
                wr16(0x0F3016, 0);
                wr16(0x0F519C, Flag[f]);
                wr16(0x0F519E, Wait[w]);
                wr16(0x0F51A0, set);
                ok &= run("palette_cycle_step", 0x0173A2, palette_cycle_step, 0, false);
            }
    return ok;
}

/* The sound CPU echoes at the poll EchoAt, or never. Where the first poll
   finds it, the test has it in place. */
static int EchoAt;
static bool board_echo(bool port, uint32_t at)
{
    if (at == 0x003B78 || at == 0x003BDA || at == 0x003C2C || at == 0x003C7E)
        if (++Visits[port] == EchoAt)
            memcpy(side(port) + 0x080008, side(port) + 0x084308, 2);
    return false;
}

static bool sound_case(uint16_t request, int playing, int expires, int echo, bool demo, bool game)
{
    static const uint16_t Code[4] = {0, 0x01, 0x18, 0xFF}; /* nothing, or a code */
    setup();
    mem[IO_DSW] = demo ? 0xBF : 0xFF;
    wr16(GAME_ACTIVE, game ? 0xFFFF : 0);
    wr16(SOUND_REQUEST, request);
    wr16(0x0F3020, playing & 1 ? request & 0xFFF : 0x12);
    for (uint32_t c = 0; c < 3; c++) {
        /* the last is the request itself */
        uint16_t group = (uint16_t)(0x200 + 0x100 * c);
        bool same = playing == 3 && (request & 0xFF00) == group;
        wr16(0x0F3024 + 4 * c, same ? request : group | Code[playing]);
        wr16(0x0F3026 + 4 * c, expires == (int)c ? 1 : 9);
    }
    wr16(0x080008, echo == 1 ? request & 0xFFF : 0xFFFF);
    EchoAt = echo;
    Board = board_echo;
    char name[80];
    snprintf(name, sizeof name, "sound_update, $%03X, playing %d, expires %d, echo %d", request,
             playing, expires, echo);
    return run(name, 0x0039EC, sound_update, 0, false);
}

/* sound_update for each group, at and beside each code it singles out, over
   nothing, lower, higher and the same code, with each channel's hold running
   out or none, and the echo at once, after three polls and never. */
static bool test_sound(void)
{
    bool ok = true;
    static const uint16_t Request[] = {0x000, 0x007, 0x00F, 0x011, 0x012, 0x200, 0x210,
                                       0x216, 0x21B, 0x21C, 0x21F, 0x225, 0x226, 0x300,
                                       0x310, 0x329, 0x400, 0x410, 0x41F, 0x600};
    static const int Echo[] = {1, 3, 0};
    for (int r = 0; r < 20; r++)
        for (int playing = 0; playing < 4; playing++)
            for (int expires = -1; expires < (Request[r] & 0xF00 ? 3 : 0); expires++)
                for (int e = 0; e < 3; e++)
                    ok &= sound_case(Request[r], playing, expires, Echo[e], true, false);
    /* demo sounds off: only the coin's, unless a game is on */
    static const uint16_t Off[] = {0x012, 0x210, 0x41F};
    for (int r = 0; r < 3; r++)
        for (int game = 0; game < 2; game++)
            ok &= sound_case(Off[r], 0, -1, 1, false, game);
    return ok;
}

/* The two screens that take start in D7, and return their end there. */
static bool Done;
static unsigned StoryScene; /* 0-14 */
static bool GoesOn;         /* after the ending: the episode was chosen with the code */
static void port_story_scene(void) { Done = story_step(StoryScene, In[7] != 0); }
static void port_hiscore_screen_step(void) { Done = hiscore_screen_step(In[7] != 0); }

static bool ends_alike(const char *name)
{
    if (((reg(M68K_REG_D7) & 0xFFFF) != 0) == Done)
        return true;
    fprintf(stderr, "diff: %s: original D7 $%08X, port %d\n", name, reg(M68K_REG_D7), Done);
    return false;
}

/* The version flags as main leaves them: attract.c has only that way. */
static void setup_attract(void)
{
    setup();
    wr16(0x0F0D7A, 1);
    wr32(0x0F3012, 0);
    wr16(0x0F3016, 0);
    wr16(EPISODE, 1);
    wr32(IO_P1, 0xFFFFFFFF);
}

static bool story_case(const char *name, uint32_t start)
{
    wr16(0x0F3044, GoesOn);
    /* 0 by its table, as attract has it */
    uint32_t entry = StoryScene ? rd32(0x0217F2 + 4 * StoryScene) : 0x0217DC;
    In[7] = start;
    /* D0, D1, D6, D7, A0-A2, and in the staff roll D2 and A3 */
    uint16_t clobbers = StoryScene == 14 ? 0xC7 | 15 << 8 : 0xC3 | 7 << 8;
    return run(name, entry, port_story_scene, clobbers, false) && ends_alike(name);
}

/* A page of the story, with nothing going on. */
static void setup_story(uint16_t page)
{
    setup_attract();
    static const uint32_t Zero[] = {0x0F638C, 0x0F638E, 0x0F6390, 0x0F6394};
    for (int i = 0; i < 4; i++)
        wr16(Zero[i], 0);
    wr16(0x0F6386, 0x20); /* ticks */
    wr16(0x0F6388, page);
    wr16(0x0F638A, 1); /* drawn */
}

static bool test_story(void)
{
    bool ok = true;
    static const uint16_t Pages[15] = {4, 3, 1, 3, 2, 4, 4, 1, 2, 6, 2, 4, 6, 4, 4};
    /* the hold's last two ticks, and those around the one that ends an ending, and the one that
       the staff roll starts at */
    static const uint16_t Hold[] = {1, 2, 0x13F, 0x140, 0x141, 0xBF, 0xC0, 0xC1};
    for (int k = 0; k < 17; k++) { /* 5 and 12, the endings, both ways */
        int s = k < 15 ? k : k == 15 ? 5 : 12;
        StoryScene = (unsigned)s;
        GoesOn = k >= 15;
        setup_attract();
        ok &= story_case("story_step, start", 0xFFFF);
        for (uint16_t page = 0; page < Pages[s]; page++) {
            setup_story(page);
            wr16(0x0F638A, 0);
            ok &= story_case("story_step, new page", 0);
            for (int i = 0; i < 8; i++) {
                setup_story(page);
                wr16(0x0F6390, Hold[i]);
                ok &= story_case("story_step, hold", 0);
            }
            /* every character, up to the 0 that sets the hold */
            for (uint16_t ticks = 7;; ticks += 8) {
                setup_story(page);
                wr16(0x0F6386, ticks);
                ok &= story_case("story_step, typing", 0);
                if (rd16(0x0F6390) || !ok)
                    break;
            }
        }
    }
    GoesOn = false;
    /* the staff roll: on already or not, by its ticks and by how far up the names are */
    static const uint16_t Ticks[] = {0, 1, 0x1FE, 0x1FF, 0x200, 0x3FE, 0x3FF, 0x400, 0x401};
    static const uint16_t Up[] = {0, 0x23E, 0x23F, 0x240};
    StoryScene = 14;
    for (uint32_t k = 0; k < 2 * 9 * 4; k++) {
        setup_story(3);
        wr16(0x0F6390, 0xC0);
        wr16(0x0F639E, k & 1);
        wr16(0x0F63A0, Ticks[k / 2 % 9]);
        wr16(0x0F002C, Up[k / 18]);
        ok &= story_case("story_step, staff roll", 0);
    }
    StoryScene = 0;
    /* button 1, for each player, up to the tick that skips the page */
    for (uint16_t down = 0; down < 4; down++)
        for (int p = 0; p < 2; p++)
            for (uint16_t wait = 0; wait < 2; wait++) {
                setup_story(down);
                wr16(IO_P1 + 2u * p, 0xFFEF);
                wr16(0x0F638E, down);
                wr16(0x0F6394, wait);
                ok &= story_case("story_step, button", 0);
            }
    /* the animation, which only later scenes start: each step of it, in each
       of their two rates */
    for (uint16_t ticks = 0; ticks < 16; ticks++)
        for (int k = 0; k < 6; k++) {
            setup_story(1);
            wr16(0x0F6386, ticks);
            wr16(0x0F638C, 1);
            wr32(0x0F639A, k & 1 ? 0x00060001 : 0x000C0000);
            wr16(0x0F638A, k / 2 == 1);
            wr16(0x0F6390, k / 2 == 2 ? 5 : 0);
            ok &= story_case("story_step, animation", 0);
        }
    return ok;
}

/* Player 1 at the bookkeeping's screen, which reads the inputs over and over: what's held at
   each of its readings, and then button 1, let go in between, till it's gone. Some of them
   have the inputs bounce. */
static uint8_t Held[64];
static bool Bouncing;
static bool board_bookkeeping(bool port, uint32_t at)
{
    static int look[2];
    if (at == 0x001B82) {
        unsigned n = (unsigned)Visits[port]++;
        side(port)[IO_P1 + 1] = (uint8_t)~(n < sizeof Held ? Held[n] : n & 1 ? 0x10 : 0);
        look[port] = 0;
    }
    if (at == 0x001B92 && Bouncing && look[port]++ % (3 + Visits[port] % 7) == 1)
        side(port)[IO_P1 + 1] ^= 0x20;
    return false;
}

/* A code's inputs, right and wrong, for each player, at each step; the tenth
   on the title brings up the bookkeeping. */
static bool test_title_code(void)
{
    bool ok = true;
    memset(Held, 0, sizeof Held);
    Bouncing = false;
    for (uint16_t step = 0; step < 10; step++)
        for (int k = 0; k < 9; k++) {
            for (int title = 0; title < 2; title++) {
                setup_attract();
                uint32_t code = 0x002B6A;
                uint16_t right = rd16(code + 2u * step);
                uint16_t in[3] = {0, right, 0x80};
                wr16(0x0F3018, step);
                wr16(0x0F0002, in[k % 3]);
                wr16(0x0F0008, in[k / 3]);
                wr16(0x0F22CC, 0);
                Board = board_bookkeeping;
                In[8] = code;
                ok &= title ? run("title_code", 0x002990, title_code, 1 | 1 << 8, false)
                            : run("match_input_code", 0x002B00, port_match_input_code, 0, false);
            }
        }
    return ok;
}

static bool hiscore_case(const char *name, uint32_t start)
{
    In[7] = start;
    return run(name, 0x01EE04, port_hiscore_screen_step, 1 << 7, false) && ends_alike(name);
}

/* The title's first tick, with each episode's number. */
static bool test_title(void)
{
    bool ok = true;
    for (uint16_t episode = 1; episode < 3; episode++) {
        setup_attract();
        wr16(EPISODE, episode);
        wr16(0x0F2FE8, 0);
        wr16(0x0F3018, 0);
        wr32(0x0F0002, 0);
        wr16(0x0F0008, 0);
        ok &= run("attract_title", 0x002630, attract_title, 1 | 1 << 8, false);
    }
    return ok;
}

/* The high-score screen in both episodes: its start, with scores of every
   length; the scroll, at its end and before; the hold, likewise; and each of
   an actor's records, starting and running, with its animation due or not. */
static bool test_hiscores(void)
{
    bool ok = true;
    for (uint16_t episode = 1; episode < 3; episode++) {
        setup_attract();
        wr16(EPISODE, episode);
        for (uint32_t i = 0; i < 25; i++) {
            uint32_t rec = HISCORE_TABLE + 22 * i;
            wr32(rec, i % 9 < 8 ? 0x90807060u >> 4 * (i % 9) : 0);
            wr16(rec + 20, (uint16_t)(i & 1 ? i : i << 4));
        }
        ok &= hiscore_case("hiscore_screen_step, start", 0xFFFF);
        static const uint16_t State[][3] = {/* state, scroll 3's y, hold */
                                            {0, 0x300, 0},    {0, 0x101, 0}, {0, 0x100, 0},
                                            {1, 0x100, 9},    {2, 0x100, 5}, {2, 0x100, 0x22A},
                                            {2, 0x100, 0x22B}};
        for (int s = 0; s < 7; s++)
            for (uint16_t rec = 0; rec < 5; rec++)
                for (uint16_t k = 0; k < 4; k++) {
                    setup_attract();
                    wr16(EPISODE, episode);
                    wr16(0x0F60AE, State[s][0]);
                    wr16(0x0F002C, State[s][1]);
                    wr16(0x0F60AC, State[s][2]);
                    for (uint32_t a = 0x0F60B0; a < 0x0F60CC; a += 14) {
                        wr16(a, k ? 5 : 0);                     /* ticks left */
                        wr16(a + 4, rec);                       /* next record */
                        wr16(a + 6, k);                         /* ticks on this tile */
                        wr16(a + 8, 2);                         /* of these */
                        wr16(a + 12, k == 3 ? 0 : rec % 3 + 1); /* animation */
                    }
                    ok &= hiscore_case("hiscore_screen_step", 0);
                }
    }
    return ok;
}

static uint32_t Result;
static void port_random(void) { Result = game_random((uint16_t)In[7]); }
static void port_draw_text(void)
{
    Result = draw_text(In[8], (uint16_t)In[0], (uint16_t)In[1], (uint16_t)In[2]);
}
static void port_draw_number(void)
{
    draw_number(In[8], (uint16_t)In[0], (uint16_t)In[1], (uint16_t)In[2], In[3]);
}
static void port_draw_credits(void) { draw_credits((uint16_t)In[5]); }
static void port_warp_find(void) { Result = warp_find(In[7]); }
static void port_round_scroll_in(void) { Result = round_scroll_in(In[7] != 0); }

/* What the original returns in D7, the bits of mask, is the port's Result. */
static bool result_alike(const char *name, uint32_t mask)
{
    if ((reg(M68K_REG_D7) & mask) == Result)
        return true;
    fprintf(stderr, "diff: %s: original D7 $%08X, port $%08X\n", name, reg(M68K_REG_D7), Result);
    return false;
}

/* A round and what every one of these tests needs as main leaves it. */
static void setup_round(uint16_t episode, uint16_t round)
{
    setup_attract();
    wr16(0x0F0D5E, 0);
    wr16(EPISODE, episode);
    wr16(ROUND, round);
}

/* Text and numbers, the credits, the high score and the round's number. */
static bool test_texts(void)
{
    bool ok = true;
    static const uint16_t Below[] = {0, 1, 2, 3, 100, 0x7FFF, 0x8000};
    for (int i = 0; i < 7; i++) {
        setup();
        In[7] = Below[i];
        ok &= run("random", 0x0039C8, port_random, 1 << 7, false) && result_alike("random", 0xFFFF);
    }
    static const uint32_t Text[] = {0x002E9A, 0x002E9C, 0x002EA7}; /* the last is its 0 */
    for (int i = 0; i < 3; i++) {
        setup_round(1, 1);
        In[0] = 10, In[1] = 16 + (uint32_t)i, In[2] = 5 * (uint32_t)i, In[8] = Text[i];
        ok &= run("draw_text", 0x000E78, port_draw_text, 1 << 7, false) &&
              result_alike("draw_text", 0xFFFFFFFF);
    }
    /* none, one and every digit, and those above 9 */
    static const uint32_t Number[] = {0,          1,          0x10,       0x900,      0x8000,
                                      0x10000,    0x700000,   0x02000000, 0x90000000, 0x12345678,
                                      0x00100000, 0xFEDCBA98, 0x000A0000, 0x01000001};
    for (int i = 0; i < 14; i++)
        for (uint32_t digits = 2; digits <= 8; digits += 6) {
            setup_round(1, 1);
            wr32(0x0F3000, digits == 2 ? Number[i] << 16 : Number[i]);
            In[0] = 12, In[1] = 3, In[2] = 2, In[3] = digits, In[8] = 0x0F3000;
            ok &= run("draw_number", 0x000EEC, port_draw_number, 0, false);
        }
    for (uint16_t k = 0; k < 4; k++) {
        setup_round(1, 1);
        wr16(IO_DSW, k & 1 ? 0xB8FF : 0xBFFF);
        wr16(CREDITS, 0x12);
        In[5] = k & 2 ? 8 : 0x17;
        ok &= run("draw_credits", 0x0078F2, port_draw_credits, 1 << 7, false);
    }
    setup_round(1, 1);
    wr16(ROUND_BCD, 0x29);
    ok &= run("draw_scene", 0x007ADE, draw_scene, 1 << 7, false);
    setup();
    ok &= run("high_score_load", 0x007A7E, high_score_load, 0, false);
    setup();
    ok &= run("high_name_load", 0x007A8A, high_name_load, 0, false);
    static const uint32_t Score[] = {0x4999, 0x5000, 0x5001};
    for (int p1 = 0; p1 < 3; p1++)
        for (int p2 = 0; p2 < 3; p2++)
            for (int on = 0; on < 2; on++) {
                setup_round(1, 1);
                wr16(GAME_ACTIVE, on ? 0xFFFF : 0);
                wr32(0x0F3030, 0x5000);
                wr32(0x0F4224, Score[p1]);
                wr32(0x0F4228, Score[p2]);
                ok &= run("draw_high_score", 0x0079E4, draw_high_score, 0, false);
            }
    return ok;
}

/* The players, with and without lives and for each SW2 1-2, and the best
   scores, up to the name entry. */
static bool test_player_init(void)
{
    bool ok = true;
    for (int k = 0; k < 8; k++)
        for (int p = 0; p < 2; p++) {
            setup_round(1, 1);
            wr16(IO_DSW, (uint16_t)(0xBFF3 | (k & 3) << 2));
            wr16(0x0F413A, k & 4 ? 2 : 0);
            wr16(0x0F41BA, k & 4 ? 2 : 0);
            wr16(0x0F6328, 0);
            ok &= run("player_init", p ? 0x00E4F8 : 0x00E3EC, p ? player2_init : player1_init, 0,
                      false);
        }
    static const uint32_t Best[] = {0x4999, 0x5000, 0x5001};
    for (int b = 0; b < 9; b++)
        for (uint16_t due = 0; due < 2; due++) {
            setup();
            wr32(0x0F4224, 0x5000);
            wr32(0x0F4228, 0x5000);
            wr32(0x0F632E, Best[b % 3]);
            wr32(0x0F6332, Best[b / 3]);
            wr16(0x0F6324, due);
            wr16(0x0F6328, 0);
            ok &= run("hiscore_check", 0x01F830, hiscore_check, 1 << 7, false);
        }
    return ok;
}

/* The map of every round in both episodes, started from each kind of place the
   last one can be in, those where a layer wraps among them; then a tick of the
   scroll, at its end and before, in each direction. */
static bool test_scroll_in(void)
{
    bool ok = true;
    static const uint32_t From[][3] = {/* MAP1, MAP2, MAP1_DRAW */
                                       {0x090000, 0x094000, 0x090000},
                                       {0x091010, 0x095000, 0x090A00},
                                       {0x093E10, 0x097C00, 0x093F00}};
    static const uint16_t Clobbered = 0xFF | 0x1F << 8;
    for (uint16_t episode = 1; episode < 3; episode++)
        for (uint16_t round = 1; round < 32; round++) {
            for (int k = 0; k < 6; k++) {
                setup_round(episode, round);
                wr32(0x0F2FEE, From[k % 3][0]);
                wr32(0x0F2FFE, From[k % 3][1]);
                wr32(0x0F63C4, From[k % 3][2]);
                wr16(0x0F63A2, 0); /* not on: a start whatever D7 is */
                In[7] = k < 3 ? 0xFFFF : 0;
                char name[64];
                snprintf(name, sizeof name, "round_scroll_in, episode %d, round %d, from %d",
                         episode, round, k);
                ok &= run(name, 0x029D2C, port_round_scroll_in, Clobbered, false) &&
                      result_alike(name, 0xFFFF);
            }
            static const uint16_t Step[][5] = {/* x, y, then SCROLLED1_X, 2_X and 2_Y */
                                               {1, 0, 0xFF, 0xFF, 0x100},
                                               {1, 0, 0x7F, 0xFE, 0x100},
                                               {1, 0, 5, 10, 0x100},
                                               {0xFFFF, 0, 0xFF01, 0xFF02, 0x100},
                                               {0xFFFF, 0, 0xFF01, 0xFF01, 0x100},
                                               {0, 0xFFFF, 0, 0, 2},
                                               {0, 0xFFFF, 0, 0, 4},
                                               {0, 1, 0, 0, 0xFFFE},
                                               {0, 0, 0x100, 0, 0}};
            for (int k = 0; k < 9; k++) {
                setup_round(episode, round);
                wr16(0x0F63A2, 1);
                wr16(0x0F63A8, Step[k][0]);
                wr16(0x0F63AA, Step[k][1]);
                wr16(0x0F63AC, Step[k][2]);
                wr16(0x0F63B4, Step[k][3]);
                wr16(0x0F63B6, Step[k][4]);
                In[7] = 0;
                ok &= run("round_scroll_in, tick", 0x029D2C, port_round_scroll_in, Clobbered,
                          false) &&
                      result_alike("round_scroll_in, tick", 0xFFFF);
            }
        }
    return ok;
}

/* What a round starts with, in every round: the enemies, the ladders as they
   grow, the warp doors, and each place a door is or isn't. */
static bool test_round_init(void)
{
    bool ok = true;
    setup();
    ok &= run("objects_init", 0x04E228, objects_init, 0, false);
    for (uint16_t episode = 1; episode < 3; episode++)
        for (uint16_t round = 0; round < 32; round++) {
            uint16_t r = round ? round : 0xFFFF;
            for (uint16_t players = 1; round && players < 4; players++) {
                setup_round(episode, r);
                wr16(PLAYERS_ON, players);
                ok &= run("enemies_init", 0x012DB0, enemies_init, 1 << 7, false);
            }
            static const uint16_t Ladder[][3] = {/* state, frame, clock */
                                                 {0, 0, 0}, {1, 0, 0}, {1, 3, 0},
                                                 {1, 3, 1}, {1, 7, 1}, {0xFFFF, 0, 0}};
            for (int k = 0; k < 6; k++) {
                setup_round(episode, r);
                wr16(0x0F4106, Ladder[k][0]);
                wr16(0x0F4108, 6);
                wr16(0x0F410A, Ladder[k][1]);
                wr16(0x0F410C, 0);
                wr16(0x0F410E, Ladder[k][2] ? 0x8000 : 0);
                In[1] = 0; /* the original takes its high word as 0, unset */
                ok &= run("ladders_step", 0x007E24, ladders_step, 0, false);
            }
            setup_round(episode, r);
            ok &= run("warps_init", 0x017524, warps_init, 0, false);
            /* a negative count, in most rounds, is no doors */
            uint32_t list = round ? rd32((episode == 1 ? 0x017628u : 0x0176F0u) + 4u * r) : 0;
            bool doors = list && !(rd16(list) & 0x8000);
            for (uint32_t door = 0; door < (doors ? 4u : 1u); door++)
                for (int dx = doors ? -9 : 9; dx < 10; dx++) {
                    setup_round(episode, r);
                    uint32_t pos = doors ? rd32(list + 2 + 4 * door) : 0x00800080;
                    In[7] = pos + ((uint32_t)dx << 16) + (dx == 9 && door == 1);
                    ok &= run("warp_find", 0x0175A4, port_warp_find, 1 << 7, false) &&
                          result_alike("warp_find", 0xFFFFFFFF);
                }
        }
    return ok;
}

/* A mover's state, with its first pair of sprites, for test_movers. */
typedef struct {
    const char *name;
    uint32_t init, step, state, words;
    void (*init_fn)(void), (*step_fn)(void);
} mover;

/* The three kinds of mover in every round: none yet, one, and two; then the
   ones that are there over enough ticks to come round to their start. */
static bool test_movers(void)
{
    static const mover Mover[3] = {
        {"risers", 0x0177B8, 0x0177F4, 0x0F51A2, 36, risers_init, risers_step},
        {"drifters", 0x017A7A, 0x017AB6, 0x0F51EA, 50, drifters_init, drifters_step},
        {"bobbers", 0x017E26, 0x017E6A, 0x0F524E, 32, bobbers_init, bobbers_step}};
    bool ok = true;
    for (int m = 0; m < 3; m++) {
        setup();
        ok &= run(Mover[m].name, Mover[m].init, Mover[m].init_fn, 0, false);
        for (uint16_t episode = 1; episode < 3; episode++)
            for (uint16_t round = 0; round < 32; round++) {
                setup_round(episode, round ? round : 0xFFFF);
                memset(mem + Mover[m].state, 0, 2 * Mover[m].words);
                memset(mem + 0x0F81D0, 0, 64);
                ok &=
                    run(Mover[m].name, Mover[m].step, Mover[m].step_fn, m == 1 ? 0 : 1 << 7, false);
                bool any = rd16(Mover[m].state);
                /* on from the port's own memory: run has just found it the same */
                for (int t = 0; any && ok && t < 300; t++) {
                    /* risers: into the top of the screen, then out of it */
                    if (!m && (t == 40 || t == 80))
                        wr16(0x0F81DC, t == 40 ? 0x4F : 0xFFF2);
                    ok &= run(Mover[m].name, Mover[m].step, Mover[m].step_fn, 1 << 7, false);
                }
            }
    }
    return ok;
}

static void port_sprites_collide(void) { sprites_collide(0x0F8040, 0x0F8080); }

/* Two sprites at every distance along each axis around their boxes' edges, with
   one box or three each; then one of them or both that can't be touched. */
static bool test_sprites_collide(void)
{
    static const uint32_t Boxes[][2] = {
        {0x020802, 0x020820}, {0x02087A, 0x020898}, {0x020898, 0x020898}, {0x020898, 0x02090C}};
    bool ok = true;
    for (int b = 0; b < 4; b++)
        for (int k = 0; k < 2 * 97 + 3; k++) {
            int d = k % 97 - 48, off = k < 2 * 97 ? 0 : k - 2 * 97 + 1;
            setup();
            args(0x0F8080, 0x0F8040, 0);
            wr16(0x0F8040, off & 1 ? 0x0011 : 0x8011);
            wr16(0x0F8080, off & 2 ? 0x0061 : 0x8061);
            wr32(0x0F8044, Boxes[b][0]);
            wr32(0x0F8084, Boxes[b][1]);
            wr32(0x0F804A, 0x00800080);
            wr16(0x0F808A, (uint16_t)(0x80 + (k < 97 ? d : 0)));
            wr16(0x0F808C, (uint16_t)(0x80 + (k < 97 || off ? 0 : d)));
            ok &= run("sprites_collide", 0x01ECE6, port_sprites_collide, 0, false);
        }
    return ok;
}

/* A number below n, for a layout: the same ones on every run of the test. */
static uint32_t Dice;
static uint16_t dice(uint32_t n)
{
    Dice ^= Dice << 13, Dice ^= Dice >> 17, Dice ^= Dice << 5;
    return (uint16_t)(Dice % n);
}

/* n records of size bytes from a, each there or not, all close enough together
   to touch about as often as not. */
static void scatter(uint32_t a, uint32_t size, uint32_t n)
{
    for (; n--; a += size) {
        wr16(a, dice(8) ? (uint16_t)(0x8000 | dice(0x100)) : 0x11);
        wr16(a + 10, (uint16_t)(0x70 + dice(64)));
        wr16(a + 12, (uint16_t)(0x70 + dice(64)));
        wr16(a + 14, dice(3) ? 0x2D7 : 0);
    }
}

/* The palette fades, up, down and out, at each step of a pass, over and between
   every pair of colours; with the pass or the whole fade ending, or not. */
static bool test_fades(void)
{
    bool ok = true;
    for (uint16_t step = 0; step < 16; step++)
        for (int k = 0; k < 12; k++) {
            setup();
            wr16(0x0F4984, k & 1 ? 0xFFFF : 1);
            wr32(0x0F4986, WORK_RAM + 0x1000);
            wr32(0x0F498A, WORK_RAM + 0x1200);
            wr16(0x0F4990, k & 2 ? 1 : 2); /* passes left */
            wr16(0x0F4992, step);
            wr16(0x0F4994, k & 4 ? 3 : 0); /* where the next one starts */
            if (k & 8)                     /* there already */
                memcpy(mem + WORK_RAM + 0x1000, mem + PALETTE_RAM, 0x400);
            ok &= run("palette_fade_step", 0x017056, palette_fade_step, 0, false);
        }
    for (uint16_t step = 0; step < 4; step++)
        for (int k = 0; k < 4; k++) {
            setup();
            wr16(0x0F498E, 1);
            wr16(0x0F4990, k & 1 ? 1 : 2);
            wr16(0x0F4992, step);
            wr16(0x0F4994, k & 2 ? 1 : 0);
            for (uint32_t i = 0; i < 0x800; i += 16) /* some of them at 0 */
                wr16(PALETTE_RAM + i, rd16(PALETTE_RAM + i) & 0x0F0F);
            ok &= run("palette_fade_out_step", 0x017200, palette_fade_out_step, 0, false);
        }
    /* a blink from its start to its end; the original doesn't keep A2 */
    setup();
    wr16(0x0F4996, 1);
    wr32(0x0F4998, 0);
    wr16(0x0F519A, 0);
    for (int tick = 0; tick < 5; tick++)
        ok &= run("palette_blink_step", 0x0172B6, palette_blink_step, 1 << 10, false);
    if (rd16(0x0F4996))
        fprintf(stderr, "diff: palette_blink_step: still on\n"), ok = false;
    return ok;
}

static void port_bookkeeping_call(void) { bookkeeping_call(In[0]); }

/* The services the game calls. The one that takes a game in, 4, has the last one's
   figures near enough to the best, the worst and the list's for ties. */
static bool test_bookkeeping(void)
{
    bool ok = true;
    static const uint8_t Service[] = {1, 3, 7, 11, 12, 13, 14, 15, 16};
    for (int i = 0; i < 9; i++) {
        setup();
        In[0] = Service[i];
        ok &= run("bookkeeping_call", 0x00130A, port_bookkeeping_call, 0, false);
    }
    static const uint32_t Score[] = {0, 0x1000, 0x5000, 0x20000, 0x150000, 0x99999999};
    for (uint32_t seed = 0; seed < 1500; seed++) {
        setup();
        Dice = 0x9E3779B9u * (seed + 1);
        /* score, minutes and round of the game just over, then of the best and the worst */
        static const uint32_t At[3] = {0x0F22C2, 0x0F22DA, 0x0F22E4};
        for (int i = 0; i < 3; i++) {
            uint32_t minutes = dice(3);
            wr32(At[i], Score[dice(6)]);
            wr32(At[i] + 4, i ? minutes : minutes * 3371 + dice(3371));
            wr16(At[i] + 8, dice(20));
        }
        if (!dice(4)) /* longer than any interval of the table */
            wr32(0x0F22C6, 3371u * (30 + dice(100)));
        if (!dice(4)) /* no worst yet */
            memset(mem + 0x0F22E4, 0, 10);
        if (!dice(8))
            wr32(0x0F22E4, 0);
        wr32(0x0F22EE, dice(4));
        uint32_t used = dice(8); /* of the list, best first */
        wr16(0x0F2F7E, dice(8) ? (uint16_t)used : 400);
        for (uint32_t i = 0; i < 400; i++) {
            wr32(0x0F22FE + 8 * i, !dice(16) && i < used ? rd32(0x0F22C2) : 0);
            wr32(0x0F2302 + 8 * i, i < used ? (uint32_t)dice(3) << 16 | dice(20) : 0);
        }
        if (!dice(8)) /* full of better ones */
            memset(mem + 0x0F22FE, 0xFF, 3200);
        In[0] = 4;
        ok &= run("bookkeeping_call, a game over", 0x00130A, port_bookkeeping_call, 0, false);
    }
    return ok;
}

/* Ten inputs on the title bring it up: a page of totals, and pages of the list. */
static bool test_bookkeeping_screen(void)
{
    static const uint16_t Count[] = {0, 1, 24, 25, 26, 50, 60, 400};
    static const uint8_t Input[] = {0,    0,    4,    4,    8,    8,    0x20, 0x20,
                                    0x10, 0x0C, 0x24, 0x43, 0x18, 0x28, 0x30};
    bool ok = true;
    for (uint32_t seed = 0; seed < 200 && ok; seed++) {
        setup();
        Dice = 0x9E3779B9u * (seed + 1);
        wr16(0x0F22CC, 0); /* always, since boot */
        wr16(0x0F2F7E, Count[seed % 8]);
        if (dice(2)) /* small figures, with blanks before them */
            for (uint32_t a = 0x0F22DA; a < 0x0F2F7E; a += 2)
                wr16(a, dice(3) ? 0 : dice(0x100));
        for (uint32_t i = 0; i < sizeof Held; i++)
            Held[i] = i & 1 || !dice(4) ? Input[dice(sizeof Input)] : 0;
        Held[0] = dice(2) ? 0x10 : 0; /* held on from the title */
        Held[1] = 0, Held[2] = 0x20;
        Bouncing = !dice(3);
        Board = board_bookkeeping;
        In[0] = 8;
        ok &= run("bookkeeping_call, the screen", 0x00130A, port_bookkeeping_call, 0, false);
    }
    return ok;
}

/* A round under way with everything that can touch anything, anywhere. */
static void setup_touching(uint32_t seed)
{
    static const uint16_t Doing[] = {7, 8, 8, 9}, Way[] = {2, 3, 3, 4};
    static const uint32_t Score[] = {0,          0x9900,     0x9780,     0x999850,
                                     0x00809800, 0x00819900, 0x12345680, 0x99999900};
    setup_round(1, 1);
    Dice = 0x9E3779B9u * (seed + 1);
    scatter(0x0F4124, 0x80, 2);     /* the players */
    scatter(0x0F426A, 0xA0, 10);    /* the enemies */
    scatter(0x0F51A2, 0x24, 2);     /* the risers */
    memset(mem + 0x0F51EA, 0, 100); /* the drifters, which no round has */
    scatter(0x0F524E, 0x20, 2);     /* the bobbers */
    scatter(0x0F8040, 0x10, 8);     /* the players' rods */
    scatter(0x0F8210, 0x10, 25);    /* the shots, and the enemies' parts */
    scatter(0x0F8480, 0x30, 8);     /* the ladders */
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = 0x0F4124 + 0x80 * p;
        wr16(a + 14, dice(8) ? 0x2D7 : 0);
        wr16(a + 0x18, dice(3) ? 0 : 5);
        wr16(a + 0x28, Doing[dice(4)]);
        wr16(a + 0x30, Way[dice(4)]);
        wr32(a + 0x54, dice(4) ? 0 : 0x80110000);
        wr32(a + 0x66, 0x0F8060 + 0x40 * p + 0x10 * dice(2));
        wr32(a + 0x6A, dice(3) ? 0x0F426A + 0xA0u * dice(5) : 0);
    }
    for (uint32_t e = 0; e < 10; e++) {
        uint32_t a = 0x0F426A + 0xA0 * e;
        wr32(a + 0x10, 0x0F83A0 + 0x10 * e);
        wr32(a + 0x14, dice(3) ? 0x041C00 : 0x0467FE);
        wr16(a + 0x1C, dice(4) ? 1 : 0);
        for (uint32_t held = 0x74; held < 0x7C; held += 4)
            if (!dice(3)) /* by one of the rods */
                wr16(a + held, (uint16_t)(rd16(0x0F4124 + 0x80u * dice(2)) + 0x10));
        wr32(a + 0x80, dice(4) ? 0 : 0x80610000);
    }
    wr16(0x0F48AC, (uint16_t)(1 + dice(5)));
    wr16(GAME_ACTIVE, dice(4) ? 0xFFFF : 0);
    wr32(0x0F4224, Score[dice(8)]);
    wr32(0x0F4228, Score[dice(8)]);
    wr16(0x0F4250, (uint16_t)(seed % 6));
    wr16(0x0F3050, 0);
}

/* The same in a special round, with its enemy on layer 2, and with its own objects' sprites
   and the others' as the last tick left them. */
static void setup_special_touching(uint32_t seed, uint16_t special)
{
    static const uint16_t Scroll[] = {0, 0x10, 0x30, 0x60, 0xFF0, 0xFD0, 0xFA0, 0xF70};
    static const uint16_t Tile[] = {0xCDC, 0xCDD, 0xCE1, 0xCE2};
    setup_touching(seed);
    wr16(0x0F3050, special);
    wr16(0x0F3052, dice(8) ? 0 : 1);
    wr16(0x0F4252, dice(4));
    for (uint32_t i = 0; i < 6; i++) /* the blows waiting, or -1 for a part that's gone */
        wr16(0x0F3056 + 2 * i, dice(3) ? dice(0x300) : 0xFFFF);
    wr16(0x0F0020, Scroll[dice(8)]);
    wr16(0x0F0024, Scroll[dice(8)]);
    wr16(0x0F5C52, dice(special == 2 ? 3 : 7));
    scatter(0x0F5AAE, 0x10, 20);
    scatter(0x0F596C, 0x10, 20);
    scatter(PLANE_SPRITES, 0x10, 2);
    for (uint32_t i = 0; i < 20; i++) {
        if (rd16(0x0F5ABC + 0x10 * i) && dice(2))
            wr16(0x0F5ABC + 0x10 * i, Tile[dice(4)]);
        wr16(0x0F5974 + 0x10 * i, dice(2) ? 0x10 : 0xF);
    }
    for (uint32_t p = 0; p < 2; p++) /* the players' own types: whose rod it is */
        wr16(0x0F4124 + 0x80 * p, dice(8) ? (uint16_t)(0x8011 + 0x20 * p) : dice(0x100));
}

/* A tick of what touches what, in many layouts; then in each special round. */
static bool test_collisions(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 1200; seed++) {
        setup_touching(seed);
        snprintf(name, sizeof name, "collisions_step, layout %d", (int)seed);
        ok &= run(name, 0x01129C, collisions_step, 1 << 7, false);
    }
    for (uint16_t special = 1; special <= 0x15; special++)
        for (uint32_t seed = 0; seed < 200; seed++) {
            setup_special_touching(seed, special);
            snprintf(name, sizeof name, "collisions_step, special round $%X, layout %d", special,
                     (int)seed);
            ok &= run(name, 0x01129C, collisions_step, 1 << 7, false);
        }
    return ok;
}

static void port_draw_text_wide(void)
{
    Result = draw_text_wide(In[8], (uint16_t)In[0], (uint16_t)In[1], (uint16_t)In[2]);
}
static void port_ground_find(void) { Result = ground_find(In[9], In[7] & 0xFFFF); }

/* Both layers of a map with nothing in most places, and else one of what
   ground_find tells apart. */
static void setup_ground(void)
{
    static const uint16_t Tile[] = {0x001, 0x049, 0x04A, 0x05B, 0x05C, 0x060, 0x061, 0x869,
                                    0x86A, 0x879, 0x87A, 0xA4F, 0xA50, 0xA57, 0xA58, 0x05D};
    static const uint32_t From[][2] = {
        {0x090000, 0x094000}, {0x091010, 0x095010}, {0x092400, 0x097C1E}, {0x090800, 0x0963E0}};
    static const uint16_t Colour[] = {0, 0x1000, 0x5000, 0xF000};
    for (uint32_t a = 0x090000; a < 0x098000; a += 2)
        wr16(a, (dice(2) ? 0 : Tile[dice(16)]) | Colour[dice(4)]);
    uint32_t from = dice(4);
    wr32(0x0F2FEE, From[from][0]);
    wr32(0x0F2FFE, From[from][1]);
}

/* What the players' own part is built from: the text, the ground at every kind of
   place, as the players and as the others ask for it, and the shots. */
static bool test_player_leaves(void)
{
    bool ok = true;
    static const uint32_t Text[] = {0x00EB5A, 0x00EB66}; /* the last is its 0 */
    for (int i = 0; i < 2; i++) {
        setup_round(1, 1);
        In[0] = 28, In[1] = 11, In[2] = 5 * (uint32_t)i, In[8] = Text[i];
        ok &= run("draw_text_wide", 0x000EB2, port_draw_text_wide, 1 << 7, false) &&
              result_alike("draw_text_wide", 0xFFFFFFFF);
    }
    setup_round(1, 1);
    ok &= run("shots_clear", 0x01688C, shots_clear, 0, false);
    static const uint16_t Special[] = {0, 0, 0, 1, 0x14};
    for (uint32_t seed = 0; seed < 2000; seed++) {
        setup_round((uint16_t)(1 + seed % 2), 1);
        Dice = 0x9E3779B9u * (seed + 1);
        setup_ground();
        wr16(0x0F3050, Special[dice(5)]);
        In[7] = seed & 4 ? 0xFFFF : 0;
        In[9] = 0x0F8440;
        /* off the screen too, where the first look to the side isn't kept on it */
        wr16(0x0F844A, dice(8) ? dice(0x100) : dice(2) ? 0x180 : 0xFFF0);
        wr16(0x0F844C, dice(0x100));
        char name[32];
        snprintf(name, sizeof name, "ground_find, layout %d", (int)seed);
        ok &=
            run(name, 0x010DE6, port_ground_find, 1 << 7, false) && result_alike(name, 0xFFFFFFFF);
    }
    return ok;
}

/* A frame of a player's animation, or the word that ends it. */
static uint16_t some_frame(uint32_t p, uint16_t doing)
{
    uint32_t frames = rd32((p ? 0x01052A : 0x01049A) + 8u * doing) + 8, n = 0;
    while (rd16(frames + 2 * n) && rd16(frames + 2 * n) < 0xFFFE)
        n++;
    return dice(n + 1);
}

/* A round under way with the two players anywhere, doing anything. */
static void setup_players(uint32_t seed)
{
    static const uint16_t Doing[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17};
    static const uint16_t Lives[] = {1, 1, 2, 3, 6, 7, 0xFFFF, 0};
    static const uint16_t Immune[] = {0, 0, 1, 2, 60, 61, 120, 121, 180, 181, 200};
    static const uint16_t Special[] = {0, 0, 0, 0, 0, 0, 1, 0x14};
    static const uint16_t Edge[] = {0xFFE8, 0xFFF0, 0xFFF1, 0xFF, 0x100, 0x110, 0x111};
    static const uint16_t Stick[] = {0, 1, 2, 4, 5, 6, 8, 9, 10}; /* and not two ways at once */
    Dice = 0x9E3779B9u * (seed + 1);
    uint16_t special = Special[dice(8)];
    bool doors = !special && !dice(4); /* round 15 of episode 1 has them */
    setup_round(doors ? 1 : 1 + dice(2), special ? (uint16_t)-special : doors ? 15 : 1);
    setup_ground();
    scatter(0x0F426A, 0xA0, 10); /* the enemies */
    scatter(0x0F8040, 0x10, 8);  /* the players' rods */
    for (uint32_t e = 0; e < 10; e++)
        wr32(0x0F426A + 0xA0 * e + 0x78, dice(2) ? 0 : dice(2) ? 0x80210000 : 0x80410000);
    wr16(0x0F3050, special);
    wr16(0x0F3052, dice(4) ? 0 : 1);
    wr16(0x0F48AA, dice(8) ? 5 : 0);
    wr16(0x0F48AC, dice(4) ? 1 + dice(5) : 0);
    wr16(0x0F48AE, dice(6) ? 0 : 5);
    wr16(0x0F6328, 0);
    wr16(CREDITS, dice(3) ? (uint16_t)(dice(3) ? 0x10 : 0x99) : 0);
    wr16(PLAYERS_ON, dice(4));
    wr16(SYSTEM_HELD, dice(4));
    wr16(0x0F4248, dice(0x20));
    wr16(0x0F306A, 0);
    if (!dice(16)) /* another version's lives */
        wr16(0x0F3012, 1);
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = 0x0F4124 + 0x80 * p, s = 0x0F8440 + 0x10 * p;
        uint16_t doing = Doing[dice(17)], type = (uint16_t)(0x8011 + 0x20 * p);
        uint32_t door = rd32(0x017628 + 4 * 15) + 2 + 4u * dice(4);
        for (uint32_t i = 0; i < 0x80; i += 2)
            wr16(a + i, 0);
        wr16(s, type);
        wr16(s + 8, (uint16_t)(2 + p + 0x40 * dice(2)));
        wr16(s + 10, doors ? rd16(door) : 8 + dice(0xF8));
        wr16(s + 12, doors ? rd16(door + 2) : 0x2C + dice(0xA8));
        wr16(s + 14, dice(16) ? 0x42 : 0);
        for (uint32_t i = 0; i < 16; i += 2)
            wr16(a + i, rd16(s + i));
        if (!dice(16)) /* just in: no sprite of the last tick's */
            wr16(a, 0);
        if (doing == 14)
            wr16(a + 10, Edge[dice(7)]);
        wr16(a + 0x14, dice(8) ? 1 : 0);
        wr16(a + 0x16, Lives[dice(8)]);
        wr16(a + 0x18, Immune[dice(11)]);
        wr16(a + 0x1A, 0x42);
        wr32(a + 0x1E, dice(0x10000));
        wr32(a + 0x22, dice(0x10000));
        wr16(a + 0x26, dice(2) ? 0 : dice(0x40));
        wr16(a + 0x28, doing);
        wr16(a + 0x2A, dice(4) ? doing : 0);
        wr32(a + 0x2C, dice(0x10000));
        wr16(a + 0x30, some_frame(p, doing));
        wr16(a + 0x32, dice(2) ? 0 : dice(2) ? 1 : 0xFFFF);
        wr16(a + 0x34, dice(3));
        wr16(a + 0x36, dice(0x200));
        wr16(a + 0x40, doing);
        wr32(a + 0x44, dice(4) ? (uint32_t)dice(8) << 13 | (dice(3) ? 0x80000000 : 0) : 0);
        wr16(a + 0x48, dice(16) ? 0 : 0x8061);
        wr16(a + 0x60, dice(16) ? 0 : 1);
        for (uint32_t on = 0x54; on < 0x60; on += 4)
            wr16(a + on, dice(16) ? 0 : 0x8011);
        wr32(a + 0x66, 0x0F8040 + 0x40 * p);
        wr32(a + 0x6A, dice(3) ? 0 : 0x0F426A + 0xA0u * dice(5));
        wr16(a + 0x6E, dice(3)); /* a ladder on its way: up to its last frame */
        if (rd16(a + 0x6E)) {
            wr16(a + 0x70, dice(8));
            wr32(a + 0x72, dice(2) ? 0x8000 : 0);
        }
        wr16(a + 0x76, dice(2) ? 0 : dice(2) ? 0x8000 : 0x8078);
        wr16(a + 0x78, dice(3) ? 0 : 1);
        wr16(p ? 0x0F0006 : 0x0F0000,
             (uint16_t)((dice(8) ? Stick[dice(9)] : dice(16)) | (dice(2) ? 0 : 0x10 * dice(4))));
        for (uint32_t i = 0; i < 5; i++)
            wr16(0x0F4234 + 10 * p + 2 * i, dice(8) ? 0 : 1);

        wr16(0x0F4230 + 2 * p, dice(2) ? 0 : dice(0x20));
        if (!doors && !dice(4)) { /* the rod put out at the first enemy */
            int reach = rd16(s + 8) & 0x40 ? 0x24 : -0x24;
            wr16(s + 10, (uint16_t)(rd16(0x0F4274) - reach + dice(16) - 8));
            wr16(s + 12, (uint16_t)(rd16(0x0F4276) + dice(16) - 8));
            wr32(a + 10, rd32(s + 10));
            wr16(a + 0x28, 12);
            wr16(a + 0x32, 0);
            wr16(a + 0x26, 0);
            wr16(p ? 0x0F0006 : 0x0F0000, 0x10);
        }
        ground_find(s, true); /* the flower here, if there's one, is known */
        if (dice(2))
            wr32(0x0F6064 + 4u * dice(16), rd32(0x0F424C));
    }
}

/* A tick of the players in many layouts, and then a few more. */
static bool test_players(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 3000 && ok; seed++) {
        setup_players(seed);
        for (int t = 0; t < 2 && ok; t++) {
            snprintf(name, sizeof name, "players_step, layout %d, tick %d", (int)seed, t);
            /* on from the port's own memory: run has just found it the same */
            ok &= run(name, 0x00E60C, players_step, 1 << 7, false);
        }
    }
    return ok;
}

/* What an object can be doing, and what its state is below in each: the angle or
   which of its lot it is, the frame, the ticks, and who's to have it. */
static const struct {
    uint32_t handler;
    uint16_t n, frame, count;
    bool waits;
} Object[] = {
    {0x04BDC4, 1, 45, 46, true}, /* a letter */
    {0x04BFB4, 1, 1, 1, true},     {0x04C0A4, 1, 4, 1, false},    {0x04C1B4, 1, 3, 1, false},
    {0x04C2D8, 1, 1, 1, true},     {0x04C3EC, 1, 4, 1, false},    {0x04C4DC, 1, 3, 1, false},
    {0x04C5A4, 1, 1, 1, true},     {0x04C608, 0x90, 4, 1, false}, {0x04CA54, 1, 3, 1, false},
    {0x04CB16, 1, 1, 1, true},     {0x04CC18, 7, 4, 1, false},    {0x04CD7C, 1, 3, 1, false},
    {0x04CE3E, 1, 1, 1, true},     {0x04D064, 8, 7, 2, false},    {0x04D21A, 1, 1, 1, true},
    {0x04D340, 1, 4, 0xD0, false}, {0x04D486, 1, 1, 1, true},     {0x04D65A, 8, 4, 1, false},
    {0x04D88C, 1, 1, 1, true},     {0x04D8F4, 1, 1, 1, false},    {0x04D93C, 1, 1, 1, true},
    {0x04D9A4, 1, 1, 1, false},    {0x04D9EC, 1, 1, 1, true},     {0x04DA54, 1, 1, 1, false},
    {0x04DA9C, 1, 1, 1, true},     {0x04DB04, 1, 1, 1, false},    {0x04DB4C, 1, 1, 1, true},
    {0x04DBB4, 1, 1, 1, false},
};
#define OBJECT_KINDS (sizeof Object / sizeof *Object)
#define LAST_OBJECT 0x0F58B2u

/* A coordinate, 16.16: most in the middle, where the enemies are, some at each edge. */
static uint32_t some_place(void)
{
    static const uint16_t Edge[] = {0xFFBE, 0xFFD0, 0,     0x0E,  0x10,  0x18,
                                    0xEE,   0xF0,   0x12F, 0x131, 0x1FF, 0x201};
    uint32_t at = dice(6) ? 0x60 + dice(0x60) : Edge[dice(12)];
    return at << 16 | dice(0x10000);
}

/* Something in BCD, with no more to add than it takes to carry. */
static uint32_t some_score(void)
{
    if (!dice(4))
        return 0x99999950; /* any points carry all the way up */
    uint32_t v = 0;
    for (int i = 0; i < 8; i++)
        v = v << 4 | (dice(2) ? 9 - dice(2) : dice(10));
    return v;
}

/* A round under way with up to 20 objects doing anything, one more to come, and
   the flowers in any state. */
static void setup_objects(uint32_t seed)
{
    static const uint16_t Who[] = {0x13, 0x14, 0x15, 0x23, 0x24, 0x25};
    static const uint16_t Clock1[] = {0, 1, 3, 4, 7, 8, 0x3F, 0x40, 0x5F, 0x60};
    setup_round((uint16_t)(1 + seed % 2), (uint16_t)(1 + seed / 2 % 31));
    Dice = 0x9E3779B9u * (seed + 1);
    setup_ground();
    memset(mem + 0x0F58D2, 0, 0x0F5946 - 0x0F58D2);
    scatter(0x0F8440, 0x10, 2);  /* the players */
    scatter(0x0F426A, 0xA0, 10); /* the enemies */
    scatter(0x0F8210, 0x10, 25); /* the shots, and the enemies' parts */
    for (uint32_t s = 0x0F596C; s;
         s = s == 0x0F596C ? 0x0F8090 : 0) { /* the last tick's, and this one's */
        scatter(s, 0x10, 20);
        for (uint32_t i = 0; i < 20; i++)
            wr32(s + 0x10 * i + 4, 0x020916 + 10u * dice(13));
    }
    if (dice(2)) /* no player in reach, so that they last */
        wr32(0x0F844A, 0x01800180), wr32(0x0F845A, 0x01800180);
    uint32_t full = dice(4); /* every slot is taken in one of four */
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = 0x0F5652 + 0x20 * i, k = dice(OBJECT_KINDS);
        for (uint32_t w = 0; w < 0x20; w += 2)
            wr16(a + w, 0);
        if (full && dice(2))
            continue;
        wr16(a, dice(8) ? (uint16_t)(1 + dice(20)) : 0xFFFF);
        wr32(a + 2, Object[k].handler);
        wr32(a + 6, some_place());
        wr32(a + 10, some_place());
        wr32(a + 14, (dice(8) - 4u) << 16 | dice(0x10000));
        wr32(a + 18, (dice(8) - 4u) << 16 | dice(0x10000));
        wr16(a + 22, dice(Object[k].n));
        wr16(a + 24, Clock1[dice(10)]);
        wr16(a + 26, dice(Object[k].frame));
        wr16(a + 28, dice(Object[k].count));
        if (dice(4) && Object[k].handler == 0x04C608)
            wr16(a + 22, (uint16_t)(0x7A + dice(8)));
        if (Object[k].handler == 0x04BDC4 && !dice(4))
            wr16(a + 28, 44);
        if (Object[k].handler == 0x04D340 && !dice(4))
            wr16(a + 28, 0xCF);
        wr16(a + 30, Object[k].waits ? dice(3) : Who[dice(6)]);
    }
    wr16(0x0F3050, 0);
    wr16(0x0F48AC, dice(8) ? 1 + dice(5) : 0);
    wr16(GAME_ACTIVE, dice(4) ? 0xFFFF : 0);
    wr32(0x0F4224, some_score());
    wr32(0x0F4228, some_score());
    wr16(0x0F591E,
         dice(3) ? (uint16_t)(dice(3) ? dice(2) << 8 : dice(16) << 8) | (1 + dice(2)) : 0);
    wr16(0x0F5920, 0x40 + dice(0x80));
    wr16(0x0F5922, 0x40 + dice(0x80));
    wr16(0x0F5948, dice(6));
    wr16(0x0F5C94, dice(3));
    wr16(0x0F6004, dice(3));
    wr16(0x0F3010, dice(4));
    for (uint32_t i = 0; i < 4; i++) /* what came last in each list */
        wr16(0x0F60A4 + 2 * i, dice(19));
    /* the flowers: how many there are, and each there, just picked, or gone */
    uint32_t flowers = 1 + dice(16);
    wr16(0x0F6016, dice(2));
    wr16(0x0F6018, dice(0x21));
    wr16(0x0F601A, dice(4));
    wr16(0x0F605C, dice(6));
    wr16(0x0F605E, dice(6));
    wr16(0x0F63B8, 1 + dice(3));
    wr16(0x0F3072, 0);
    for (uint32_t i = 0; i < 16; i++) {
        wr32(0x0F6064 + 4 * i, i < flowers ? 0x094000 + 2u * dice(0x2000) : 0xFFFFFFFF);
        wr16(0x0F594C + 2 * i, dice(3) ? 0 : 1 + dice(2));
        wr16(0x0F601C + 2 * i, dice(2) ? 0 : dice(4) ? 1 + dice(0x3F) : 0xFFFF);
        wr16(0x0F603C + 2 * i, 1 + dice(5));
    }
}

/* The round's objects over a few ticks, in many layouts. */
static bool test_objects(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 2000 && ok; seed++) {
        setup_objects(seed);
        for (int t = 0; t < 3 && ok; t++) {
            if (!rd16(LAST_OBJECT)) { /* taken, or a split could run on into what follows */
                wr16(LAST_OBJECT, 1);
                wr32(LAST_OBJECT + 2, 0x04D88C);
                wr16(LAST_OBJECT + 30, 2);
            }
            snprintf(name, sizeof name, "objects_step, layout %d, tick %d", (int)seed, t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER, false);
        }
    }
    return ok;
}

/* What the first boss's objects can be doing: falling, hopping, walking, going in a puff,
   the blasts at its end, and the ball: waiting, bouncing and going in a puff. */
static const uint32_t Spawn[8] = {0x050FA6, 0x051260, 0x0515DA, 0x051964,
                                  0x05218E, 0x04C5A4, 0x04C608, 0x04CA54};

/* The first special round in any state, its boss up or beaten, with its objects doing
   anything. */
static void setup_boss1(uint32_t seed)
{
    static const uint16_t Hit[] = {0, 0, 0, 0xFFFF, 0x0101, 0x0108, 0x0201, 0x0003, 0x0300};
    static const uint16_t Way[] = {0, 0, 0, 0x10, 0x10, 0x01, 0x12, 0x11};
    static const uint16_t ScrollY[] = {0, 0x30, 0x60, 0xFD0, 0xFA0, 0xF70, 0x31, 0xFFFF};
    static const uint16_t Rest[] = {0, 0x80, 0x12B, 0x12C};
    static const uint16_t Moved[] = {0, 0x10, 0x18, 0x30};
    static const uint16_t Clock[] = {0, 0x30, 0x60, 0x90, 0xC0, 0xF0, 0x120, 0x150, 0x180, 0x31};
    static const uint16_t Ticks[] = {0, 0x1ED3, 0x1ED4, 0x1FFF, 0x2000, 0x22FF, 0x2300, 0x2500};
    static const uint32_t EndTicks[] = {0, 0x9F, 0xA0, 0xA1, 0xBE, 0xBF, 0xC0};
    static const uint16_t Angle[] = {0, 0x3C, 0x40, 0x7B, 0x7C, 0x80, 0x81};
    static const uint16_t By[] = {0, 0, 0x8021, 0x8041, 0x8061};
    static const uint16_t AnyClock[] = {0, 1, 6, 7};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* the scenes' high words are clear */
        In[r] = 0;
    In[10] = 0x0F519A; /* where the blinks left A2 */
    wr16(EPISODE, 1);
    wr16(SPECIAL_ROUND, 1);
    wr16(DROP_BY, 0);
    wr16(P1_STATE + 14, dice(3) ? 0x42 : 0);
    wr16(P1_STATE + 0x80 + 14, dice(3) ? 0x42 : 0);
    wr16(0x0F844C, dice(0x100)); /* the players' heights, and whether they're there */
    wr16(0x0F845C, dice(0x100));
    wr16(0x0F844E, dice(2));
    wr16(0x0F845E, dice(2));
    uint32_t beaten = !dice(4), dead = !dice(8);
    wr16(0x0F6014, (uint16_t)beaten);
    wr16(0x0F6012, beaten ? 1 + dice(5) : 0);
    wr32(0x0F5926, EndTicks[dice(7)]);
    wr16(0x0F3052, 0);
    wr16(0x0F3068, dice(2) ? 0 : 0x100);
    wr16(0x0F5CBC, dice(8) ? 1 : 0);
    for (uint32_t i = 0; i < 6; i++) { /* the boss's parts, and the blows they've had */
        wr16(0x0F5CD4 + 10 * i, dead || !dice(4) ? 0 : 0xFF);
        wr16(0x0F5CD6 + 10 * i, dice(4));
        wr16(0x0F5CD8 + 10 * i, dice(12));
        wr16(0x0F5CBE + 2 * i, dice(9));
        wr16(0x0F3056 + 2 * i, Hit[dice(9)]);
    }
    wr16(0x0F5CD0, (uint16_t)(dice(8) - 1));
    wr16(0x0F5CD2, Way[dice(8)]);
    wr16(0x0F0024, ScrollY[dice(8)]);
    wr16(0x0F5C78, Rest[dice(4)]);
    wr16(0x0F5C7A, Moved[dice(4)]);
    wr16(0x0F5C84, dice(2));
    wr16(0x0F5C86, dice(4));
    wr16(0x0F5C8C, dice(9));
    wr16(0x0F5C8E, Clock[dice(10)]);
    wr16(0x0F5C90, dice(4));
    wr16(0x0F5C92, dice(2));
    wr16(0x0F5D10, dice(2));
    wr16(0x0F5D14, dice(3));
    wr16(0x0F5D16, Ticks[dice(8)]);
    wr16(0x0F5D18, 1 + dice(6));
    wr16(0x0F5D1A, dice(4) ? 0 : 1);
    wr16(0x0F5D24, dice(2));
    wr16(0x0F5938, dice(4) ? 1 : 0); /* a blow landed, and what it was, on which part */
    wr16(0x0F594A, dice(8));
    wr16(0x0F5D12, dice(7));
    wr16(0x0F301C, dice(0x10000)); /* the random number */
    scatter(0x0F5AAE, 0x10, 20);   /* its objects' sprites as of the last tick */
    for (uint32_t i = 0; i < 20; i++)
        wr16(0x0F5AB0 + 0x10 * i, By[dice(5)]);
    bool full = !dice(4);
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = 0x0F5652 + 0x20 * i, k = dice(8);
        wr16(a, !full && dice(2) ? 0 : dice(8) ? (uint16_t)(1 + dice(20)) : 0xFFFF);
        wr32(a + 2, Spawn[k]);
        wr32(a + 6, some_place());
        wr32(a + 10, some_place());
        wr32(a + 14, 0xFFFF5000);
        wr32(a + 18, 0x20000);
        wr16(a + 22, k == 4 ? dice(5) : dice(2) ? Angle[dice(7)] : dice(0x82));
        wr16(a + 24, AnyClock[dice(4)]);
        wr16(a + 26, dice(4));
        wr16(a + 28, dice(2));
        wr16(a + 30, 3 + dice(2));
        if (k >= 5) { /* the ball: slower, and a player's but while it waits */
            wr32(a + 14, 0xFFFF0000);
            wr32(a + 18, 0);
            wr16(a + 28, 0);
            wr16(a + 30, k == 5 ? dice(3) : (uint16_t)(0x13 + dice(2) + 0x10 * dice(2)));
        }
    }
}

/* The first special round over a few ticks, in many layouts: its boss and what it
   sends out. */
static bool test_boss1(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        setup_boss1(seed);
        for (int t = 0; t < 3 && ok; t++) {
            snprintf(name, sizeof name, "objects_step, first boss, layout %d, tick %d", (int)seed,
                     t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER, false);
        }
    }
    return ok;
}

/* What the second special round's objects can be doing: coming out in an arc, hopping, walking,
   going in a puff, the blasts at its end, and the ricochet: waiting, flying and going in a
   puff. */
static const uint32_t Spawn2[8] = {0x0541D0, 0x051260, 0x0515DA, 0x051964,
                                   0x05218E, 0x04CB16, 0x04CC18, 0x04CD7C};

/* The second special round, likewise. */
static void setup_boss2(uint32_t seed)
{
    static const uint16_t Faced[] = {0, 8, 0x10, 0x18, 0xFFFF, 1, 4, 7, 0x17};
    static const uint16_t Height[] = {0xF10, 0xF40, 0xF42, 0xF43, 0xF4F, 0xF50, 0xFAE,
                                      0xFBE, 0xFCE, 0xFDE, 0xFEE, 0xFFE, 0};
    static const uint16_t Sunk[] = {0xF04, 0xF00, 0xF08, 0xFEE, 0xFEF, 0xFF0, 2};
    static const uint16_t Stay[] = {0, 0x76, 0x77, 0x94, 0x95, 0xD0, 0xD1, 0xD2, 0xD3, 0xEE, 0xEF};
    static const uint16_t Struck[] = {0, 1, 7, 8, 0xF, 0x10, 0x17, 0x18, 0x1F, 0x20};
    static const uint16_t Blow[] = {0, 0, 0x0101, 0x0108, 0x0201, 0x0003, 0x0300, 0xFFFF};
    static const uint16_t Angle[] = {0, 0x3F, 0x40, 0x7D, 0x7E, 0x7F, 0x80, 0x81};
    static const uint16_t EndStep[] = {0, 0, 0, 1, 2, 5};
    setup_boss1(seed);
    wr16(SPECIAL_ROUND, 2);
    wr16(0x0F844A, dice(0x100)); /* where the players are, for the boss to come up by */
    wr16(0x0F845A, dice(0x100));
    bool beaten = rd16(0x0F6014);
    wr16(0x0F6012, beaten ? EndStep[dice(6)] : 0);
    wr32(BOSS_Y, (uint32_t)(beaten ? Sunk[dice(7)] : Height[dice(13)]) << 16 | dice(4) << 14);
    wr32(BOSS_X, 0xFD00000 + (dice(4) << 14));
    wr16(0x0F5C54, dice(2)); /* its way, and how long it's been on it */
    wr16(0x0F5C66, dice(15));
    wr16(0x0F5C72, Stay[dice(11)]);
    wr16(0x0F5C74, dice(2));
    wr16(0x0F5C78, Faced[dice(9)]);
    wr16(0x0F5C7A, Struck[dice(10)]);
    wr16(0x0F5C7C, dice(0x16));
    wr16(0x0F5C7E, dice(2));
    wr16(0x0F5C86, dice(6));
    wr16(0x0F5C8C, dice(15));
    wr16(0x0F5C8E, 0x10 * dice(14));
    wr16(0x0F5CC2, dice(0x24)); /* the blows it's had, and the next one */
    wr16(0x0F3056, Blow[dice(8)]);
    wr16(0x0F5CD4, dice(6));
    wr16(0x0F5D14, !dice(4));
    wr16(0x0F5D1C, dice(13));
    wr16(0x0F5D1E, dice(3));
    wr16(0x0F5D22, dice(3));
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = 0x0F5652 + 0x20 * i, k = dice(8);
        wr32(a + 2, Spawn2[k]);
        if (!k) { /* faster the more there have been */
            wr32(a + 14, 0x6000 + 0x2000 * dice(6));
            wr16(a + 22, dice(2) ? Angle[dice(8)] : dice(0x82));
            wr16(a + 24, dice(13));
        } else if (k >= 5) {
            wr32(a + 14, dice(2) ? 0x30000 : 0xFFFD0000);
            wr32(a + 18, dice(2) ? 0x30000 : 0xFFFD0000);
            wr16(a + 22, dice(6));
            wr16(a + 28, 0);
            wr16(a + 30, k == 5 ? dice(3) : (uint16_t)(0x13 + dice(2) + 0x10 * dice(2)));
        }
    }
}

/* The second special round over a few ticks, likewise. */
static bool test_boss2(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        setup_boss2(seed);
        for (int t = 0; t < 3 && ok; t++) {
            if (!rd16(LAST_OBJECT)) { /* taken, as in test_objects */
                wr16(LAST_OBJECT, 1);
                wr32(LAST_OBJECT + 2, 0x051964);
            }
            snprintf(name, sizeof name, "objects_step, second boss, layout %d, tick %d", (int)seed,
                     t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER, false);
        }
    }
    return ok;
}

/* What the third special round's objects can be doing: falling, hopping, walking, going in a
   puff, the blasts at its end, and the rocket: waiting, flying and going in a puff. */
static const uint32_t Spawn3[8] = {0x050FA6, 0x051260, 0x0515DA, 0x051964,
                                   0x05218E, 0x051B78, 0x051BEA, 0x04C1B4};

/* The third special round, likewise. */
static void setup_boss3(uint32_t seed)
{
    static const uint16_t EndStep[] = {0, 0, 0, 1, 2, 3, 4, 5};
    static const uint16_t Leaving[] = {0xEE, 0xEF, 0xF0, 0xFFF, 0x20};
    static const uint16_t Height[] = {0xF0,  0x50,  0x51,  0x4F,  0x4E,  0x10,
                                      0xFF1, 0xFF2, 0xFF3, 0xFF4, 0xF00, 0x100};
    static const uint16_t Stay[] = {0,    0xF,  0x10, 0x1F, 0x20, 0x27,
                                    0x28, 0x2F, 0x30, 0x77, 0x78, 0x79};
    static const uint16_t Ears[] = {0, 1, 3, 4, 5, 7, 8, 0xFFFF};
    static const uint16_t Eyes[] = {0,   1,    2,    3,    6,    7,    8,    0xE,
                                    0xF, 0x10, 0x11, 0x18, 0xAF, 0xB0, 0xB1, 0xFFFF};
    static const uint16_t Trunk[] = {0, 1, 0xF, 0x10, 0x11};
    static const uint16_t Blow[] = {0, 0, 0x0101, 0x0108, 0x0201, 0x0003, 0x0300, 0xFFFF};
    static const uint16_t To[] = {0, 0x40, 0x80};
    setup_boss1(seed);
    wr16(SPECIAL_ROUND, 3);
    if (!rd16(P1_STATE + 14) && !rd16(P1_STATE + 0x80 + 14)) /* or a spawn looks forever */
        wr16(P1_STATE + 0x80 * dice(2) + 14, 0x42);
    wr16(P1_STATE + 10, dice(0x100));
    wr16(P1_STATE + 0x80 + 10, dice(0x100));
    bool beaten = rd16(0x0F6014);
    wr16(0x0F6012, beaten ? EndStep[dice(8)] : 0);
    wr16(SPECIAL_TIME, dice(6) ? 0x100 : 0);
    wr32(BOSS_Y, (uint32_t)(beaten ? Leaving[dice(5)] : Height[dice(12)]) << 16 | dice(4) << 14);
    wr32(BOSS_X, (uint32_t)dice(0x1000) << 16);
    wr16(0x0F001C, (uint16_t)(dice(3) - 1)); /* the shake */
    wr16(0x0F5C54, dice(4) ? 1 : 0);         /* its leg, and the swing in it */
    wr16(0x0F5C66, dice(28));
    wr16(0x0F5C5A, To[dice(3)]);
    wr32(0x0F5C56, (uint32_t)(dice(2) ? dice(0x100) : rd16(0x0F5C5A) + dice(5) - 2) << 16);
    wr16(0x0F5C5E, dice(2));
    wr16(0x0F5C60, (uint16_t)(dice(0x100) - 0x80));
    wr16(0x0F5C62, (uint16_t)(dice(0x100) - 0x80));
    wr16(0x0F5C64, dice(2));
    wr16(0x0F5C68, dice(0x100));
    wr16(0x0F5C6A, dice(0x100));
    wr16(0x0F5C6C, 5 + dice(2));
    wr32(0x0F5C6E, 0x10000);
    wr16(0x0F5C72, Stay[dice(12)]); /* the stamp */
    wr16(0x0F5C74, dice(2));
    wr16(0x0F5C76, dice(4) ? 1 : 0);
    wr16(0x0F5C78, Ears[dice(8)]);
    wr16(0x0F5C7A, Eyes[dice(16)]);
    wr16(0x0F5C7C, Trunk[dice(5)]);
    wr16(0x0F5C7E, 0); /* as the round's start leaves it: only the others' bosses set it */
    wr16(0x0F5C80, dice(3));
    wr16(0x0F5C82, dice(3));
    wr16(0x0F5C86, dice(6));
    wr16(0x0F5C8C, dice(15));
    wr16(0x0F5C8E, (uint16_t)(0x30 * dice(16) + dice(2)));
    wr16(0x0F5CBE, dice(0x1A)); /* the blows it's had, and the next one */
    wr16(0x0F3056, Blow[dice(8)]);
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = 0x0F5652 + 0x20 * i, k = dice(8);
        wr32(a + 2, Spawn3[k]);
        if (k < 5)
            continue;
        wr32(a + 14, dice(4) ? 0 : 0x18000);
        wr32(a + 18, 0xFFFD0000);
        wr16(a + 22, 0);
        wr16(a + 26, dice(k == 7 ? 3 : 4));
        wr16(a + 28, 0);
        wr16(a + 30, k == 5 ? dice(3) : (uint16_t)(0x13 + dice(2) + 0x10 * dice(2)));
    }
}

/* The third special round over a few ticks, likewise. */
static bool test_boss3(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        setup_boss3(seed);
        for (int t = 0; t < 3 && ok; t++) {
            snprintf(name, sizeof name, "objects_step, third boss, layout %d, tick %d", (int)seed,
                     t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER, false);
        }
    }
    return ok;
}

/* A special round from the fourth to the seventh in any state: the last boss, in one of its four
   forms, with what they share. The first two send nothing out. */
static void setup_last_boss(uint32_t seed, uint16_t special)
{
    static const uint16_t Blow[] = {0, 0, 0x0101, 0x0108, 0x0201, 0x0003, 0x0300, 0xFFFF};
    static const uint16_t Doing[] = {0, 1, 2, 3, 3, 3, 5};
    static const uint16_t Moved[] = {0, 1, 2, 3, 4, 0x1E, 0x1F, 0x20, 0x21};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* the scenes' high words are clear */
        In[r] = 0;
    wr16(EPISODE, 1);
    wr16(SPECIAL_ROUND, special);
    wr16(DROP_BY, 0);
    for (uint32_t i = 0; i < 20; i++)
        wr16(0x0F5652 + 0x20 * i, 0);
    for (uint32_t p = 0; p < 2; p++) { /* where the players are, or that they aren't */
        bool on = dice(3);
        wr16(0x0F844A + 0x10 * p, on ? dice(0x100) : 0x180);
        wr16(0x0F844E + 0x10 * p, on ? 0x42 : 0);
    }
    wr16(0x0F6014, 0);
    wr16(0x0F5C92, !dice(8));
    wr16(0x0F5CBC, dice(8) ? 1 : 0);
    wr16(0x0F3056, Blow[dice(8)]); /* the next blow, and those it's had */
    wr16(0x0F5CBE + 2u * (special - 1u), dice(0x1A));
    wr16(0x0F5C54, dice(4) ? 1 : 0); /* its leg, and the swing in it */
    wr16(0x0F5C68, dice(0x100));
    wr16(0x0F5C6A, dice(0x100));
    wr16(0x0F5C60, (uint16_t)(dice(0x100) - 0x80));
    wr16(0x0F5C62, (uint16_t)(dice(0x100) - 0x80));
    wr16(0x0F5C5E, dice(2));
    wr16(0x0F5C64, dice(2));
    wr16(0x0F5C7A, Moved[dice(9)]); /* what it's doing */
    wr16(0x0F5C7E, dice(2));
    wr16(0x0F5CD4, Doing[dice(7)]);
    wr16(0x0F5D10, dice(2));
    memset(mem + 0x0F5D3C, 0, 0x0F5E5A - 0x0F5D3C); /* the last two's, as the round starts */
}

/* Its first form, in the fourth. */
static void setup_boss4(uint32_t seed)
{
    static const uint16_t Height[] = {0, 0x50, 0xEA, 0xEB, 0xEC, 0x1FF, 0x200, 0x201, 0x230, 0xFF0};
    static const uint16_t At[] = {0,    0x2D, 0x2F, 0x30, 0x31, 0x4F, 0x50,
                                  0x51, 0x7E, 0x7F, 0x80, 0x81, 0xFF, 0xFFFF};
    static const uint16_t To[] = {0, 0x80, 0x81, 0xFF};
    static const uint16_t Since[] = {0, 0x12B, 0x12C, 0x12D, 0x167, 0x168, 0x169, 0x200};
    static const uint16_t Rested[] = {0, 1, 0x72, 0x73, 0x74, 0x75};
    setup_last_boss(seed, 4);
    wr32(BOSS_Y, (uint32_t)Height[dice(10)] << 16 | dice(4) << 14);
    wr32(BOSS_X, (uint32_t)(dice(0x100) - 0x80) << 16);
    wr16(BOSS_X, rd16(BOSS_X) & 0xFFF);
    wr16(0x0F5C66, dice(9));
    wr32(0x0F5C56, (uint32_t)(dice(2) ? dice(0x84) : At[dice(14)]) << 16);
    wr16(0x0F5C5A, To[dice(4)]);
    wr16(0x0F5C6C, 5);
    wr32(0x0F5C6E, (2u + dice(2)) << 16);
    wr16(0x0F5D26, 1 + dice(6));
    wr16(0x0F5D28, Since[dice(8)]);
    wr16(0x0F5D2A, dice(2));
    uint32_t face = dice(4); /* the one that's drawn */
    for (uint32_t i = 0; i < 3; i++)
        wr16(0x0F5D2C + 2 * i, i == face);
    wr16(0x0F5D32, dice(4));
    wr16(0x0F5D34, 1 + dice(2));
    wr16(0x0F5C78, Rested[dice(6)]);
    wr16(0x0F5C7C, dice(6));
}

/* Its second form, in the fifth. */
static void setup_boss5(uint32_t seed)
{
    static const uint16_t Along[] = {0, 1, 2, 0xFFE, 0xFFF, 0x80};
    static const uint16_t Height[] = {0,     1,     0xDFF, 0xE00, 0xF7F, 0xF80, 0xF81, 0xF8F,
                                      0xF90, 0xF91, 0xF9E, 0xF9F, 0xFA0, 0xFA1, 0xFA2, 0xFEE,
                                      0xFEF, 0xFF0, 0xFFD, 0xFFE, 0xFFF, 0x1E0};
    static const uint16_t Down[] = {0, 0xB, 0xC, 0xD};
    static const uint16_t Slid[] = {0,    0x27, 0x28, 0x2F, 0x30, 0x37, 0x38,
                                    0x47, 0x48, 0x5D, 0x5E, 0x6F, 0x70};
    static const uint16_t Clock[] = {0, 4, 8, 0x10, 0x18, 0x20};
    static const uint16_t Rested[] = {0, 1, 0xCF, 0xD0, 0xD1};
    static const uint32_t Speed[] = {0x10000, 0x2A000, 0x2B000, 0x2C000};
    setup_last_boss(seed, 5);
    wr32(BOSS_Y, (uint32_t)Height[dice(22)] << 16 | dice(4) << 14);
    wr32(BOSS_X, (uint32_t)(dice(2) ? Along[dice(6)] : (dice(0x100) - 0x80) & 0xFFF) << 16);
    uint32_t dives = dice(3) ? 0 : 1 + dice(3); /* only as it glides, or once it's beaten */
    wr16(0x0F5C66, dives || !dice(4) ? 0x1A + 2 * dice(3) + !dice(8) : dice(0x23));
    if (dives && rd16(0x0F5C66) != 0x1F)
        wr16(0x0F5C66, rd16(0x0F5C66) & ~1u);
    wr16(0x0F5D3A, (uint16_t)dives);
    wr32(0x0F6006, Speed[dice(4)]);
    wr16(0x0F5C5A, 0x40 * dice(4));
    wr32(0x0F5C56, (uint32_t)(rd16(0x0F5C5A) + 4 * dice(0x40)) << 16);
    if (dice(2)) /* about to get there */
        wr16(0x0F5C56, (uint16_t)(rd16(0x0F5C5A) + (rd16(0x0F5C5E) ? 4 : -4)));
    wr16(0x0F5C6C, 3 + dice(2));
    wr32(0x0F5C6E, dice(4) ? 0x40000 : 0x80000);
    wr16(0x0F5C78, Rested[dice(5)]);
    wr16(0x0F5C7C, Clock[dice(6)]);
    wr16(0x0F5D36, Down[dice(4)]);
    wr16(0x0F5D38, Slid[dice(13)]);
    wr16(0x0F600A, dice(2));
    wr16(0x0F600E, dice(2));
}

/* Its third form, in the sixth, with its spawns, which are the third round's and their rocket. */
static void setup_boss6(uint32_t seed)
{
    static const uint16_t Doing[] = {0, 1, 1, 1, 2, 2, 4};
    static const uint16_t Clock[] = {0, 1, 2, 7, 8, 0xF, 0x10, 0x18, 0x1F, 0x20, 0x70, 0x78};
    static const uint16_t Stays[] = {0,    0xF,  0x10, 0x17, 0x18, 0x1F, 0x20,  0x27, 0x28,
                                     0x2F, 0x30, 0x31, 0xEF, 0xF0, 0xFF, 0x100, 0x101};
    static const uint16_t Tail[] = {0, 4, 5, 9, 0xA};
    static const uint16_t Along[] = {0, 1, 2, 0x30, 0x50, 0x100, 0xFB0, 0xFD0, 0xFFE, 0xFFF};
    static const uint16_t Height[] = {0, 4, 8, 0x40, 0xCF, 0xD0};
    static const uint16_t Blow[] = {0, 0x0101, 0x0108, 0x0201, 0x0003, 0x0300, 0xFFFF, 0xFFFF};
    setup_boss3(seed);
    wr16(SPECIAL_ROUND, 6);
    for (uint32_t i = 0; i < 0x100; i++) /* its tiles keep the colours that are there */
        wr16(SCROLL2_RAM + 2 * i, dice(0x10000));
    bool beaten = !dice(4);
    uint16_t leg = dice(10), step = beaten ? dice(9) : dice(4), doing = step < 6 ? 3 : 4;
    bool side = leg == 2 || leg == 3 || leg == 6 || leg == 9;
    wr16(0x0F6014, 0); /* only the first three set these */
    wr16(0x0F6012, 0);
    wr16(0x0F5D14, 0);
    wr16(0x0F5C8E, dice(0x100)); /* what its spawns spin by */
    wr16(0x0F5C92, step < 6 ? dice(2) : 0);
    wr16(0x0F5C66, leg);
    wr16(0x0F5C7C, Clock[dice(12)]);
    wr16(0x0F5C7E, dice(2));
    wr16(0x0F5CC8, dice(0x28)); /* the blows it's had, and the next one */
    wr16(0x0F3056, Blow[dice(8)]);
    wr16(0x0F5CD4, beaten ? doing : Doing[dice(7)]);
    wr16(0x0F5D28, dice(4));
    wr16(0x0F5D3C, dice(4) ? 1 : 0);
    wr16(0x0F5D3E, Stays[dice(17)]);
    wr16(0x0F5D40, step);
    wr16(0x0F5D42, dice(4) ? 1 : 0);
    wr16(0x0F5D44, Tail[dice(5)]);
    wr16(0x0F5D46, dice(side ? 3 : 8));
    wr16(0x0F5D48, beaten);
    memset(mem + 0x0F5D4A, 0, 0x0F5E5A - 0x0F5D4A); /* the next form's, as the round starts */
    wr16(0x0F600E, 0);
    wr32(BOSS_X, (uint32_t)Along[dice(10)] << 16);
    wr32(BOSS_Y, (uint32_t)Height[dice(6)] << 16);
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = 0x0F5652 + 0x20 * i;
        if (step >= 6) /* gone with the picture they were in front of */
            wr16(a, 0);
        if (rd32(a + 2) == 0x05218E) /* and only the first three end in blasts */
            wr32(a + 2, 0x050FA6);
    }
}

/* What the last one's objects can be doing: a rock falls, and breaks into pieces, which go in a
   puff; and a flame goes to the ground, after its player, and in a puff. */
enum { ROCK, ROCK_BREAKS, PIECE, PIECE_PUFF, FLAME, FLAME_AFTER, FLAME_PUFF };
static const uint32_t Seventh[7] = {0x057F8A, 0x058142, 0x0581F2, 0x05839E,
                                    0x058796, 0x05896C, 0x058D00};

/* One of those, its sprite of the last tick touched by any of what could have. */
static void setup_boss7_object(uint32_t i, uint32_t k, bool moves)
{
    static const uint16_t Clock[] = {0, 3, 4, 5, 7, 8, 9, 0xF, 0x10, 0x11};
    static const uint16_t Until[] = {0, 1, 0x33, 0x34, 0x67, 0x68, 0x9B, 0x9C, 0xCF, 0xD0};
    static const uint16_t Opened[] = {0, 0xF, 0x10, 0x11, 0x20, 0x21, 0x30, 0x31};
    static const uint16_t EdgeX[] = {3, 4, 5, 0xE, 0x10, 0xEF, 0xF0, 0xF3, 0xF4};
    static const uint16_t EdgeY[] = {3,    4,    0x10, 0x9F, 0xA0, 0xA1, 0xCE,
                                     0xCF, 0xD0, 0xDF, 0xE0, 0xFE, 0xFF, 0xFF98};
    static const uint16_t By[] = {0, 0, 0x8021, 0x8041, 0x8011, 0x8031};
    uint32_t a = 0x0F5652 + 0x20 * i, p = i / 3;
    wr16(a, dice(8) ? (uint16_t)(1 + i) : 0xFFFF);
    wr32(a + 2, Seventh[k]);
    wr32(a + 6, (uint32_t)(dice(4) ? 0x20 + dice(0xC0) : EdgeX[dice(9)]) << 16 | dice(0x10000));
    wr32(a + 10, (uint32_t)(dice(3) ? 0x20 + dice(0xC0) : EdgeY[dice(14)]) << 16 | dice(0x10000));
    wr32(a + 14, dice(2) ? 0x28000 : 0xFFFD8000);
    wr32(a + 18, dice(2) ? 0x28000 : 0xFFFD8000);
    wr16(a + 22, dice(0x10));
    wr16(a + 24, dice(9));
    wr16(a + 26, dice(3));
    wr16(a + 28, dice(2));
    wr16(a + 30, k == ROCK ? dice(2) : 0x10 + 0x10 * dice(2));
    if (k == ROCK)
        wr32(a + 18, dice(0x30) << 12);
    if (k == FLAME) {
        wr16(a + 22, dice(2) ? 0 : dice(0x21));
        wr16(a + 24, moves ? dice(2) : Clock[dice(10)]);
        wr16(a + 28, Opened[dice(8)]);
        wr16(a + 30, dice(2));
        wr32(a + 14, (dice(4) - 2u) << 16 | dice(0x10000));
        wr32(a + 18, 0x10000);
    }
    if (k == FLAME_AFTER) {
        wr16(a + 22, Until[dice(10)]);
        wr32(a + 14, 0x10000);
        if (dice(2)) /* about over its player */
            wr16(a + 6, (uint16_t)(rd16(0x0F412E + 0x80 * p) + dice(3) - 1));
    }
    wr16(0x0F596E + 0x10 * i, By[dice(6)]);
}

/* Its fourth form, in the seventh, at any stage, with rocks or each player's flames, and
   the pieces. */
static void setup_boss7(uint32_t seed)
{
    static const uint16_t Along[] = {0,    0x10, 0x4F, 0x50,  0x60,  0x78,
                                     0x80, 0xE0, 0xC0, 0xF90, 0xF98, 0xFF0};
    static const uint16_t Height[] = {0, 1, 4, 8, 0x1E, 0x1F, 0x20, 0x50};
    static const uint16_t Form[] = {0, 0xF, 0x10, 0x4F, 0x50, 0x9F, 0xA0, 0xCF, 0xD0};
    static const uint16_t Shakes[] = {0, 0xF, 0x10, 0x1F, 0x20, 0x27, 0x28, 0x2F, 0x30};
    static const uint16_t Clock[] = {0,    1,    7,    8,    0xF,  0x10, 0x17, 0x18, 0x1F, 0x20,
                                     0x37, 0x38, 0x3C, 0x3F, 0x40, 0x44, 0x47, 0x48, 0x7F, 0x80};
    static const uint16_t Moved[] = {0, 0x2F, 0x30, 0x37, 0x38, 0x77, 0x78, 0x7F, 0x80};
    static const uint16_t Rested[] = {0, 1, 3, 4, 7, 8, 0xF, 0x10, 0x17, 0x18, 0x1F, 0x20, 0x4F};
    static const uint16_t Struck[] = {0, 1, 7, 8, 0xF, 0x10};
    static const uint16_t Look[] = {0, 1, 2, 0xFF};
    static const uint32_t Speed[] = {0, 0x10000, 0x40000};
    static const uint16_t Player[] = {0, 0xB, 0xD, 0xE};
    static const uint16_t To[] = {0xF90, 0xFF0, 0x78, 0x10, 0xF98, 0, 0x60, 0}; /* its places */
    setup_last_boss(seed, 7);
    for (uint32_t i = 0; i < 0x100; i++) /* its tiles keep the colours that are there */
        wr16(SCROLL2_RAM + 2 * i, dice(0x10000));
    bool beaten = !dice(4), moves = dice(4);
    uint16_t stage = beaten ? 0x30 + dice(8) : dice(4) ? dice(0x30) : 6 * dice(8);
    bool falls = stage % 12 == 0, throws = stage % 12 == 6; /* what it can do besides fly */
    static const uint16_t Doing[] = {0, 2, 2, 3, 6};
    wr16(0x0F6014, stage > 0x30);
    wr16(0x0F5CBC, beaten || dice(8) ? 1 : 0);
    wr16(0x0F5D5C, beaten);
    wr16(0x0F5D4A, stage);
    wr16(0x0F5CD4, falls && dice(4) ? 1 : throws && dice(4) ? 4 : Doing[dice(5)]);
    wr16(0x0F5D28, Form[dice(9)]);
    if (rd16(0x0F5CD4) == 1 && rd16(0x0F5D28) >= 0xA0)
        wr16(0x0F5D28, 0x9F); /* the rocks fall long before it takes off */
    wr16(0x0F5D3C, dice(3));
    wr16(0x0F5D3E, Shakes[dice(9)]);
    wr16(0x0F5C78, dice(8) ? Rested[dice(13)] : 0x50);
    wr16(0x0F5C7A, Moved[dice(9)]);
    wr16(0x0F5C7C, Clock[dice(20)]);
    wr32(BOSS_X, (uint32_t)(Along[dice(12)] + dice(3) - 1) << 16);
    if (stage % 6 == 3 && dice(2))
        wr16(BOSS_X, (uint16_t)(To[stage / 6] + dice(5) - 2));
    wr32(BOSS_Y, (uint32_t)Height[dice(8)] << 16 | dice(4) << 14);
    wr32(0x0F6006, Speed[dice(3)]);
    wr16(0x0F0018, 4 * dice(3));
    wr16(0x0F001C, 4 * dice(3));
    wr16(0x0F5D4C, dice(4)); /* the pieces, and whose */
    wr16(0x0F5C92, !dice(4));
    wr16(0x0F5D5A, 0x10 + 0x10 * dice(2));
    wr16(0x0F592A, 0x10 + dice(0xE0));
    wr16(0x0F592C, 0x10 + dice(0xE0));
    wr16(0x0F5D4E, dice(4) ? 1 : 0); /* which way it looks */
    wr16(0x0F5D50, Look[dice(4)]);
    wr16(0x0F5D56, dice(2) ? 0 : 1 + dice(2)); /* struck */
    wr16(0x0F5D58, Struck[dice(6)]);
    wr16(0x0F594A, dice(0x300));
    wr16(0x0F5CCA, 0x30 + dice(0x24)); /* about beaten, or not */
    wr16(0x0F5D5E, moves);             /* the flames */
    for (uint32_t i = 0x0F5D62; i < 0x0F5E54; i += 2)
        wr16(i, dice(0x10000));
    wr16(0x0F5E54, dice(2));
    wr16(0x0F5E56, dice(2));
    wr16(0x0F5E58, 1 + dice(4));
    for (uint32_t p = 0; p < 2; p++) {
        wr16(0x0F412E + 0x80 * p, 0x20 + dice(0xC0));
        wr16(0x0F4130 + 0x80 * p, dice(4) ? 0xA0 + dice(0x30) : 0xD0);
        wr16(0x0F414C + 0x80 * p, Player[dice(2) ? 0 : dice(4)]);
    }
    scatter(0x0F5AAE, 0x10, 20); /* the pieces' sprites as of the last tick */
    for (uint32_t i = 0; i < 20; i++)
        wr16(0x0F5AB0 + 0x10 * i, dice(3) ? 0 : 0x8091);
    bool flames = dice(2), full = !dice(4);
    for (uint32_t i = 0; i < 20; i++) {
        bool piece = i >= 7 || (flames && i == 6);
        if (full || dice(2))
            setup_boss7_object(i,
                               piece    ? PIECE + dice(2)
                               : flames ? FLAME + dice(3)
                                        : dice(4),
                               moves);
    }
}

/* Those over a few ticks, likewise. */
static bool test_last_boss(const char *form, void (*set)(uint32_t))
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        set(seed);
        for (int t = 0; t < 3 && ok; t++) {
            snprintf(name, sizeof name, "objects_step, %s, layout %d, tick %d", form, (int)seed, t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER, false);
        }
    }
    return ok;
}

static bool test_boss4(void) { return test_last_boss("fourth boss", setup_boss4); }
static bool test_boss5(void) { return test_last_boss("fifth boss", setup_boss5); }
static bool test_boss6(void) { return test_last_boss("sixth boss", setup_boss6); }
static bool test_boss7(void) { return test_last_boss("seventh boss", setup_boss7); }

/* Episode 2's first special round in any state: the tank coming, firing, going or blowing up, its
   shells, and a wave of bugs. Nothing in it puts any of the round's objects there. */
static void setup_tank(uint32_t seed)
{
    static const uint16_t Life[] = {1, 2, 8, 20, 20, 20, 0xFFFF, 0xFFFF, 0xFFFE};
    static const uint16_t Lit[] = {0, 0, 0, 1, 2, 3, 0x1E};
    static const uint16_t Hit[] = {0, 0, 0xFFFF, 0x0101, 0x0103, 0x0201, 0x0203, 0x0001, 0x0301};
    static const uint16_t Time[] = {0, 0xFFFF, 0xFFFF, 0xFFFF, 0x100, 0x100, 0x100, 0x100};
    static const uint16_t Wait[] = {0, 1, 2, 0x78};
    static const uint16_t WaveWait[] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 1, 0x3C};
    static const uint16_t By[] = {0, 0, 0, 0, 0, 0, 0x8021, 0x8041, 0x8011};
    static const uint16_t Frames[] = {1, 3, 3, 5, 2}; /* of a bug's animation in each doing */
    static const uint16_t EdgeX[] = {0xFFF0, 0xFFF1, 0xFFEF, 0xFF, 0x100, 0x101};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* special_step clears them */
        In[r] = 0;
    for (uint32_t i = 0; i < 20; i++)
        wr16(object(i), 0);
    wr16(EPISODE, 2);
    wr16(SPECIAL_ROUND, 0x10);
    wr16(0x0F3052, dice(4) ? 0 : 1);
    wr16(0x0F3056, Hit[dice(9)]);
    wr16(0x0F3068, Time[dice(8)]);
    wr16(DROP_BY, 0);
    wr16(PLAYERS_ON, dice(4));
    wr16(FADE_ON, !dice(6));
    wr16(FADE_OUT, !dice(6));
    for (uint32_t p = 0; p < 2; p++)
        wr16(player(p) + X, dice(0x100));

    uint32_t range = dice(3), doing = dice(4);
    wr16(0x0F528E, dice(40) ? 1 : 0);
    wr16(0x0F5290, dice(2));
    wr16(0x0F5292, (uint16_t)range);
    wr16(0x0F5296, 1 + dice(3)); /* the shells left */
    wr16(0x0F5298, (uint16_t)doing);
    wr16(0x0F529A, Wait[dice(4)]);
    wr16(0x0F529C, dice(16 + range)); /* the gun: how far on, up to the word that ends it */
    wr32(0x0F529E, dice(3) ? 0xF0A4 + dice(0xF5C) : dice(0x10000));
    wr16(0x0F52A2, dice(doing & 1 ? 17 : 2));
    wr32(0x0F52A4, dice(0x10000));
    wr16(0x0F52A8, dice(10)); /* which place it's at, and there */
    wr16(0x0F52AA, rd16(0x0190C8 + 8u * dice(9)));
    wr16(0x0F52AC, dice(2));
    wr16(0x0F52AE, dice(6));
    wr32(0x0F52B0, dice(0x10000));
    wr16(0x0F52B4, dice(2));
    wr16(0x0F52B8, Life[dice(9)]);
    wr16(0x0F52BA, Lit[dice(7)]);
    wr16(0x0F52BC, dice(2) ? 0xF000 : 0xE000);
    wr16(0x0F52BE, dice(14)); /* the blasts */
    wr16(0x0F52C0, dice(2) ? 12 : dice(13));
    wr32(0x0F52C2, dice(0x10000));

    for (uint32_t i = 0; i < 3; i++) { /* the shells */
        uint32_t a = 0x0F52C6 + 0x20 * i, s = PART_SPRITES + 0x10 * i;
        uint16_t is = (uint16_t)(dice(4) % 3);
        wr16(a, is);
        wr16(a + 2, dice(is == 2 ? 12 : 3));
        wr32(a + 4, dice(0x10000));
        wr16(a + 8, 0xE8 + dice(0x60));
        wr32(a + 10, dice(0x10000));
        wr32(a + 14, dice(0x10000));
        wr16(s + X, dice(0x100));
        wr16(s + Y, dice(2) ? 0xC8 + dice(10) : dice(0xD0));
    }

    /* the bugs: how far the wave is, and all of them gone in one of six */
    bool gone = !dice(6);
    wr16(0x0F5326, dice(6));
    wr16(0x0F5328, gone ? 0xFFFF : WaveWait[dice(7)]);
    wr16(0x0F532A, gone ? 5 : dice(6));
    wr16(0x0F532C, dice(3));
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t a = 0x0F532E + 0x20 * i, s = PART_SPRITES + 0x30 + 0x10 * i;
        uint16_t is = (uint16_t)(gone || !dice(8) ? 0xFFFF : dice(5));
        bool right = dice(2);
        memset(mem + a, 0, 0x20);
        wr16(a, is);
        wr16(a + 2, is < 5 ? dice(Frames[is]) : 0);
        wr32(a + 4, dice(0x10000));
        wr32(a + 8, dice(0x10000));
        wr16(a + 12, dice(0x100));
        wr16(a + 14, is == 4 ? 1 + dice(3) : 8 * dice(16));
        wr32(a + 16, is == 3 ? (right ? 0xCCCC : 0xFFFF3334) : dice(2) ? 0xCCCC : 0x16666);
        wr16(s + FLAGS, right ? 0x46 : 6);
        wr16(s + X, dice(2) ? EdgeX[dice(6)] : dice(0x100));
        wr16(s + Y, dice(2) ? 0xC8 + dice(10) : dice(0xD0));
        wr16(PART_SPRITES_WERE + 0x30 + 0x10 * i + HIT, By[dice(9)]);
    }
}

/* That over a few ticks, likewise. A6 is where the original has a wave's order. */
static bool test_tank(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        setup_tank(seed);
        for (int t = 0; t < 3 && ok; t++) {
            snprintf(name, sizeof name, "objects_step, tank, layout %d, tick %d", (int)seed, t);
            ok &= run(name, 0x04B968, objects_step, OBJECTS_CLOBBER | 1 << 14, false);
        }
    }
    return ok;
}

/* Its second one in any state: the alarms quiet, going off, stopping or wrecked, and up to two
   planes on their way, or crashing. One of the players is always there, as in the game: the
   original looks for one till it finds them. */
static void setup_alarms(uint32_t seed)
{
    static const uint32_t Alarm[] = {0x05E310, 0x05E3E8, 0x05E536, 0x05E69E};
    static const uint32_t Plane[] = {0x05EED8, 0x05ED12, 0x05EB88, 0x05ECCA, 0x05EFB2};
    static const uint32_t Speed[][2] = {
        {0x10000, 0}, {0xFFFF0000, 0}, {0, 0xFFFF0000}, {0, 0x10000}, {0, 0}};
    static const uint16_t Life[] = {0, 1, 2, 3, 4, 8, 20};
    static const uint16_t Time[] = {0, 0xFFFF, 0xFFFF, 0xFFFF, 0x100, 0x100, 0x100, 0x100};
    static const uint16_t Wait[] = {0, 0, 1, 2, 0x3C};
    static const uint16_t Who[] = {0, 0x10, 0x20, 0x88};
    static const uint16_t RodType[] = {0x8021, 0x8021, 0x8041, 0x8041, 0x8061, 0x0021};
    static const uint16_t Hit[] = {0, 0, 0, 0x8021, 0x8021, 0x8041, 0x8041, 0x8061};
    static const uint16_t Edge[] = {0xFFE1, 0xFFE0, 0x12F, 0x130};
    static const uint16_t Ticks[] = {0xFFD0, 0xFFFF, 0, 0, 1, 1};
    static const uint16_t PlaneWho[] = {0, 0, 0, 0, 1, 2, 0x10};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* special_step clears them */
        In[r] = 0;
    memset(mem + OBJECTS, 0, 20 * 0x20);
    wr16(EPISODE, 2);
    wr16(SPECIAL_ROUND, 0x11);
    wr16(DROP_BY, 0);
    wr16(0x0F301C, dice(0x10000)); /* the next random number */
    wr16(SPECIAL_OVER, dice(4) ? 0 : 1);
    wr16(SPECIAL_TIME, Time[dice(8)]);
    if (!rd16(PLAYER_SPRITES + TILE))
        wr16(PLAYER_SPRITES + 16 * dice(2) + TILE, 0x42);

    wr16(0x0F5CBC, dice(40) ? 1 : 0);
    wr16(0x0F5D16, dice(3) ? 0 : 1);
    wr16(0x0F5D18, dice(2) ? 0 : dice(4)); /* which list the planes go by */
    wr16(0x0F5D3A, Wait[dice(5)]);
    wr16(0x0F5D4A, dice(32));
    wr16(0x0F5C78, dice(2));
    for (uint32_t i = 0; i < 2; i++) /* how far each of the planes is along its waves */
        wr32(0x0F5EBE + 4 * i, dice(0x10000) << 16 | dice(0x10000));

    bool wrecked = !dice(5);
    uint32_t rung = dice(8); /* a rod is at this one */
    for (uint32_t i = 0; i < 8; i++) {
        uint32_t a = object(i), was = SPRITES_WERE + 16 * i, k = wrecked ? 3 : dice(4);
        wr16(a, dice(8) ? 1 + i : 0xFFFF);
        wr32(a + O_STEP, Alarm[k]);
        wr16(a + O_X, i < 4 ? 0x10 : 0xF0);
        wr16(a + O_Y, rd16(0x05E1CE + 2 * i));
        wr16(a + O_N, dice(3) ? 0 : 1 + dice(8));
        wr16(a + O_CLOCK, dice(2) ? 7 : dice(7));
        wr16(a + O_FRAME, dice(k == 3 ? 7 : 4));
        wr16(a + O_TICKS, 1 + dice(3));
        wr16(a + O_WHO, k == 3 && (wrecked || dice(2)) ? 0x88 : Who[dice(4)]);
        wr16(0x0F5CD4 + 2 * i, Life[dice(7)]);
        wr16(was + TYPE, 0x8071);
        wr32(was + BOXES, 0x020916);
        wr32(was + X, (uint32_t)rd16(a + O_X) << 16 | rd16(a + O_Y));
    }
    for (uint32_t p = 0; p < 2; p++) { /* the last of each rod's sprites before its end */
        uint32_t rod = ROD_SPRITES + 0x20 + 0x40 * p;
        wr16(rod + TYPE, RodType[dice(6)]);
        wr16(rod + FLAGS, dice(2) ? FACING : 0);
        wr16(rod + X, (uint16_t)(rd16(object(rung) + O_X) + dice(0x30) - 0x18));
        wr16(rod + Y, dice(4) ? rd16(object(rung) + O_Y) : dice(0x100));
    }
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t a = object(18 + i), k = dice(5);
        wr16(PLANE_SPRITES + 16 * i + HIT, Hit[dice(8)]);
        if (dice(3) == 0)
            continue;
        wr16(a, dice(8) ? 9 + i : 0xFFFF);
        wr32(a + O_STEP, Plane[k]);
        wr32(a + O_X, (dice(3) ? dice(0x100) : Edge[dice(4)]) << 16);
        wr32(a + O_Y, (dice(3) ? dice(0x100) : Edge[dice(4)]) << 16);
        wr32(a + O_DX, Speed[k][0]);
        wr32(a + O_DY, Speed[k][1]);
        wr16(a + O_N, dice(8));
        wr16(a + O_CLOCK, k == 4 && dice(2) ? 7 : dice(4));
        wr16(a + O_FRAME, dice(k == 4 ? 3 : 2));
        wr16(a + O_TICKS, k < 2 ? dice(2) : Ticks[dice(6)]);
        wr16(a + O_WHO, k == 4 ? 0x10 + 0x10 * dice(2) : PlaneWho[dice(7)]);
    }
}

static bool test_alarms(void) { return test_last_boss("alarms", setup_alarms); }

/* Its third one in any state: the two robots coming in, circling, joining and firing, or going
   back, each on its own way or at the end of it, or blowing up; and their globes, up to 16. */
static void setup_robots(uint32_t seed)
{
    static const uint16_t Time[] = {0, 0xFFFF, 0xFFFF, 0xFFFF, 0x100, 0x100, 0x100, 0x100};
    static const uint16_t Blows[] = {0, 1, 18, 19, 22, 24, 0xFFFF, 0xFFFF};
    static const uint16_t Lit[] = {0, 0, 0, 0, 1, 2, 0x3C};
    static const uint16_t Hit[] = {0, 0, 0, 0, 0x8021, 0x8041, 0x8011, 0x8061};
    static const uint16_t Wait[] = {0, 0, 1, 0x3C};
    static const uint16_t Frame[] = {0x15, 0x16, 0x2A, 0x2B};
    static const uint16_t EdgeX[] = {0xFFEF, 0xFFF0, 0xFFF1, 0xFFF2, 0xFE, 0xFF, 0x100, 0x101};
    static const uint16_t EdgeY[] = {0xFFEF, 0xFFF0, 0xFFF1, 0xFFF2, 0xD2, 0xD3, 0xD4, 0xD5};
    static const uint16_t Tiles[][3] = {{3, 5, 5}, {3, 5, 5}, {3, 3, 2},
                                        {3, 3, 2}, {3, 3, 2}, {3, 3, 2}}; /* and what ends them */
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* special_step clears them */
        In[r] = 0;
    memset(mem + OBJECTS, 0, 20 * 0x20);
    wr16(EPISODE, 2);
    wr16(SPECIAL_ROUND, 0x12);
    wr16(DROP_BY, 0);
    wr16(PLAYERS_ON, dice(4));
    wr16(0x0F301C, dice(0x10000)); /* the next random number */
    bool on = dice(40);
    wr16(SPECIAL_OVER, dice(8) ? 0 : 1);
    wr16(SPECIAL_TIME, Time[dice(8)]);
    wr16(0x0F542E, Blows[dice(8)]);
    wr16(0x0F5430, Lit[dice(7)]);

    uint32_t both = dice(8), pair = dice(3); /* most often they do the same */
    uint16_t level = 0x30 + dice(0x90);
    uint16_t stage = dice(11), frame = dice(2) ? 12 : dice(13); /* they blow up in step */
    uint32_t clock = dice(0x10000);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t a = 0x0F53CE + 0x30 * i, s = PLANE_SPRITES + 16 * i, k = pair ? both : dice(8);
        uint32_t near = dice(3); /* right there, about there, or anywhere */
        uint16_t x = 0x90, y = 0x80;
        for (uint32_t w = 0; w < 0x30; w += 2)
            wr16(a + w, 0);
        wr16(a + 0x1C, dice(0x100));
        wr16(a + 0x1E, dice(0xC0));
        wr16(a + 0x22, 0x60 + dice(0x40));
        if (k == 0)
            x = 0x78 + 0x30 * i, y = 0x38;
        else if (k == 4 || k == 6)
            y = rd16(a + 0x22);
        else if (k == 7)
            x = rd16(a + 0x1C), y = rd16(a + 0x1E);
        else if (k != 3)
            y = level;
        if (near || k == 1) {
            uint32_t by = near == 2 || k == 1 ? 0x40 : 3;
            x = (uint16_t)(x + dice(2 * by) - by), y = (uint16_t)(y + dice(2 * by) - by);
        }
        if (k == 1 && dice(2)) /* level with the other one */
            y = level;
        wr16(a, on);
        wr16(a + 2, (uint16_t)i);
        wr16(a + 4, (uint16_t)k);
        wr16(a + 6, k == 5 ? (dice(2) ? Frame[dice(4)] : dice(0x2B)) : dice(3));
        wr32(a + 8, dice(0x10000));
        wr32(a + 0xC, dice(0x100) << 16 | dice(0x10000));
        wr16(a + 0x12, Wait[dice(4)]);
        wr32(a + 0x14, dice(0x10000));
        wr32(a + 0x18, dice(0x10000));
        wr16(a + 0x24, stage);
        wr16(a + 0x26, frame);
        wr32(a + 0x28, clock);
        wr16(s + TYPE, 0x8061);
        wr16(s + HIT, Hit[dice(8)]);
        wr16(s + X, x);
        wr16(s + Y, y);
    }
    for (uint32_t p = 0; p < 2; p++) { /* a player in line with one of them, or not */
        uint32_t a = player(p), s = PLANE_SPRITES + 16 * dice(2), in = dice(3);
        wr16(a + TILE, dice(4) ? 0x42 : 0);
        wr16(a + X, in == 1 ? rd16(s + X) - 0x10 : dice(0x100));
        wr16(a + Y, in == 2 ? rd16(s + Y) - 0x10 : dice(0xD0));
    }

    bool full = !dice(4);
    for (uint32_t i = 0; i < 16; i++) {
        uint32_t a = 0x0F5432 + 0x22 * i, s = PART_SPRITES + 16 * i;
        uint32_t look = dice(6), stage = dice(3), way = 1 + dice(8);
        for (uint32_t w = 0; w < 0x22; w += 2)
            wr16(a + w, 0);
        if (!full && dice(2))
            continue;
        wr16(a, stage == 1 ? way : 9);
        wr16(a + 2, (uint16_t)way);
        wr32(a + 8, dice(0x10000));
        wr32(a + 0xC, dice(0x10000));
        wr16(a + 0x10, (uint16_t)look);
        wr16(a + 0x12, (uint16_t)stage);
        wr32(a + 0x14, dice(2) ? 0xF000 : dice(0x10000));
        wr16(a + 0x18, dice(2) ? Tiles[look][stage] - 1 : dice(Tiles[look][stage]));
        wr16(s + X, dice(3) ? dice(0x100) : EdgeX[dice(8)]);
        wr16(s + Y, dice(3) ? dice(0xD0) : EdgeY[dice(8)]);
    }
}

static bool test_robots(void) { return test_last_boss("robots", setup_robots); }

/* Its fourth one in any state: the brain on any of its ways and in any stage of its end, with its
   arms coming out, swinging, drawing in, flying or blowing up. */
static void setup_brain(uint32_t seed)
{
    static const uint16_t Time[] = {0, 0xFFFF, 0xFFFF, 0xFFFF, 0x100, 0x100, 0x100, 0x100};
    static const uint16_t Blow[] = {0, 0, 0, 0, 0xFFFF, 0xFFFF, 0x0101, 0x0103, 0x0201, 0x0001};
    static const uint16_t Hit[] = {0, 0, 0, 0, 0x8021, 0x8021, 0x8041, 0x8041, 0x8061};
    static const uint16_t Ticks[] = {0, 0, 0x100, 0x3840 - 2, 0x3840 - 1, 0x3840, 0x3841};
    static const uint16_t Clock[] = {0,    3,    5,    7,    9,    0xB,  0xF,
                                     0x17, 0x1F, 0x27, 0x2F, 0x37, 0x57, 0x7F};
    static const uint16_t Lit[] = {0, 0, 1, 2, 7, 0x4E, 0x4F, 0x50};
    static const uint16_t Wait[] = {0, 0x100, 0x1FF, 0x3FF, 0x4FF, 0x5FF, 0x6FF, 0x7FF, 0x9FF};
    static const uint16_t Corner[] = {0, 1, 0x3F, 0x40, 0x7F, 0x80, 0x81, 0xBF, 0xC0, 0xFE, 0xFF};
    static const uint32_t Right[] = {0x5E0000, 0x600000, 0x620000, 0x9E0000, 0xA00000,
                                     0xA20000, 0xBE0000, 0xC00000, 0xC00000};
    static const uint32_t Left[] = {0x1220000, 0x1200000, 0x11E0000, 0xE20000, 0xE00000,
                                    0xDE0000,  0xC20000,  0xC00000,  0xC00000};
    static const uint32_t Near[] = {0, 0x2000, 0x8000, 0xE000, 0x10000, 0xFFFFE000, 0xFFFF0000};
    static const uint32_t Way[] = {0x05AD68, 0x05AD68, 0x05D692, 0x05E02A};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* special_step clears them */
        In[r] = 0;
    memset(mem + OBJECTS, 0, 20 * 0x20);
    wr16(EPISODE, 2);
    wr16(SPECIAL_ROUND, 0x13);
    wr16(DROP_BY, 0);
    wr16(PLAYERS_ON, dice(4));
    wr16(FADE_ON, dice(2));
    wr16(0x0F301C, dice(0x10000)); /* the next random number */
    wr16(SPECIAL_TIME, Time[dice(8)]);
    wr16(0x0F5CD4, 0);
    wr16(0x0F5C92, !dice(8));            /* one it looks at, to no end */
    for (uint32_t i = 0; i < 0x100; i++) /* its tiles keep the colours that are there */
        wr16(SCROLL2_RAM + 2 * i, dice(0x10000));

    uint32_t way = dice(4); /* what the beads do: twice on the arms, off them, or blowing up */
    bool ends = !dice(3), flies = way == 2;
    uint16_t leg = ends ? 0xD : dice(4) ? 2 + dice(11) : dice(14);
    uint16_t limit = rd16(0x01ACD6 + 2u * rd16(0x0F3010)); /* $1AC34 */
    wr16(SPECIAL_SHARE, dice(4));
    wr16(SPECIAL_HIT, ends ? 0xFFFF : Blow[dice(10)]);
    wr16(BOSS_ON, dice(40) ? 1 : 0);
    wr16(BOSS_BEATEN, way == 3 ? 2 : dice(ends && !flies ? 3 : 2));
    wr16(BOSS_ACTS, dice(8) ? 1 : 0);
    wr16(BOSS_TICKS, Ticks[dice(7)]);
    wr16(BOSS_CLOCK, Clock[dice(14)]);
    wr16(BOSS_MOVED, dice(0x12));
    wr16(PART_LIT, dice(3));
    wr16(0x0F5CCE, dice(2) ? limit - 3 + dice(4) : dice(limit));
    wr16(0x0F5F48, !dice(3)); /* struck */
    wr32(BOSS_X, dice(0x1000000));
    wr32(BOSS_Y, dice(2) ? 0xF00000 + dice(0x100000) : dice(0x1000000));

    wr16(BOSS_LEG, leg);
    wr16(BOSS_LEG_X, dice(0x100));
    wr16(BOSS_LEG_Y, dice(0x100));
    wr16(BOSS_STAYS, leg == 1 ? dice(2) * (0x4D + dice(4)) : dice(8) ? 1 : 0);
    wr32(SWING_AT, (uint32_t)Corner[dice(11)] << 16);
    if (dice(2))
        wr16(SWING_AT, dice(0x100));
    wr16(SWING_TO, dice(2) ? Corner[dice(11)] : (uint16_t)(rd16(SWING_AT) + dice(3) - 1) & 0xFF);
    wr16(SWING_BACKWARD, dice(2));
    wr32(SWING_SPEED, 0x10000);
    wr16(SWING_X, dice(0x100));
    wr16(SWING_Y, dice(0x100));
    wr16(0x0F5E6C, dice(4) ? 0xFFFF : 0);
    wr16(0x0F5E6E, 0x18);
    wr16(0x0F5E70, 0x20);

    bool level = !dice(4), out = dice(3);             /* they're all straight down, or out */
    wr16(0x0F5D3A, flies ? dice(16) != 0 : !dice(3)); /* they're to come off, and are off */
    wr16(0x0F5F50, flies ? dice(16) != 0 : !dice(4));
    wr16(0x0F5CD2, 1 + dice(2));
    wr16(0x0F5D4C, 1 + dice(2));
    wr16(0x0F5F4E, Wait[dice(9)]);
    wr16(0x0F5C72, dice(2) ? 0 : 1 + dice(4));
    wr16(0x0F5D42, dice(2));
    wr16(0x0F5EE0, dice(3));
    wr16(0x0F5EE2, dice(3));
    if (rd16(0x0F5D42) && dice(2))
        wr16(0x0F5EE0, 2), wr16(0x0F5EE2, 2);
    wr16(0x0F5D56, Lit[dice(8)]);
    wr16(0x0F5F52, dice(8) ? 0 : 1);
    wr16(0x0F5F4A, dice(2));
    wr16(0x0F5F4C, dice(2) ? 0xFFFF : 0);
    wr16(0x0F5EE4, dice(2) ? 8 * dice(12) - dice(2) : dice(2) ? 0x12A + dice(3) : dice(0x200));
    for (uint32_t n = 0; n < 10; n++) {
        wr32(0x0F5E7A + 8 * n, level ? 0xC00000 : Right[dice(9)]);
        wr32(0x0F5E7E + 8 * n, level ? 0xC00000 : Left[dice(9)]);
        wr16(0x0F5ECC + 2 * n, dice(2) ? 0xFFFF : 0);
        wr16(0x0F5D66 + 4 * n, dice(2) ? 0xFFFF : 0);
        wr16(0x0F5D68 + 4 * n, dice(2) ? 0xFFFF : 0);
        if (!n)
            continue;
        wr16(0x0F5EE4 + 2 * n, out || dice(2));
        for (uint32_t i = 0; i < 2; i++) { /* how far each reaches */
            uint32_t far = dice(3) ? 8 + 4 * n * dice(2) : dice(2) ? 0 : dice(0x40);
            wr32(0x0F5EF8 + 8 * n + 4 * i, (far << 16) + Near[dice(7)]);
        }
    }

    wr16(0x0F5D3C, dice(4) ? 1 : 0); /* a flight, on its way or about to turn */
    wr16(0x0F5C90, dice(8));
    wr16(0x0F5F76, dice(0x100));
    wr16(0x0F5F78, rd16(0x0F5F76) - 0x10);
    wr16(0x0F5F7A, 0x40 + dice(0x40));
    for (uint32_t i = 0; i < 10; i++) {
        uint16_t y = rd16(0x0F5CD2) == 2 ? rd16(0x0F5F7A) + dice(8) : 0xD8 + dice(8);
        wr32(0x0F5F7C + 4 * i, (dice(2) ? y : dice(0x100)) << 16 | dice(0x10000));
        wr32(0x0F5FA4 + 4 * i, dice(0x100) << 16 | dice(0x10000));
        wr32(0x0F5FCC + 4 * i, dice(0x100) << 16 | dice(0x10000));
    }
    uint16_t burst = dice(8) ? dice(0x30) : 0x2E + dice(2);
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t a = object(i), was = PART_SPRITES_WERE + 16 * i;
        wr16(a, dice(40) ? 1 + i : 0xFFFF);
        wr32(a + O_STEP, Way[way]);
        wr32(a + O_X, dice(0x100) << 16);
        wr32(a + O_Y, dice(0x100) << 16);
        if (way == 3) {
            wr16(a + O_N, dice(2) ? 0 : dice(0x20));
            wr16(a + O_CLOCK, dice(3));
            wr16(a + O_FRAME, dice(5));
            wr16(a + O_TICKS, burst);
        }
        wr16(was + HIT, Hit[dice(9)]);
        wr16(PART_SPRITES + 16 * i + X, dice(0x100));
        wr16(PART_SPRITES + 16 * i + Y, dice(0x100));
    }
    if (seed % 4 == 0) { /* its end instead: each of the stages at each tick, over the three */
        memset(mem + OBJECTS, 0, 20 * 0x20);
        wr16(SPECIAL_HIT, 0xFFFF);
        wr16(BOSS_ON, 1);
        wr16(BOSS_ACTS, 1);
        wr16(BOSS_LEG, 0xD);
        wr16(BOSS_STAYS, 1);
        wr16(BOSS_BEATEN, 3 + seed / 4 % 8);
        wr16(BOSS_CLOCK, 3 * (seed / 32 % 45));
        wr16(BOSS_TICKS, seed / 128 % 2 ? 0x3840 : 0x100);
        for (uint32_t p = 0; p < 2; p++)
            wr16(PLAYER_SPRITES + 16 * p + TILE, dice(2) ? 0x42 : 0);
    }
}

static bool test_brain(void) { return test_last_boss("brain", setup_brain); }

/* The last one in any state, in either episode: its orbs on their way in, bouncing off the walls,
   parting and struck, then lining up, spiralling in, waiting and breaking up. */
static void setup_orbs(uint32_t seed)
{
    static const uint16_t On[] = {0, 1, 0x4F, 0x50, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    static const uint32_t Step[] = {0x058E0A, 0x058E0A, 0x059394, 0x059436,
                                    0x05958E, 0x059708, 0x059820};
    static const uint16_t Hit[] = {0, 0, 0, 0, 0x8021, 0x8021, 0x8041, 0x8061};
    static const uint16_t Wide[] = {6, 7, 8, 9, 0xF6, 0xF7, 0xF8, 0xF9};
    static const uint16_t High[] = {0x16, 0x17, 0x18, 0x19, 0xD6, 0xD7, 0xD8, 0xD9};
    static const uint16_t Middle[] = {0x7F, 0x80, 0x80, 0x81};
    static const uint16_t Angle[] = {0, 1, 0x40, 0x7F, 0x80, 0x81, 0xC0, 0xFF};
    static const uint16_t Way[] = {0, 1, 0x10, 0x11};
    setup_objects(seed);
    for (int r = 0; r < 8; r++) /* special_step clears them */
        In[r] = 0;
    memset(mem + OBJECTS, 0, 20 * 0x20);
    wr16(SPECIAL_ROUND, 0x14);
    wr16(DROP_BY, 0);
    wr16(BOSS_ON, On[dice(8)]);
    wr16(ROCK_HIT, dice(2)); /* the one before's, for one that isn't looked at */
    uint16_t parted = dice(4), limit = rd16(0x01ACDE + 2u * rd16(0x0F3010)); /* $1AC68 */
    wr16(0x0F5E5A, parted);
    wr16(0x0F5CCC, dice(2) ? limit - dice(5) : dice(limit)); /* the blows it's had */
    for (uint32_t p = 0; p < 2; p++)
        wr16(PLAYER_SPRITES + 16 * p + TILE, dice(2) ? 0x42 : 0);
    uint32_t all = Step[dice(7)];
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t a = object(i), step = dice(8) ? all : Step[dice(7)];
        wr16(0x0F5E5C + 2 * i, dice(2) ? 0 : dice(0x31)); /* stuck, and blinking */
        wr16(0x0F5E64 + 2 * i, dice(2) ? 0 : dice(0x21));
        wr16(SPRITES_WERE + 16 * i + HIT, Hit[dice(8)]);
        if (step == 0x058E0A && i > parted)
            continue;
        wr16(a, dice(8) ? 1 + i : 0xFFFF);
        wr32(a + O_STEP, step);
        wr32(a + O_X, dice(0x100) << 16 | dice(0x10000));
        wr32(a + O_Y, dice(0x100) << 16 | dice(0x10000));
        wr32(a + O_DX, dice(2) ? 0x10000 : 0u - 0x10000);
        wr32(a + O_DY, dice(2) ? 0x28000 : 0u - 0x28000);
        wr16(a + O_N, dice(0x1A));
        wr16(a + O_CLOCK, dice(3));
        wr16(a + O_FRAME, dice(6));
        wr16(a + O_TICKS, dice(12));
        wr16(a + O_WHO, dice(2) ? 0 : dice(0x21));
        if (step == 0x058E0A) {
            if (dice(2))
                wr16(a + O_X, Wide[dice(8)]);
            if (dice(2))
                wr16(a + O_Y, High[dice(8)]);
        } else if (step == 0x059394 || step == 0x059436) {
            if (dice(2))
                wr16(a + O_X, Middle[dice(4)]);
            if (dice(2))
                wr16(a + O_Y, Middle[dice(4)]);
            wr16(a + O_WHO, Way[dice(4)]);
        } else if (step == 0x05958E) {
            wr16(a + O_N, dice(2) ? Angle[dice(8)] : dice(0x100));
            wr32(a + O_DX, dice(3) ? dice(0x780000) : dice(0x10000));
            wr32(a + O_DY, dice(0x80000));
        } else if (step == 0x059708) {
            wr32(a + O_X, dice(16) ? 0x800000 : 0x810000);
            wr32(a + O_Y, 0x800000);
        } else
            wr16(a + O_TICKS, dice(0xF2));
    }
}

static bool test_orbs(void) { return test_last_boss("orbs", setup_orbs); }

/* How many frames are in a list, up to the word that ends or turns it. */
static uint16_t frame_count(uint32_t frames)
{
    uint16_t n = 0;
    while (rd16(frames + 2u * n) && rd16(frames + 2u * n) < 0xFFFC)
        n++;
    return n;
}

/* What the ladders can have touched of an enemy: nothing, or some of its three boxes. */
static uint32_t some_ladder(void) { return dice(3) ? 0x80510000u | (uint32_t)dice(8) << 13 : 0; }

/* A round under way with up to five enemies of its own, doing anything, their shots,
   and two players for them to go by. */
static void setup_enemies(uint32_t seed)
{
    static const uint16_t Doing[] = {1,  1,  2,  2,  3,  4,  5,    5,    6,    7,
                                     10, 11, 12, 13, 15, 17, 0x12, 0x13, 0x14, 1};
    static const uint16_t RodDoing[] = {7, 8, 8, 8, 9, 0};
    static const uint16_t RodX[] = {0x60, 0x90, 0xFF, 0x100, 0x110, 0xFFF0, 0xFFFF, 0};
    static const uint16_t Thrown[] = {0, 0x3C, 0x3E, 0x40, 0x7E, 0x80, 0xBC, 0xC0, 0xFC};
    static const uint16_t Seconds[] = {0, 0x3C, 0x3D, 0x4B, 0x4C, 0x100};
    static const uint16_t Tens[] = {0, 7, 8, 0x11, 0x12, 0x15, 0x16, 0x23, 0x24, 0x25, 0x30};
    static const uint16_t Plan[] = {0x41, 0x43, 0x45, 0x45, 0x47, 0x47, 0x48, 0x4A, 0x4B};
    static const uint32_t Hits[] = {0x80210000, 0x80410000};
    Dice = 0x9E3779B9u * (seed + 1);
    /* rounds of the kinds that shoot each their own way, and with doors: 0 for either episode */
    static const uint8_t Round[][2] = {{1, 4},  {1, 7},  {1, 12}, {1, 14}, {1, 24}, {2, 5},
                                       {2, 7},  {2, 12}, {2, 14}, {2, 23}, {2, 27}, {2, 29},
                                       {2, 31}, {0, 15}, {0, 17}, {0, 20}};
    uint32_t pick = dice(2) ? dice(16) : 16;
    uint16_t round = pick < 16 ? Round[pick][1] : 1 + dice(31);
    uint16_t episode = pick < 16 && Round[pick][0] ? Round[pick][0] : 1 + dice(2);
    setup_round(episode, round);
    setup_ground();
    uint32_t list = rd32((episode == 1 ? 0x041B3C : 0x041BBC) + 4u * round);
    uint32_t doors = rd32((episode == 1 ? 0x017628 : 0x0176F0) + 4u * round);
    uint16_t left = rd16(list);
    if (left > 5)
        left = 5;
    memset(mem + ENEMIES, 0, 10 * 0xA0);
    memset(mem + ENEMY_SPRITES, 0, 0x100);
    wr16(0x0F301C, dice(0x10000)); /* or every layout has the same next random numbers */
    wr16(SPECIAL_ROUND, 0);
    wr16(ENEMY_COUNT, 5);
    wr16(ENEMIES_LEFT, left ? left : 1);
    wr16(0x0F48AE, dice(6));
    wr16(0x0F48B0, dice(6) ? 0 : dice(2) ? 1 : 0xFFFF);
    wr16(0x0F48B2, dice(4) ? 0 : 1);
    wr16(0x0F48B4, dice(4));
    wr16(0x0F48B6, dice(4));
    wr16(0x0F3010, dice(4));
    wr16(0x0F306C, Seconds[dice(6)]);
    wr16(0x0F3070, Tens[dice(11)]);
    wr16(0x0F3072, dice(8) ? 0 : 1);
    wr16(PLAYERS_ON, 1 + dice(3));
    wr16(GAME_ACTIVE, dice(4) ? 0xFFFF : 0);
    wr32(0x0F4224, some_score());
    wr32(0x0F4228, some_score());
    for (uint32_t p = 0; p < 2; p++) {
        uint32_t a = 0x0F4124 + 0x80 * p, rod = 0x0F8010 + 0x40 * p;
        memset(mem + a, 0, 0x80);
        wr16(a + 10, dice(0x100));
        wr16(a + 12, dice(0x100));
        wr16(a + 0x14, dice(4) ? 1 : 0);
        wr16(a + 8, dice(2) ? 0x40 : 0);
        wr16(a + 0x16, dice(4));
        wr16(a + 0x26, dice(16));
        wr16(a + 0x28, RodDoing[dice(6)]);
        wr16(a + 0x30, 3 + dice(5));
        for (uint32_t s = rod; s < rod + 0x40; s += 0x10) { /* the rod's four sprites */
            wr16(s + 8, dice(2) ? 0x40 : 0);
            wr16(s + 10, RodX[dice(8)]);
            wr16(s + 12, 0x60 + dice(0x40));
            wr16(s + 14, dice(8) ? 0x42 : 0);
        }
    }
    for (uint32_t i = 0; i < 5; i++) { /* the shots */
        uint32_t shot = 0x0F48C2 + 34 * i, s = 0x0F8210 + 16 * i;
        static const uint16_t Kind[] = {1,      1,    0x8001, 6,    7,    7,    0x8007,
                                        0x8007, 0x10, 0x10,   0x11, 0x11, 0x14, 0x14,
                                        0x15,   0x16, 0x16,   0x16, 0x17, 0,    0};
        static const uint16_t Angle[] = {0,    0x23, 0x24, 0x33, 0x34, 0x3F, 0x40,
                                         0x57, 0x58, 0x7C, 0x7F, 0x80, 0x84, 0xC0};
        static const uint16_t Over[] = {0, 0x1D, 0x1E, 0x1E, 0xFFFF};
        static const uint16_t Edge[] = {0xFFF0, 0xFFF1, 0xFF, 0x100};
        for (uint32_t w = 0; w < 34; w += 2)
            wr16(shot + w, 0);
        wr16(shot, Kind[dice(21)]);
        if (rd16(shot) == 0x11 || rd16(shot) == 0x14) /* a row of three, each slot after the last */
            s = 0x0F8210 + 48 * i;
        bool cross = rd16(shot) == 0x16; /* four that go out from where they started */
        if (cross)
            s = 0x0F8210 + 64 * i;
        wr16(shot + 2, dice(5)); /* the longest list has four */
        wr32(shot + 4, (dice(2) ? 0xC000u : 0) + dice(0x1000));
        wr32(shot + 8, dice(2) ? 0 : dice(0x10000));
        wr32(shot + 12, dice(2) ? 0 : dice(0x10000));
        wr16(shot + 16, Angle[dice(14)]);
        wr16(shot + 20, Over[dice(5)]);
        wr32(shot + 22, s);
        wr16(s, dice(8) ? 0x8061 : 0);
        wr32(s + 4, 0x02082A);
        wr16(s + 8, dice(2) ? 0x40 : 0);
        wr16(s + 10, dice(4) ? dice(0x100) : Edge[dice(4)]);
        wr16(s + 12, dice(4) ? dice(0x100) : Edge[dice(4)]);
        wr16(s + 14, 0x7D9);
        if (cross) {
            static const uint16_t Far[] = {0x48, 0x49, 0x5B, 0x5C};
            uint16_t x = 0x60 + dice(0x40), y = 0x60 + dice(0x40);
            wr16(shot + 20, dice(2));
            wr16(shot + 28, dice(3) ? 0 : 1);
            wr16(shot + 30, x);
            wr16(shot + 32, y);
            for (uint32_t n = 0; n < 4; n++) {
                wr16(s + 16 * n, dice(20) ? 0x8061 : 0);
                wr16(s + 16 * n + 8, dice(2) ? 0x40 : 0);
            }
            wr16(s + 10, dice(4) ? x + dice(0x30) - 0x18 : x + Far[dice(4)]);
            wr16(s + 12, y - (dice(2) ? dice(0x40) : Far[dice(4)]));
        }
    }
    for (uint32_t e = 0; e < 5; e++) {
        uint32_t a = ENEMIES + 0xA0 * e, s = ENEMY_SPRITES + 16 * e;
        uint32_t late = episode == 1 ? 0x04681A : 0x046836;
        uint32_t own = e < left ? rd32(list + 2 + 4 * e) : late;
        uint32_t rec = dice(8) ? own : dice(2) ? 0x0467FE : late;
        uint16_t doing = dice(4) ? Doing[dice(20)] : 5;
        if (doing == 5 && rd32(rd32(rec + 8) + 8 * 6 + 4) == 0x0165D2 && dice(2))
            doing = 6; /* kind $16 throws in both */
        if (!dice(20))
            continue; /* never there */
        wr16(s, 0x8061);
        wr16(s + 8, (uint16_t)(dice(16) | (dice(2) ? 0x40 : 0)));
        wr16(s + 10, dice(3) ? 0x10 + dice(0xE0) : dice(0x18));
        wr16(s + 12, dice(3) ? 0x20 + dice(0xB0) : (uint16_t)(0xC8 + dice(0x20)));
        wr16(s + 14, dice(16) ? 0x2D7 : 0);
        if (doors && dice(2))
            wr32(s + 10, rd32(doors + 2 + 4u * dice(4)));
        for (uint32_t w = 0; w < 16; w += 2)
            wr16(a + w, rd16(s + w));
        wr32(a + 0x10, s);
        wr32(a + 0x14, rec);
        wr32(a + 0x18, own);
        wr16(a + 0x1C, dice(6) ? 1 : dice(2) ? 0 : 0xFFFF);
        wr16(a + 0x1E, dice(12) ? 1 : 0);
        wr16(a + 0x20, rd16(rec + 20));
        wr16(a + 0x26, 1 + dice(2));
        /* what it's after: near, right here, or anywhere */
        wr16(a + 0x28,
             dice(3) ? (uint16_t)(rd16(a + 10) + dice(0x80) - 0x40) & 0xFF : rd16(a + 10));
        wr16(a + 0x2A, dice(2) ? rd16(a + 12) : dice(0x100));
        wr16(a + 0x2C, Plan[dice(9)]);
        wr16(a + 0x2E, dice(3) ? dice(0x40) : 0);
        wr16(a + 0x30, rd16(rec + 22));
        wr32(a + 0x32, 0x51EB + dice(0x10000));
        wr16(a + 0x36, rd16(rec + 24));
        wr32(a + 0x38, 0x51EB + dice(0x10000));
        wr32(a + 0x3C, dice(2) ? 0x10000 : 0x147A);
        wr32(a + 0x40, 0x147A);
        wr16(a + 0x44, dice(2) ? rd16(rec + 26) : 0);
        wr32(a + 0x46, dice(0x10000));
        wr32(a + 0x4A, dice(0x10000));
        wr16(a + 0x4E, dice(4) ? dice(16) : (uint16_t)(0x10 << dice(2)));
        wr16(a + 0x50, dice(16));
        wr16(a + 0x52, doing);
        wr16(a + 0x54, dice(4) ? doing : 1);
        wr32(a + 0x56, dice(0x10000));
        uint16_t frames = frame_count(rd32(rd32(rec + 8) + 8u * doing) + 4);
        wr16(a + 0x5A, dice(frames + 1u));
        wr16(a + 0x5C, dice(2));
        wr16(a + 0x5E, dice(3) ? dice(2) : 2);
        wr16(a + 0x68, dice(4) ? doing : 0xD);
        wr16(a + 0x6A, rd16(s + 8));
        wr32(a + 0x6C, some_ladder());
        wr16(a + 0x70, dice(12) ? 0 : 0x8011);
        wr16(a + 0x74, dice(12) ? 0 : (uint16_t)(Hits[dice(2)] >> 16));
        wr32(a + 0x78, dice(6) ? 0 : Hits[dice(2)]);
        for (uint32_t on = 0x80; on < 0x8C; on += 4)
            wr16(a + on, dice(16) ? 0 : 0x8011);
        wr16(a + 0x8E, (uint16_t)((dice(3) ? 0 : 0x8000) | 0x100 * dice(4) | dice(4)));
        wr16(a + 0x92, dice(12) ? 0 : dice(2) ? 1 : 0xFFFF);
        wr16(a + 0x94, Thrown[dice(9)]);
        wr32(a + 0x96, dice(3) ? 0 : 0x0F48C2 + 34u * dice(5));
        uint32_t does = rd32(rec + 8) + 4; /* what each thing it can be doing has for a frame */
        uint32_t shoots = rd32(does + 8 * (doing == 6 ? 6 : 5));
        bool parts = rd32(does + 8) == 0x016852, flies = shoots == 0x015820;
        bool throws = shoots == 0x014DF8 || shoots == 0x014FAC || shoots == 0x0154F8 ||
                      shoots == 0x015CA4 || shoots == 0x015EC4 || shoots == 0x015AEA ||
                      shoots == 0x016128 || shoots == 0x016486 || shoots == 0x0165D2;
        uint16_t at = shoots == 0x014FAC ? 9 : shoots == 0x015CA4 ? 12 : 8;
        if (parts)
            wr32(a + E_SHOT, dice(4) ? PART_SPRITES + 0x40 * e : 0);
        wr16(a + E_PARTS, 1 + dice(4));
        wr16(a + 0x9C, dice(3) ? 0 : 1);
        if ((doing == 5 || (doing == 6 && throws)) &&
            dice(2)) { /* shooting: at the frame it throws at, or waits at */
            bool now = dice(2);
            wr16(a + 0x54, doing);
            wr32(a + 0x3C, 0x10000);
            wr16(a + 0x5A, now ? at : frames);
            wr32(a + 0x5C, 0x10000);
            if (!parts)
                wr32(a + E_SHOT,
                     (throws && now) || (flies && dice(4)) ? 0 : 0x0F48C2 + 34u * dice(5));
            if (throws && now && dice(4)) /* into a free slot */
                wr16(0x0F48C2 + 34u * dice(5), 0);
            wr32(a + 0x6C, 0);
            wr32(a + 0x78, 0);
            wr16(a + 0x80, 0x8011); /* on a riser, so that it goes on */
            continue;
        }
        if (rd16(a + 0x5C) && !dice(4)) /* one that's to be seen through, at its end */
            wr16(a + 0x5E, 1);
    }
}

/* A tick of the enemies in many layouts, and then a few more. */
static bool test_enemies(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 4000 && ok; seed++) {
        setup_enemies(seed);
        In[1] &= 0xFFFF; /* as the objects leave it */
        for (int t = 0; t < 3 && ok; t++) {
            snprintf(name, sizeof name, "enemies_step, layout %d, tick %d", (int)seed, t);
            In[13] = WORK_RAM;
            ok &= run(name, 0x012FDC, enemies_step, 1 << 7, false);
        }
    }
    return ok;
}

/* A tick of the demo with nothing under way and no player, object or enemy
   in, so that nothing is there to touch. */
static void setup_demo(void)
{
    wr16(0x0F0D5E, 0);
    wr16(0x0F0D72, 1);
    wr16(ROUND, 1);
    wr16(0x0F6328, 0);
    wr32(0x0F4120, 0x0F9000);
    wr16(0x0F4106, 0xFFFF);
    wr16(0x0F410A, 0);
    memset(mem + 0x0F4124, 0, 0x130);               /* the players, and whose turn it is */
    memset(mem + 0x0F426A, 0, 0x0F496C - 0x0F426A); /* the enemies and their shots */
    wr16(ENEMIES_LEFT, 1);
    wr16(0x0F306C, 0);                              /* and no late ones */
    memset(mem + 0x0F5652, 0, 0x0F6062 - 0x0F5652); /* the objects */
    wr32(0x0F6064, 0xFFFFFFFF);                     /* and no flowers */
    wr16(0x0F3050, 0);
    for (uint32_t a = 0x0F51A2; a < 0x0F528E; a += 2)
        wr16(a, 0);
}

/* The demo: its first tick, with the round's setup, for each episode's three, and a
   later one. */
static bool test_demo(void)
{
    bool ok = true;
    for (uint16_t episode = 1; episode < 3; episode++)
        for (uint16_t demo = 0; demo < 3; demo++)
            for (int k = 0; k < 5; k++) {
                /* a start; then no free play with each text, and free play */
                static const uint16_t Ticks[] = {0, 0x3E0, 0x3F0, 0x3F0, 0x3E8};
                setup_round(episode, 1);
                setup_demo();
                wr16(IO_DSW, k == 4 ? 0xB8FF : 0xBFFF);
                wr16(0x0F0D72, k == 3 ? 2 : 1);
                wr16(0x0F2FE8, Ticks[k]);
                wr16(0x0F2FEA, demo);
                wr16(GAME_ACTIVE, 0);
                Board = board_frame;
                char name[64];
                snprintf(name, sizeof name, "attract_demo, episode %d, demo %d, case %d", episode,
                         demo, k);
                ok &= run(name, 0x002C58, attract_demo, ALL_REGS, false);
            }
    return ok;
}

/* The two best scores onto the table, or not: either first, alike, off its end, and
   level with others there, whose round tells. */
static bool test_hiscore_place(void)
{
    bool ok = true;
    for (uint32_t seed = 0; seed < 1000; seed++) {
        setup_attract();
        Dice = 0x9E3779B9u * (seed + 1);
        uint32_t top = dice(4) ? 0x5000 : 0x90000000; /* a negative one, too */
        for (uint32_t i = 0; i < 25; i++) {
            wr32(HISCORE_TABLE + 22 * i, top - 0x10 * (i / 2));
            wr16(HISCORE_TABLE + 22 * i + 20, (uint16_t)(20 - i % 2));
        }
        for (uint32_t p = 0; p < 2; p++) {
            wr32(0x0F632E + 4 * p, dice(8) ? top + 0x20 - 8u * dice(30) : 0);
            wr16(0x0F6336 + 2 * p, 18 + dice(5));
        }
        if (!dice(4))
            wr32(0x0F6332, rd32(0x0F632E));
        wr16(0x0F6324, 1);
        wr16(0x0F6328, 0);
        wr32(0x0F4224, 0);
        wr32(0x0F4228, 0);
        ok &= run("hiscore_check, placing", 0x01F830, hiscore_check, 1 << 7, false);
    }
    return ok;
}

/* What a game has besides the round's own routines: the text over it and what clears
   its sprites. */
static bool test_session_leaves(void)
{
    bool ok = true;
    setup();
    ok &= run("round_sprites_clear", 0x007FAE, round_sprites_clear, 0, false);
    setup();
    ok &= run("enemies_clear", 0x012F84, enemies_clear, 0, false);
    setup();
    ok &= run("objects_other", 0x04E25E, objects_other, 0, false);
    /* the code for the other episode, right and wrong, from each of its steps */
    for (uint16_t episode = 1; episode < 3; episode++)
        for (uint16_t step = 0; step < 3; step++)
            for (int k = 0; k < 3; k++) {
                setup_attract();
                wr16(EPISODE_SELECT, episode);
                wr16(0x0F3018, step);
                uint16_t right = rd16((episode == 1 ? 0x002B84u : 0x002B7Eu) + 2u * step);
                wr16(0x0F0002, k == 1 ? right : 0);
                wr16(0x0F0008, k == 2 ? 0x80 : 0);
                ok &= run("episode_select", 0x0029D2, episode_select, 1 | 1 << 8, false);
            }
    return ok;
}

/* A game's scenes, each from the original's address for it, up to one of StopAt or to its end. */
static uint32_t SessionAt, StopAt[4];
static int64_t BlockBefore; /* the port's clock at its last block */
static int StopVisit, FramesOf[2];
static struct {
    int frame;
    uint32_t a;
    uint16_t v;
} Poke; /* a word that changes at the nth frame, as an input would */

static void port_session(void) { game_session(SessionAt); }

/* Every frame comes as it's waited for, with what vblank would have done in the end:
   the palette's banks loaded, its fades and blinks over, at every third, and the last
   command echoed. */
static bool board_session(bool port, uint32_t at)
{
    uint8_t *m = side(port);
    if (at == 0x00072E) {
        static const uint32_t Bank[] = {0x0F496C, 0x0F4972, 0x0F4978, 0x0F497E};
        for (int i = 0; i < 4; i++)
            memset(m + Bank[i], 0, 2);
        m[VBLANK_FLAG] = 0xFF;
        memcpy(m + 0x080008, m + VREG_SOUND_LATCH, 2);
        if (++FramesOf[port] == Poke.frame)
            m[Poke.a] = (uint8_t)(Poke.v >> 8), m[Poke.a + 1] = (uint8_t)Poke.v;
        if (FramesOf[port] % 3 == 0)
            memset(m + FADE_ON, 0, 2), memset(m + FADE_OUT, 0, 2), memset(m + BLINK_ON, 0, 2);
    }
    for (int i = 0; i < 4; i++)
        if (at == StopAt[i] && ++Visits[port] == StopVisit) {
            if (port) /* it has charged the block already, and the original hasn't */
                Clock = BlockBefore;
            return true;
        }
    if (port)
        BlockBefore = Clock;
    return false;
}

static void session_stops(uint32_t a, uint32_t b, uint32_t c, uint32_t d, int visit)
{
    /* no address is 1 */
    StopAt[0] = a, StopAt[1] = b ? b : 1, StopAt[2] = c ? c : 1, StopAt[3] = d ? d : 1;
    StopVisit = visit;
    Poke.frame = 0;
}

static bool session_case(const char *name, uint32_t at)
{
    SessionAt = at;
    FramesOf[0] = FramesOf[1] = 0;
    Board = board_session;
    In[13] = WORK_RAM;
    return run(name, at, port_session, ALL_REGS, false);
}

/* Round 1 of each episode under way, as the start screen leads to it. */
static uint8_t InRound[2][MEM_SIZE];

static void setup_in_round(uint32_t seed)
{
    memcpy(mem, InRound[seed & 1], MEM_SIZE);
    wr16(SYSTEM_HELD, 0); /* the START it began with */
    Board = NULL;
    Dice = 0x9E3779B9u * (seed + 1);
}

/* The start screen to round 1, in the default episode and in the other, for each
   player; the story is skipped with the button. */
static bool test_session_start(void)
{
    bool ok = true;
    char name[64];
    for (int k = 8; k--;) {
        uint16_t episode = 1 + (k & 1), select = k & 2 ? 3 - episode : episode;
        setup_attract();
        memset(mem + WORK_RAM + 0x10, 0, 0x7000);
        wr16(0x0F0D7A, 1);
        hiscore_init();
        wr16(IO_DSW, 0xBFFF);
        wr16(EPISODE, episode);
        wr16(EPISODE_SELECT, select);
        wr32(0x0F0000, 0);
        wr32(0x0F0004, 0);
        wr32(0x0F0008, 0);
        wr16(SYSTEM_HELD, 0);
        wr16(IO_P1, 0xFFEF);
        wr16(CREDITS, k & 1 ? 0x10 : 0x12);
        wr16(GAME_ACTIVE, 0xFFFF);
        wr16(SOUND_REQUEST, 0x600);
        /* what the start clears */
        for (uint32_t a = 0x0F60A4; a < 0x0F60AC; a += 2)
            wr16(a, 0x5555);
        for (uint32_t a = 0x0F4224; a < 0x0F4230; a += 2)
            wr16(a, 0x5555);
        for (uint32_t a = HISCORE_BEST; a < 0x0F633A; a += 2)
            wr16(a, 0x5555);
        wr16(0x0F3066, 0x5555);
        session_stops(0x004382, 0, 0, 0, 1);
        Poke.frame = 11, Poke.a = SYSTEM_HELD, Poke.v = k & 4 ? 2 : 1;
        snprintf(name, sizeof name, "game_session, episode %d, chosen %d, player %d", episode,
                 select, k & 4 ? 2 : 1);
        ok &= session_case(name, 0x003D06);
        if (k < 2)
            memcpy(InRound[k], mem, MEM_SIZE);
    }
    return ok;
}

/* Every round's start, with one player or two, and its music on already or not. */
static bool test_session_rounds(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 62; k++) {
        uint16_t round = (uint16_t)(k / 2), music = 0;
        for (int on = 0; on < 2; on++) {
            setup_in_round(k);
            wr16(ROUND, round);
            wr16(ROUND_BCD, (uint16_t)(round / 10 << 4 | round % 10));
            if (on) {
                player2_init();
                wr16(SOUND_MUSIC, music);
            }
            session_stops(0x004382, 0, 0, 0, 1);
            snprintf(name, sizeof name, "game_session, episode %d, round %d, music %d",
                     (int)(k & 1) + 1, round + 1, on);
            ok &= session_case(name, 0x004166);
            music = rd16(SOUND_MUSIC);
        }
    }
    return ok;
}

/* A tick of a round and where it leads, with the clock anywhere near what it does
   something at, and the players there, dancing, done or out. */
static bool test_session_tick(void)
{
    static const uint16_t Seconds[] = {10, 54, 55, 58, 59, 60, 61, 98};
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 600; seed++) {
        setup_in_round(seed);
        if (dice(2))
            player2_init();
        uint16_t s = Seconds[dice(8)];
        wr16(ROUND_SECONDS, s);
        wr16(ROUND_SECONDS_BCD, (uint16_t)((s + 1) / 10 << 4 | (s + 1) % 10));
        wr16(ROUND_TICKS, dice(2) ? 59 : 5);
        wr16(0x0F307A, s + dice(2));
        for (uint32_t p = 0; p < 2; p++)
            if (!dice(4))
                wr16(player(p) + P_CLEARED, 0x8078);
        if (!dice(4))
            wr16(PLAYERS_DONE, dice(4));
        if (!dice(8))
            wr16(PLAYERS_ON, 0);
        wr16(FLOWERS_DONE, dice(4) ? 0 : 1);
        wr16(LATE_ENEMIES, dice(4) ? 0 : 1);
        for (uint32_t p = 0; p < 2; p++)
            if (!dice(3))
                wr16(player(p) + P_LIVES, 0), wr16(player(p) + P_IN, 0);
        session_stops(0x004382, 0x005398, 0x0044D2, 0x007514, 2);
        snprintf(name, sizeof name, "game_session, tick %d", (int)seed);
        ok &= session_case(name, 0x004382);
    }
    return ok;
}

/* The end of each round, by the scores, the special rounds there have been, and whether
   the episode was chosen with the code: through a scene of the story, which the button
   hurries along, and into a special round or the next one. */
static bool test_session_next(void)
{
    static const uint32_t Score[] = {0, 0x29999, 0x30000, 0x40000, 0x60000, 0x80000};
    bool ok = true;
    char name[80];
    for (uint32_t k = 0; k < 2 * 31 * 6 * 3 && ok; k++) {
        uint16_t round = 1 + k / 2 % 31;
        uint32_t score = Score[k / 62 % 6], kind = k / 372;
        setup_in_round(k);
        if (kind)
            player2_init();
        if (kind == 1)
            player1_clear();
        wr16(ROUND, round);
        wr32(kind == 1 ? P2_SCORE : P1_SCORE, score);
        wr16(0x0F3066, kind == 2 ? 0xE : 0);
        wr16(0x0F3044, kind == 1);
        wr16(FADE_ON, kind == 0);
        session_stops(0x004166, 0x004E2C, 0, 0, 1);
        snprintf(name, sizeof name, "game_session, episode %d, round %d over, score $%X, kind %d",
                 (int)(k & 1) + 1, round, score, (int)kind);
        ok &= session_case(name, 0x0044D2);
    }
    return ok;
}

/* A tick of each special round, and its end: the bonus for a boss or for the story, and
   the round it came after put back. Past round 31 that leads to an ending, or to what comes after
   it once the episode was chosen with the code: a scene, then the last special round, then the last
   scene. */
static bool test_session_special(void)
{
    static const uint16_t Special[2][5] = {{1, 2, 3, 7, 0x14}, {0x10, 0x11, 0x12, 0x13, 0x14}};
    static const uint16_t Time[] = {0xFFFF, 0, 1, 5};
    static const uint32_t Points[] = {0, 0x99999, 0x890000, 0x987654, 0x99990000};
    static const struct {
        uint16_t was, other; /* the round, and whether the code was used */
    } Ending[] = {{31, 0}, {32, 1}, {34, 1}};
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 2 * 5 * 4 * 6; k++) {
        uint32_t episode = k & 1, how = k / 40; /* 0 on, 1 all out, 2 over, 3-5 the endings */
        uint16_t special = Special[episode][k / 2 % 5], time = Time[k / 10 % 4];
        setup_in_round(k);
        bool two = dice(2);
        if (two)
            player2_init();
        for (uint32_t p = 0; p < 2; p++) {
            wr32(P1_SCORE + 4 * p, Points[dice(5)]);
            if (how == 1 || (!how && !p && two)) /* or player 2 goes on alone */
                wr16(player(p) + P_LIVES, 0), wr16(player(p) + P_IN, 0);
        }
        wr16(GAME_ACTIVE, dice(4) ? 0xFFFF : 0);
        wr16(SPECIAL_ROUND, special);
        wr16(ROUND, (uint16_t)-special);
        wr16(0x0F3068, time);
        wr16(0x0F3052, how >= 2);
        wr16(0x0F304C, how >= 3 ? Ending[how - 3].was : 9);
        wr16(0x0F3044, how >= 3 && Ending[how - 3].other);
        for (uint32_t i = 0; i < 12; i += 2) /* what's put back, the maps' places first */
            wr16(0x0F407E + i, 0x40 + (uint16_t)i);
        wr32(0x0F2FF6, SCROLL1_RAM);
        wr32(0x0F2FFA, SCROLL1_RAM + 0x10);
        wr32(0x0F3002, SCROLL2_RAM);
        wr32(0x0F300A, SCROLL3_RAM);
        session_stops(how >= 2 ? 0x004166
                      : how    ? 1
                               : 0x004E2C,
                      0x007514, how >= 3 ? 0x0046EC : 0, 0, how ? 1 : 2);
        if (how == 2) /* a fade out that the second wait has to see through */
            Poke.frame = 64, Poke.a = FADE_OUT, Poke.v = 1;
        snprintf(name, sizeof name, "game_session, special round $%X, time $%X, way %d", special,
                 time, (int)how);
        ok &= session_case(name, 0x004E2C);
    }
    for (uint32_t episode = 0; episode < 2; episode++) {
        setup_in_round(episode);
        wr16(ROUND, 34);
        session_stops(0x004E2C, 0, 0, 0, 1);
        ok &= session_case("game_session, the last special round", 0x0047E0);
    }
    return ok;
}

/* Each episode's ending, with the button left alone or hurrying it along: it's the end of the game,
   or leads on to the last special round. And the last scene after that, with the staff roll. */
static bool test_session_ending(void)
{
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 2 * 2 * 3; k++) {
        uint32_t way = k / 4; /* 0 the end, 1 on, 2 the last scene */
        setup_in_round(k);
        wr16(ROUND, way < 2 ? 32 : 35);
        wr16(0x0F3044, way > 0);
        wr16(IO_P1, k & 2 ? 0xFFEF : 0xFFFF);
        wr32(HISCORE_BEST, 0);
        wr32(HISCORE_BEST + 4, 0);
        wr32(P1_SCORE, 0x100);
        wr32(P2_SCORE, 0x100);
        session_stops(0x004166, 0x0047E0, 0, 0, 1);
        snprintf(name, sizeof name, "game_session, episode %d's ending, way %d, button %d",
                 (int)(k & 1) + 1, (int)way, (int)(k >> 1 & 1));
        ok &= session_case(name, 0x004506);
    }
    return ok;
}

/* The last flower picked: the enemies turned, the time that lasts, and each way out of
   it, in the first of its two loops and in the second. */
static bool test_session_flowers(void)
{
    static const struct {
        uint32_t at, extra; /* and the bonus it leads to */
        int frame;          /* when a player's letters are all there, their lives gone... */
        uint8_t p, what;    /* 1 letters, 2 lives, 3 the round over; 4 the enemies already turned */
    } Case[] = {
        {0x005398, 0, 0, 0, 0},         {0x005398, 0x005818, 90, 0, 1},
        {0x005398, 0x006694, 90, 1, 1}, {0x00550A, 0, 0, 0, 0},
        {0x00550A, 0x005818, 61, 0, 1}, {0x00550A, 0x006694, 61, 1, 1},
        {0x00550A, 0x006694, 5, 1, 1},  {0x00550A, 0, 5, 0, 2},
        {0x00550A, 0, 6, 0, 3},         {0x005398, 0, 0, 0, 4},
    };
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 2 * 10 * 2; k++) {
        int c = (int)(k / 2 % 10), both = k >= 20 || Case[c].p;
        setup_in_round(k);
        if (both)
            player2_init();
        bool turned = Case[c].at == 0x00550A || Case[c].what == 4;
        wr16(FLOWERS_DONE, turned ? 0xFFFF : 1);
        wr16(0x0F3074, 24); /* a short one */
        if (turned) {
            wr16(0x0F3076, 1);
            wr16(0x0F3078, 60);
        }
        session_stops(0x004382, 0x0044D2, 0x007514, Case[c].extra, 1);
        Poke.frame = Case[c].frame;
        Poke.a = Case[c].what == 1   ? EXTRA_LETTERS + 2u * Case[c].p
                 : Case[c].what == 2 ? P1_STATE + P_LIVES
                                     : PLAYERS_DONE;
        Poke.v = Case[c].what == 1 ? 0x1F : Case[c].what == 2 ? 0 : both ? 3 : 1;
        snprintf(name, sizeof name, "game_session, the flowers done, case %d, players %d", c,
                 both + 1);
        ok &= session_case(name, Case[c].at);
    }
    return ok;
}

/* The EXTRA bonus for each player in each episode, from the last letter to the round's end:
   with every number of lives, points that carry, and in a demo's game, which gets none. */
static bool test_session_extra(void)
{
    static const uint16_t Lives[] = {0xFFFF, 1, 2, 5, 6, 7};
    static const uint32_t Points[] = {0, 0x99999, 0x890000, 0x99989999};
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 2 * 2 * 6; k++) {
        uint32_t p = k / 2 % 2;
        uint16_t lives = Lives[k / 4];
        setup_in_round(k);
        player2_init();
        wr16(player(p) + P_LIVES, lives);
        wr16(EXTRA_LETTERS + 2 * p, 0x1F);
        wr32(P1_SCORE + 4 * p, Points[dice(4)]);
        wr16(GAME_ACTIVE, k % 5 ? 0xFFFF : 0);
        session_stops(0x0044D2, 0, 0, 0, 1);
        snprintf(name, sizeof name, "game_session, EXTRA, episode %d, player %d, lives %d",
                 (int)(k & 1) + 1, (int)p + 1, (int16_t)lives);
        ok &= session_case(name, p ? 0x006694 : 0x005818);
    }
    return ok;
}

/* The name entry's three steps after hiscore_place, for a tick or two: the start, the list as it
   goes by, and the letters, with the hand anywhere on them and anything pressed or held. */
static bool test_hiscore_names(void)
{
    static const uint16_t Repeat[] = {1, 2, 10}, Ticks[] = {1, 2, 0x1D, 0x1E, 0x1F, 0x3C};
    static const uint16_t Seconds[] = {0, 1, 0x10, 0x59, 0x60}, Key[] = {87, 99, 111};
    bool ok = true;
    char name[64];
    for (uint32_t seed = 0; seed < 3000 && ok; seed++) {
        uint16_t step = 1 + seed % 3, from = dice(26);
        setup_attract();
        Dice = 0x9E3779B9u * (seed + 1);
        wr16(0x0F6328, step);
        wr16(0x0F6326, step < 3 ? 1 + dice(3) : dice(4)); /* whose names */
        for (uint32_t i = 0; i < 25; i++)
            wr32(HISCORE_TABLE + 22 * i, some_score() >> 4 * dice(8));
        wr16(0x0F6356, (uint16_t)(from - 3)); /* the list */
        wr16(0x0F6358, dice(2));
        wr16(0x0F635A, dice(4));
        memcpy(mem + 0x0F6362, mem + 0x01FBEA, 30); /* what the start sets for the letters */
        wr16(0x0F632A, Seconds[dice(5)]);
        wr16(0x0F632C, Ticks[dice(6)]);
        for (uint32_t p = 0; p < 2; p++) {
            uint16_t place = dice(2) ? dice(25) : (uint16_t)(from + dice(3) - 2) % 25;
            uint16_t key = dice(3) ? 12 * dice(10) + dice(4) : Key[dice(3)];
            wr16(0x0F6346 + 2 * p, place);
            wr32(0x0F633A + 4 * p, HISCORE_TABLE + 22u * place + 4);
            wr32(HISCORE_BEST + 4 * p, some_score() >> 4 * dice(8));
            wr16(0x0F6342 + 2 * p, dice(9));
            wr16(0x0F6352 + 2 * p, key);
            wr16(0x0F634A + 4 * p, rd16(0x0F6368 + 4 * p) + key / 12 * 0x18);
            wr16(0x0F634C + 4 * p, rd16(0x0F636A + 4 * p) + key % 4 * 0x18);
            wr16(0x0F635E + 2 * p, Repeat[dice(3)]);
            uint16_t held = dice(0x20);
            wr16(WORK_RAM + 6 * p, held); /* now, what's new of it, and the last time */
            wr16(P1_PRESSED + 6 * p, dice(2) ? 0 : dice(2) ? 0x10 : dice(0x40));
            wr16(WORK_RAM + 4 + 6 * p, dice(4) ? held : dice(0x20));
        }
        for (int t = 0; t < 2 && ok; t++) {
            snprintf(name, sizeof name, "hiscore_check, step %d, layout %d, tick %d", step,
                     (int)seed, t);
            ok &= run(name, 0x01F830, hiscore_check, 1 << 7, false);
        }
    }
    return ok;
}

/* Everybody out: the ten seconds to go on in, run out, hurried along or used, from a
   round, its flowers and special rounds; and the end of the game, on noise where it
   clears. */
static bool test_session_over(void)
{
    static const uint16_t Special[] = {0, 0, 0x10, 5};
    bool ok = true;
    char name[64];
    for (uint32_t k = 0; k < 2 * 4 * 6; k++) {
        uint16_t special = Special[k / 2 % 4];
        int how = (int)(k / 8); /* 0-2 out: in time, by a button; 3 and 4 START, 5 no credit */
        setup_in_round(k);
        memset(mem + P1_STATE, 0, 0x100);
        wr16(PLAYERS_ON, 0);
        wr16(SPECIAL_ROUND, special);
        wr16(FLOWERS_DONE, k / 2 % 4 == 1 ? 0xFFFF : 0);
        wr16(CREDITS, how == 5 ? 0 : 0x10);
        wr32(HISCORE_BEST, 0);
        wr32(HISCORE_BEST + 4, 0);
        wr32(P1_SCORE, 0x100);
        wr32(P2_SCORE, 0x100);
        session_stops(0x004382, 0x00550A, 0x004E2C, 0, 1);
        if (how >= 3 && how < 5)
            Poke.frame = 70, Poke.a = SYSTEM_HELD, Poke.v = how == 3 ? 1 : 2;
        else if (how) {
            Poke.frame = 20, Poke.a = how == 2 ? P2_PRESSED : P1_PRESSED, Poke.v = 0x10;
            for (uint32_t a = 0x0F3052; a < 0x0F3062; a += 2)
                wr16(a, 0x5555);
            wr16(LATE_ENEMIES, 0x5555);
            wr16(ENEMIES_TURN, 0x5555);
            wr16(PLAYERS_DONE, 0x5555);
            for (uint32_t a = EXTRA_LETTERS; a < PLAYERS_ON - 2; a += 2)
                wr16(a, 0x5555);
            for (uint32_t a = 0x0F0018; a < 0x0F0030; a += 4) /* the layers' scroll */
                wr16(a, 0x55);
            wr16(0x0F3074, 0x5555);
            wr32(0x0F3076, 0x55555555);
        }
        snprintf(name, sizeof name, "game_session, all out, special %d, way %d", special, how);
        ok &= session_case(name, 0x007514);
    }
    return ok;
}

/* InRound comes first. */
static bool test_session(void)
{
    bool ok = test_session_start();
    ok &= test_session_rounds();
    ok &= test_session_tick();
    ok &= test_session_next();
    ok &= test_session_special();
    ok &= test_session_ending();
    ok &= test_session_flowers();
    ok &= test_session_extra();
    ok &= test_session_over();
    return ok;
}

/* Frames as they're waited for, and the stop as attract_loop comes round:
   at the port's charge there, and in the original past the same cycles. */
static bool board_tick(bool port, uint32_t at)
{
    if (at == 0x00072E)
        side(port)[VBLANK_FLAG] = 0xFF;
    return at == (port ? 0x0023ECu : 0x00071Eu) && ++Visits[port] == 2;
}

/* The same with a game in between, as short as they come: START, the button past the story, and
   nobody's left once round 1 is on. */
static bool InGame[2];
static bool board_start(bool port, uint32_t at)
{
    uint8_t *m = side(port);
    if (at == 0x003D06)
        InGame[port] = true;
    if (at == 0x0024B6)
        InGame[port] = false;
    if (!InGame[port])
        return board_tick(port, at);
    if (at == 0x004382) {
        memset(m + P1_STATE + P_IN, 0, 4);
        memset(m + P1_STATE + 0x80 + P_IN, 0, 4);
        memset(m + SYSTEM_HELD, 0, 2);
    }
    return board_session(port, at);
}

/* One tick of attract_loop: the end of each state and the round of demos, then each way to start a
   game, and the game. */
static bool test_attract_loop(void)
{
    bool ok = true;
    for (uint16_t state = 0; state < 4; state++)
        for (uint16_t demo = 0; demo < 3; demo++)
            for (uint16_t last = 0; last < 2; last++) {
                setup_attract();
                wr16(IO_DSW, 0xBFFF);
                wr16(CREDITS, 0);
                wr32(SOUND_REQUEST - 2, 0);
                wr16(0x080008, 0);
                wr16(0x0F2FE6, state);
                wr16(0x0F2FE8, last ? 1 : 200);
                wr16(0x0F2FEA, demo);
                setup_demo();
                /* the story's last tick, and the high scores' */
                wr32(0x0F638C, 0);
                wr16(0x0F6388, 3);
                wr16(0x0F6390, last ? 1 : 9);
                wr16(0x0F6394, 0);
                wr16(0x0F60AE, 2);
                wr16(0x0F60AC, last ? 0x22B : 5);
                for (uint32_t a = 0x0F60B0; a < 0x0F60CC; a += 2)
                    wr16(a, 1);
                wr16(0x0F3018, 0);
                wr16(0x0F0002, 0);
                wr16(0x0F0008, 0);
                Board = board_tick;
                char name[64];
                snprintf(name, sizeof name, "attract_loop, state %d, demo %d, last %d", state, demo,
                         last);
                ok &= run(name, 0x0023EC, attract_loop, ALL_REGS, false);
            }
    /* DSW and SYSTEM_HELD: free play with each start, then a credit */
    for (int k = 0; k < 6; k++) {
        setup_attract();
        memset(mem + WORK_RAM, 0, 0x7000);
        wr16(0x0F0D7A, 1);
        hiscore_init();
        wr16(EPISODE, 1);
        wr16(EPISODE_SELECT, 1);
        wr16(IO_DSW, (uint16_t)((k < 4 ? 0xB8FF : 0xBFFF) & (k & 1 ? 0xFFEF : 0xFFFF)));
        wr16(SYSTEM_HELD, k < 2 ? 1 : k < 4 ? 2 : 0);
        wr16(CREDITS, k < 4 ? 0x99 : 1);
        wr16(SOUND_REQUEST, 0);
        wr16(0x080008, 0);
        wr16(IO_P1, 0xFFEF);
        session_stops(1, 0, 0, 0, 1);
        Poke.frame = 11, Poke.a = SYSTEM_HELD, Poke.v = k < 4 ? 1 + k / 2 : 1;
        In[13] = WORK_RAM;
        InGame[0] = InGame[1] = false;
        FramesOf[0] = FramesOf[1] = 0;
        Board = board_start;
        ok &= run("attract_loop, start", 0x0023EC, attract_loop, ALL_REGS, false);
    }
    return ok;
}

/* board_frame, then the stop after main's first frame: at the port's charge
   there, and in the original past the same cycles. */
static bool board_boot(bool port, uint32_t at)
{
    board_frame(port, at);
    if (at != (port ? 0x0023F2u : 0x0039ECu))
        return false;
    if (!port)
        m68k_set_reg(M68K_REG_A7, reg(M68K_REG_A7) + 4); /* the call it's just made */
    return true;
}

/* The registers as the power-on test leaves them for main. */
static const uint32_t AtMain[15] = {0,        0x180,    0x1800000, 0, 0x40, 0, 0x40, 3,
                                    0x0F8000, 0x09BFFF, 0x0FFFFF,  0, 0,    0, 0};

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
        Board = board_boot;
        Stop = dsw & 0x100 ? 0x002322 : 0;
        char name[32];
        snprintf(name, sizeof name, "main, DSW $%02X%02X", mem[IO_DSW], mem[IO_DSW + 1]);
        ok &= run(name, 0x0022FA, game_main, 1 << 8 | 1 << 9 | 1 << 13, false);
    }
    setup();
    memset(In, 0, sizeof In); /* Musashi's at reset */
    wr16(IO_DSW, 0xBFFF);
    Board = board_boot;
    ok &= run("boot", 0x000400, reset, ALL_REGS, false);
    return ok;
}

/* The groups, each a test of its own in CMake, so that they run at once. */
static const struct {
    const char *group;
    bool (*fn)(void);
} Tests[] = {
    {"boot", test_boot},
    {"boot", test_waits},
    {"boot", test_bad_ram},
    {"boot", test_inputs},
    {"attract", test_leaves},
    {"attract", test_fades},
    {"attract", test_bookkeeping},
    {"attract", test_bookkeeping_screen},
    {"attract", test_attract_leaves},
    {"attract", test_sound},
    {"attract", test_story},
    {"attract", test_title_code},
    {"attract", test_title},
    {"attract", test_hiscores},
    {"attract", test_attract_loop},
    {"round", test_texts},
    {"round", test_player_init},
    {"round", test_scroll_in},
    {"round", test_round_init},
    {"round", test_movers},
    {"players", test_player_leaves},
    {"players", test_players},
    {"collisions", test_sprites_collide},
    {"collisions", test_collisions},
    {"objects", test_objects},
    {"boss1", test_boss1},
    {"boss2", test_boss2},
    {"boss3", test_boss3},
    {"boss4", test_boss4},
    {"boss5", test_boss5},
    {"boss6", test_boss6},
    {"boss7", test_boss7},
    {"tank", test_tank},
    {"alarms", test_alarms},
    {"robots", test_robots},
    {"brain", test_brain},
    {"orbs", test_orbs},
    {"enemies", test_enemies},
    {"round", test_demo},
    {"session", test_hiscore_place},
    {"session", test_hiscore_names},
    {"session", test_session_leaves},
    {"session", test_session},
};

/* test_diff [group]: all of them, or one group's. */
int main(int argc, char **argv)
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
    int ran = 0;
    for (size_t i = 0; i < sizeof Tests / sizeof *Tests; i++)
        if (argc < 2 || !strcmp(argv[1], Tests[i].group))
            ok &= Tests[i].fn(), ran++;
    if (!ran)
        fprintf(stderr, "diff: no group %s\n", argv[1]);
    return ok && ran ? 0 : 1;
}
