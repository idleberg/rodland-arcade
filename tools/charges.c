/* charges <file> <start> <end>: the block-charge generator (ADR 0008). For
   each basic block of [start, end) (hex) of a program loaded at 0, such as
   out/main.bin, prints the charge its translation passes to charge() at the
   block's top: its instructions' cycles, a conditional branch counted as
   taken. When the branch falls through instead, the next block charges the
   extra too. Data-dependent instructions are listed: their translation
   charges that part at run time. Never shipped. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "m68k.h"
#include "timing.h"

#define MEM 0x100000u

static uint8_t Mem[MEM];
static bool Leader[MEM / 2];

static unsigned r8(unsigned a) { return a < MEM ? Mem[a] : 0; }
unsigned int m68k_read_memory_8(unsigned int a) { return r8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return r8(a) << 8 | r8(a + 1); }
unsigned int m68k_read_memory_32(unsigned int a)
{
    return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2);
}
void m68k_write_memory_8(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_16(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_32(unsigned int a, unsigned int v) { (void)a, (void)v; }

int main(int argc, char **argv)
{
    FILE *f = argc == 4 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        fputs(argc == 4 ? "charges: can't read the program\n"
                        : "usage: charges <file> <start> <end>\n",
              stderr);
        return 2;
    }
    fread(Mem, 1, MEM, f);
    fclose(f);
    uint32_t start = (uint32_t)strtoul(argv[2], NULL, 16);
    uint32_t end = (uint32_t)strtoul(argv[3], NULL, 16);
    if (start >= end || end > MEM || (start | end) & 1) {
        fputs("charges: start and end must be even, start below end\n", stderr);
        return 2;
    }
    timing_init();
    timing_leaders(start, end, Leader);
    for (uint32_t a = start; a < end;) {
        uint32_t block = a;
        int sum = 0;
        timing_insn in;
        do {
            in = timing_count(a);
            sum += in.cycles;
            if (in.dyn)
                printf("        data-dependent: $%06X\n", a);
            a += in.len;
        } while (a < end && !Leader[(a - start) / 2]);
        printf("$%06X %6d", block, sum);
        if (in.cond)
            printf("  falling through: %+d", in.nottaken);
        putchar('\n');
    }
    return 0;
}
