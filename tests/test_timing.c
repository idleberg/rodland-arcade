/* Musashi's cycle corrections (ADR 0008): for each, the block-charge
   generator's count, the corrected Musashi's and MAME 0.289's agree. MAME's
   numbers are from docs/research/cpu-timing.md. Also opcodes the generator
   could take for one another. No romset needed. */
#include <stdint.h>
#include <stdio.h>

#include "m68k.h"
#include "timing.h"

#define AT 0x1000u /* where each instruction under test goes */

static uint8_t Mem[0x10000];

static unsigned rd(unsigned a, int n)
{
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | Mem[(a + (unsigned)i) & 0xFFFF];
    return v;
}

static void wr(unsigned a, unsigned v, int n)
{
    for (int i = n; i--; v >>= 8)
        Mem[(a + (unsigned)i) & 0xFFFF] = (uint8_t)v;
}

unsigned int m68k_read_memory_8(unsigned int a) { return rd(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return rd(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return rd(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { wr(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { wr(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { wr(a, v, 4); }

/* Runs the instruction in words[] once and checks both counts
   against MAME's. */
static int check(const char *name, const uint16_t *words, int n, int mame)
{
    for (int i = 0; i < n; i++)
        wr(AT + 2u * (unsigned)i, words[i], 2);
    m68k_set_reg(M68K_REG_PC, AT);
    timing_insn gen = timing_count(AT);
    int musashi = timing_step();
    if (gen.cycles == mame && musashi == mame && !gen.dyn)
        return 0;
    fprintf(stderr, "timing: %s: MAME %d, generator %d%s, Musashi %d\n", name, mame, gen.cycles,
            gen.dyn ? " (data-dependent)" : "", musashi);
    return 1;
}

int main(void)
{
    wr(0, 0x8000, 4); /* reset: SSP, then PC */
    wr(4, AT, 4);
    timing_init();
    m68k_pulse_reset();
    m68k_execute(1); /* only takes the reset exception's cycles */
    int fails = 0;
    fails += check("adda.w #imm,A0", (uint16_t[]){0xD0FC, 0x1234}, 2, 12);
    fails += check("adda.l D1,A2", (uint16_t[]){0xD5C1}, 1, 8);
    fails += check("add.l D6,D7", (uint16_t[]){0xDE86}, 1, 8);
    fails += check("add.l A1,D0", (uint16_t[]){0xD089}, 1, 8);
    fails += check("adda.l A1,A0", (uint16_t[]){0xD1C9}, 1, 8);
    fails += check("sub.l D1,D0", (uint16_t[]){0x9081}, 1, 8);
    fails += check("suba.l D0,A1", (uint16_t[]){0x93C0}, 1, 8);
    fails += check("suba.w #imm,A0", (uint16_t[]){0x90FC, 0x1234}, 2, 12);
    fails += check("and.l D1,D0", (uint16_t[]){0xC081}, 1, 8);
    fails += check("or.l D1,D0", (uint16_t[]){0x8081}, 1, 8);
    fails += check("cmp.l D1,D0", (uint16_t[]){0xB081}, 1, 6);
    fails += check("andi.l #imm,D3", (uint16_t[]){0x0283, 0x0000, 0xFFFF}, 3, 16);
    /* bit numbers below 16 take 2 fewer than the maximum */
    fails += check("bchg #3,D1", (uint16_t[]){0x0841, 3}, 2, 10);
    fails += check("bclr #3,D1", (uint16_t[]){0x0881, 3}, 2, 12);
    fails += check("bset #3,D1", (uint16_t[]){0x08C1, 3}, 2, 10);
    fails += check("bclr #20,D1", (uint16_t[]){0x0881, 20}, 2, 14);
    /* ext shares movem's opcode pattern, with a data register: no register list */
    fails += check("ext.w D1", (uint16_t[]){0x4881, 0xFFFF}, 2, 4);
    fails += check("ext.l D1", (uint16_t[]){0x48C1, 0xFFFF}, 2, 4);
    fails += check("movem.l D0-D1,-(A7)", (uint16_t[]){0x48E7, 0xC000}, 2, 24);
    /* with the bit number in D0 the generator can't know it: only Musashi */
    int lo, hi;
    Mem[AT] = 0x01, Mem[AT + 1] = 0x81; /* bclr D0,D1 */
    m68k_set_reg(M68K_REG_PC, AT), m68k_set_reg(M68K_REG_D0, 3);
    lo = timing_step();
    m68k_set_reg(M68K_REG_PC, AT), m68k_set_reg(M68K_REG_D0, 20);
    hi = timing_step();
    if (lo != 8 || hi != 10 || !timing_count(AT).dyn) {
        fprintf(stderr, "timing: bclr D0,D1: Musashi %d and %d, MAME 8 and 10\n", lo, hi);
        fails++;
    }
    /* and muls by its source, here in D2 */
    static const int Muls[][2] = {{0, 38}, {1, 42}, {2, 42}, {3, 42}, {5, 46}, {10, 46}};
    for (int i = 0; i < 6; i++) {
        Mem[AT] = 0xC3, Mem[AT + 1] = 0xC2; /* muls.w D2,D1 */
        m68k_set_reg(M68K_REG_PC, AT), m68k_set_reg(M68K_REG_D2, (unsigned)Muls[i][0]);
        int cycles = timing_step();
        if (cycles != Muls[i][1] || !timing_count(AT).dyn) {
            fprintf(stderr, "timing: muls.w D2,D1 by %d: Musashi %d, MAME %d\n", Muls[i][0], cycles,
                    Muls[i][1]);
            fails++;
        }
    }
    return fails ? 1 : 0;
}
