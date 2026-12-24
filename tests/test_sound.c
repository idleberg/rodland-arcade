/* Differential tests of the sound program (ADR 0005), as test_diff's are of
   main's: Musashi runs the original on one copy of sound RAM, the C runs on
   another, and the test compares the RAM but the dead stack, every register
   access with its cycle, and the cycles. Both have a real YM2151 behind ym.h, so
   the busy waits are the program's own. Needs the romset: 77 (skip) without it. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "m68k.h"
#include "romset.h"
#include "soundprog.h"
#include "timing.h"
#include "ym.h"

#define SENTINEL 0xFFFFF0u /* return address past the bus: never real code */
#define STACK_TOP 0x0F0000u
#define STACK_DEAD 0x0EFE00u
#define MAX_STEPS 10000000L
#define MAX_LOG 20000

#define TIMER_POLL 0x0004AAu
#define MAIN_LOOP 0x0004A6u
#define COMMAND_READ 0x0004C2u

typedef struct {
    int64_t cycle;
    uint32_t addr;
    uint16_t value;
} access;

/* One side of a test: the original's or the port's. */
typedef struct {
    int64_t clock;
    access log[MAX_LOG]; /* writes, and reads of the command */
    int n;
} side;

static romset Rs;
static uint8_t Orig[SND_MEM_SIZE];
static side Sides[2]; /* the original's, the port's */
static bool Port;     /* the port's turn, its calls to the original included */
static uint16_t Command;
static uint32_t Stop; /* both sides stop here, */
static int Visits;    /* on this arrival */
static int Seen;
static jmp_buf Out;
static bool Ran[SND_MEM_SIZE / 2]; /* where the original has been, */
static uint32_t Stray;             /* and a block the port charged where it hasn't */

static uint8_t *memory(void) { return Port ? snd_mem : Orig; }

static void logged(uint32_t a, unsigned v, int64_t cycle)
{
    side *s = &Sides[Port];
    if (s->n == MAX_LOG) {
        fputs("sound: too many register accesses\n", stderr);
        exit(1);
    }
    s->log[s->n++] = (access){cycle, a, (uint16_t)v};
}

static unsigned io_read(uint32_t a, int64_t cycle)
{
    if (a == LATCH_IN) {
        logged(a, Command, cycle);
        return Command;
    }
    return a == YM2151_DATA ? ym_status(cycle) : 0;
}

static void io_write(uint32_t a, unsigned v, int64_t cycle)
{
    logged(a, v, cycle);
    if (a == YM2151 || a == YM2151_DATA)
        ym_write(a == YM2151_DATA, (uint8_t)v, cycle);
}

static unsigned read(unsigned a, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a >= LATCH_IN && a < SND_RAM)
        return io_read(a, Sides[Port].clock);
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | memory()[(a + (unsigned)i) & (SND_MEM_SIZE - 1)];
    return v;
}

static void write(unsigned a, unsigned v, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a < SND_RAM) {
        io_write(a, v, Sides[Port].clock);
        return;
    }
    for (int i = n; i--; v >>= 8)
        memory()[(a + (unsigned)i) & (SND_MEM_SIZE - 1)] = (uint8_t)v;
}

unsigned int m68k_read_memory_8(unsigned int a) { return read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { write(a, v, 4); }

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

/* The port's host. */
void snd_charge(uint32_t block, unsigned cycles)
{
    if (block == Stop && ++Seen == Visits)
        longjmp(Out, 1);
    if (!Ran[block / 2])
        Stray = block;
    Sides[1].clock += cycles;
}
uint16_t snd_read(uint32_t a, unsigned after)
{
    return (uint16_t)io_read(a, Sides[1].clock - after);
}
void snd_write(uint32_t a, uint16_t v, unsigned after) { io_write(a, v, Sides[1].clock - after); }

/* Musashi from entry until it returns, or stops. */
static void original(uint32_t entry)
{
    write(STACK_TOP - 4, SENTINEL, 4);
    set_reg(M68K_REG_A7, STACK_TOP - 4);
    set_reg(M68K_REG_PC, entry);
    for (long n = 0; reg(M68K_REG_PC) != SENTINEL; n++) {
        if (!Port && reg(M68K_REG_PC) == Stop && ++Seen == Visits)
            return;
        if (n == MAX_STEPS) {
            fprintf(stderr, "sound: $%06X doesn't return, pc $%06X\n", entry, reg(M68K_REG_PC));
            exit(1);
        }
        if (!Port)
            Ran[reg(M68K_REG_PC) / 2] = true;
        Sides[Port].clock += timing_step();
    }
}

void snd_call_original(uint32_t addr) { original(addr); }
void snd_call_original_saved(uint32_t addr, uint32_t track, uint16_t channel)
{
    unsigned r[15];
    for (int i = 0; i < 15; i++)
        r[i] = reg(M68K_REG_D0 + i);
    set_reg(M68K_REG_A1, track);
    set_reg(M68K_REG_D7, channel);
    original(addr);
    for (int i = 0; i < 15; i++)
        set_reg(M68K_REG_D0 + i, r[i]);
}

/* What a routine takes: the original's in its registers, the port's from here. */
static uint32_t D0, D1, D2, D7, A0, A1;

static void registers(void)
{
    m68k_pulse_reset();
    m68k_execute(1); /* only takes the reset exception's cycles */
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, 0);
    set_reg(M68K_REG_D0, D0), set_reg(M68K_REG_D1, D1), set_reg(M68K_REG_D2, D2);
    set_reg(M68K_REG_D7, D7), set_reg(M68K_REG_A0, A0), set_reg(M68K_REG_A1, A1);
}

static bool same(const char *name)
{
    const side *o = &Sides[0], *p = &Sides[1];
    for (int i = 0; i < o->n || i < p->n; i++) {
        access a = i < o->n ? o->log[i] : (access){0}, b = i < p->n ? p->log[i] : (access){0};
        if (a.cycle != b.cycle || a.addr != b.addr || a.value != b.value) {
            fprintf(
                stderr,
                "sound: %s: access %d: original $%06X $%04X at %lld, port $%06X $%04X at %lld\n",
                name, i, a.addr, a.value, (long long)a.cycle, b.addr, b.value, (long long)b.cycle);
            return false;
        }
    }
    for (uint32_t a = 0; a < STACK_DEAD; a++)
        if (Orig[a] != snd_mem[a]) {
            fprintf(stderr, "sound: %s: $%06X: original $%02X, port $%02X\n", name, a, Orig[a],
                    snd_mem[a]);
            return false;
        }
    if (Stray) {
        fprintf(stderr, "sound: %s: the original never runs $%06X\n", name, Stray);
        return false;
    }
    if (o->clock != p->clock)
        fprintf(stderr, "sound: %s: original %lld cycles, port %lld\n", name, (long long)o->clock,
                (long long)p->clock);
    return o->clock == p->clock;
}

/* Runs the original at entry and the port's fn on the memory the test set up,
   until they return or arrive at stop for the visits-th time, and compares. */
static bool run(const char *name, uint32_t entry, void (*fn)(void), uint32_t stop, int visits)
{
    memcpy(Orig, snd_mem, SND_MEM_SIZE);
    memset(Ran, 0, sizeof Ran);
    Stray = 0;
    Stop = stop, Visits = visits;
    for (int p = 0; p < 2; p++) {
        Port = p;
        Sides[p].clock = Sides[p].n = Seen = 0;
        ym_reset();
        registers();
        if (!p)
            original(entry);
        else if (!setjmp(Out))
            fn();
    }
    return same(name);
}

/* The program under noise, so that a missed write shows. */
static void setup(void)
{
    uint32_t x = 1;
    for (uint32_t a = 0; a < SND_MEM_SIZE; a++) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        snd_mem[a] = (uint8_t)x;
    }
    memcpy(snd_mem, Rs.sound, sizeof Rs.sound);
    snd_wr32(TRACK_SIZE, 0x1F4);
    snd_wr16(G1_MUTED, 0);
    for (uint32_t ch = 0; ch < 16; ch++)
        snd_wr16(FM_CLAIMED + 2 * ch, 0);
    D0 = D1 = D2 = D7 = A0 = A1 = 0;
}

static void port_ym_write(void) { snd_ym_write((uint16_t)D0, (uint16_t)D1, (uint16_t)D7); }

/* Free, claimed by an earlier group, or muted. */
static bool test_a_register_write_waits_for_the_chip_unless_its_channel_is_taken(void)
{
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        setup();
        D0 = 0x2B, D1 = 0xC7, D7 = 3;
        snd_wr16(FM_CLAIMED + 2 * D7, i & 1);
        snd_wr16(G1_MUTED, i >> 1);
        ok &= run("ym_write", 0x001866, port_ym_write, 0, 0);
    }
    return ok;
}

static void port_track_init(void) { snd_track_init(A0, A1, (uint16_t)D7, (uint16_t)D2); }
static void port_track_init_b(void) { snd_track_init_b(A0, A1, (uint16_t)D7, (uint16_t)D2); }

/* On an FM channel, keyed off, and on an OKI voice; for a code, and for code 0. */
static bool test_a_track_starts_from_known_state_whatever_played_on_it(void)
{
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        setup();
        snd_wr16(CMD_NONZERO, i & 1);
        A0 = 0x9040, A1 = 0x0E7D00, D7 = i & 2 ? 8 : 5, D2 = 0x14 * (i & 1);
        ok &= run("track_init", 0x000828, port_track_init, 0, 0);
        A0 = 0x9058, A1 = 0x0E2AF8;
        ok &= run("track_init_b", 0x0009C8, port_track_init_b, 0, 0);
    }
    return ok;
}

/* Through the RAM clear and the timer setup, and past the first timer-A tick. */
static bool test_reset_clears_the_ram_and_ticks_with_timer_a(void)
{
    setup();
    Command = 0;
    return run("reset", 0x000400, snd_reset, COMMAND_READ, 3);
}

/* Main's commands one after the other on the same RAM, a timer-A tick each, so
   that each finds the others' tracks as they left them: every group started,
   sent again, changed and stopped, with the music underneath, faded or not. */
static bool test_every_kind_of_command_is_taken_as_the_original_takes_it(void)
{
    static const uint16_t Commands[] = {
        0x0000, 0x0001, 0x0001, 0x0001, 0x032A, 0x032A, 0x001A, 0x041F, 0x041F, 0x0414,
        0x001A, 0x0216, 0x0216, 0x0300, 0x0400, 0x0333, 0x0225, 0x0200, 0x0114, 0x0114,
        0x0501, 0x0501, 0x0100, 0x0500, 0x00FF, 0x00FF, 0x0014, 0x001B, 0x0043, 0x0600,
        0xFF01, 0x0000, 0x0101, 0x0102, 0x0502, 0x0503, 0x0205, 0x032B, 0x032C, 0x0000,
    };
    bool ok = true;
    setup();
    memset(snd_mem + SND_RAM, 0, SND_RAM_SIZE);
    snd_wr32(TRACK_SIZE, 0x1F4);
    snd_wr32(TRACK_VOICE_OFS, 0x120);
    snd_wr32(GROUP_SIZE, 0x1F40);
    for (size_t i = 0; i < sizeof Commands / sizeof *Commands && ok; i++) {
        char name[32];
        Command = Commands[i];
        snprintf(name, sizeof name, "command %d, $%04X", (int)i, Command);
        ok &= run(name, COMMAND_READ, snd_command_read, MAIN_LOOP, 1);
    }
    return ok;
}

int main(void)
{
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("sound: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    char err[1024];
    if (!romset_load(dir, &Rs, err, sizeof err)) {
        fprintf(stderr, "sound: %s\n", err);
        return 1;
    }
    timing_init();
    bool ok = true;
    ok &= test_a_register_write_waits_for_the_chip_unless_its_channel_is_taken();
    ok &= test_a_track_starts_from_known_state_whatever_played_on_it();
    ok &= test_reset_clears_the_ram_and_ticks_with_timer_a();
    ok &= test_every_kind_of_command_is_taken_as_the_original_takes_it();
    return ok ? 0 : 1;
}
