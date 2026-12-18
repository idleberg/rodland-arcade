/* Per-routine differential tests (ADR 0005): Musashi runs an original routine
   from the decrypted program on one copy of memory, its C translation runs on
   another, identical copy, and the test compares what the routine writes and
   the registers it returns. Needs the romset: 77 (skip) without it. */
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
#define MAX_STEPS 10000000L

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

/* The port's host: test_diff has no frames or interrupts. */
void at_block(uint32_t block) { (void)block; }

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }

/* Both copies: noise, so a missed write shows, then the program at 0. */
static void setup(void)
{
    uint32_t x = 1;
    for (uint32_t a = 0; a < MEM_SIZE; a++) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        mem[a] = (uint8_t)x;
    }
    memcpy(mem, Rs.main, sizeof Rs.main);
    memcpy(Orig, mem, MEM_SIZE);
}

/* Calls the original at entry with D0-A6 from regs[0..14] and the reset
   stack, until it returns. Leaves the registers in Musashi, and returns the
   cycles it took, timed as MAME times them. */
static int64_t orig_call(uint32_t entry, const uint32_t regs[15])
{
    m68k_pulse_reset(); /* supervisor, A7 from the reset vector */
    m68k_execute(1);    /* only takes the reset exception's cycles */
    for (int r = 0; r < 15; r++)
        m68k_set_reg((m68k_register_t)(M68K_REG_D0 + r), regs[r]);
    unsigned sp = reg(M68K_REG_A7) - 4;
    orig_write(sp, SENTINEL, 4);
    m68k_set_reg(M68K_REG_A7, sp);
    m68k_set_reg(M68K_REG_PC, entry);
    int64_t cycles = 0;
    for (long n = 0; reg(M68K_REG_PC) != SENTINEL; n++) {
        if (n == MAX_STEPS) {
            fprintf(stderr, "diff: $%06X doesn't return, pc $%06X\n", entry, reg(M68K_REG_PC));
            exit(1);
        }
        cycles += timing_step();
    }
    return cycles;
}

/* True if [start, end) is the same in both copies; else names the first difference. */
static bool same_mem(uint32_t start, uint32_t end)
{
    for (uint32_t a = start; a < end; a++)
        if (mem[a] != Orig[a]) {
            fprintf(stderr, "diff: first difference at $%06X: original $%02X, port $%02X\n", a,
                    Orig[a], mem[a]);
            return false;
        }
    return true;
}

/* True if the original returned D0-A7 as the port did, in port[0..15]; else names
   the first difference. */
static bool same_regs(const uint32_t port[16])
{
    static const char *names[] = {"D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
                                  "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7"};
    for (int r = 0; r < 16; r++)
        if (reg(M68K_REG_D0 + r) != port[r]) {
            fprintf(stderr, "diff: %s: original $%08X, port $%08X\n", names[r],
                    reg(M68K_REG_D0 + r), port[r]);
            return false;
        }
    return true;
}

/* True if the port charged what the original took; else says how far off. */
static bool same_cycles(int64_t orig)
{
    if (Clock == orig)
        return true;
    fprintf(stderr, "diff: original %lld cycles, port charged %lld\n", (long long)orig,
            (long long)Clock);
    return false;
}

/* Fills the sprite table from a template in ROM; keeps every register, and
   charges what the original takes. */
static bool test_clear_sprites(void)
{
    setup();
    uint32_t regs[16];
    for (int r = 0; r < 15; r++)
        regs[r] = 0x11111111u * (uint32_t)(r + 1);
    regs[15] = orig_read(0, 4); /* A7 back at the reset stack */
    /* the port keeps every register too, so regs is what it returns */
    int64_t orig = orig_call(0x016ED2, regs);
    Clock = 0;
    clear_sprites();
    return same_mem(SPRITE_TABLE, SPRITE_TABLE + SPRITE_TABLE_LEN) && same_regs(regs) &&
           same_cycles(orig);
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
    ok &= test_clear_sprites();
    return ok ? 0 : 1;
}
