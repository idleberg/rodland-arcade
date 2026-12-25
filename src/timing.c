/* 68000 cycles as MAME 0.289 counts them (ADR 0008, docs/research/cpu-timing.md).
   Never shipped. */
#include "timing.h"

#include <stddef.h>

#include "m68k.h"

/* Musashi's per-opcode table, built by m68k_init; [0] is the 68000's. Its
   instruction handlers add the data-dependent cycles on top. */
extern unsigned char m68ki_cycles[][0x10000];

unsigned int m68k_read_disassembler_16(unsigned int a) { return m68k_read_memory_16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return m68k_read_memory_32(a); }

void timing_init(void)
{
    m68k_init(); /* builds the table once, so the corrections stay */
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    unsigned char *c = m68ki_cycles[0];
    for (unsigned r = 0; r < 8; r++) {
        c[0xD0FC | r << 9] = c[0x90FC | r << 9] = 12; /* adda.w, suba.w #imm,An: Musashi 14 */
        c[0x0280 | r] = 16;                           /* andi.l #imm,Dn: Musashi 14 */
        /* a long from a register, to a register: Musashi 6, for want of the 2 more that
           a register source takes. cmp.l and cmpa.l are 6. */
        for (unsigned s = 0; s < 8; s++) {
            c[0xD080 | r << 9 | s] = c[0xD088 | r << 9 | s] = 8; /* add.l Dn or An,Dn */
            c[0x9080 | r << 9 | s] = c[0x9088 | r << 9 | s] = 8; /* sub.l */
            c[0xD1C0 | r << 9 | s] = c[0xD1C8 | r << 9 | s] = 8; /* adda.l Dn or An,An */
            c[0x91C0 | r << 9 | s] = c[0x91C8 | r << 9 | s] = 8; /* suba.l */
            c[0xC080 | r << 9 | s] = c[0x8080 | r << 9 | s] = 8; /* and.l, or.l Dn,Dn */
        }
    }
}

/* bchg, bclr or bset on a data register: Musashi always takes the maximum,
   MAME 2 fewer for a bit number below 16. Not btst. */
static bool reg_bitop(unsigned op)
{
    return (op & 0xF038) == 0 && (op & 0xC0) && ((op & 0x0100) || (op & 0x0F00) == 0x0800);
}

int timing_step(void)
{
    unsigned pc = m68k_get_reg(NULL, M68K_REG_PC), op = m68k_read_memory_16(pc);
    int fix = 0;
    if (reg_bitop(op)) {
        unsigned bit = op & 0x0100
                           ? m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + (op >> 9 & 7)))
                           : m68k_read_memory_16(pc + 2);
        fix = (bit & 31) < 16 ? -2 : 0;
    } else if ((op & 0xF1F8) == 0xC1C0) {
        /* muls Dn,Dn: 2 for each change of bit in the source, where Musashi leaves out
           the last one of a positive number */
        if ((int16_t)m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + (op & 7))) > 0)
            fix = 2;
    }
    return m68k_execute(1) + fix; /* below an instruction's cycles runs exactly one */
}

timing_insn timing_count(uint32_t pc)
{
    char text[100];
    unsigned op = m68k_read_memory_16(pc);
    timing_insn in = {.len = m68k_disassemble(text, pc, M68K_CPU_TYPE_68000),
                      .cycles = m68ki_cycles[0][op]};
    if ((op & 0xF000) == 0x6000) { /* bra, bsr, bcc */
        int disp = (int8_t)op;
        in.target = pc + 2 + (uint32_t)(disp ? disp : (int16_t)m68k_read_memory_16(pc + 2));
        in.ends = true;
        if ((op & 0x0F00) >= 0x0200) { /* bcc: falling through costs 2 less (.b) or more (.w) */
            in.cond = true;
            in.nottaken = disp ? -2 : 2;
        }
    } else if ((op & 0xF0F8) == 0x50C8) { /* dbcc: 10 looping, 14 run out, 12 cc true */
        in.target = pc + 2 + (uint32_t)(int16_t)m68k_read_memory_16(pc + 2);
        in.ends = in.cond = true;
        in.cycles -= 2;
        in.nottaken = 4;
        in.dyn = (op & 0x0F00) != 0x0100; /* only dbf can't fall through on cc */
    } else if ((op & 0xFF80) == 0x4E80 || op == 0x4E75 || op == 0x4E73 || op == 0x4E77) {
        in.ends = true;                                          /* jsr, jmp, rts, rte, rtr */
    } else if ((op & 0xF000) == 0xE000 && (op & 0xC0) != 0xC0) { /* register shifts */
        if (op & 0x20)
            in.dyn = true; /* count in a register */
        else
            in.cycles += 2 * (int)((op >> 9 & 7) ? (op >> 9 & 7) : 8);
    } else if ((op & 0xFB80) == 0x4880 && (op & 0x38)) { /* movem, not ext: per register */
        unsigned mask = m68k_read_memory_16(pc + 2), n = 0;
        for (; mask; mask &= mask - 1)
            n++;
        in.cycles += (int)n * (op & 0x40 ? 8 : 4);
    } else if ((op & 0xF0C0) == 0xC0C0) { /* mulu, muls: per bit */
        in.dyn = true;
    } else if ((op & 0xF0F8) == 0x50C0) { /* scc Dn: 2 more if true */
        in.dyn = true;
    } else if (reg_bitop(op)) {
        if (op & 0x0100)
            in.dyn = true; /* bit number in a register */
        else if ((m68k_read_memory_16(pc + 2) & 31) < 16)
            in.cycles -= 2;
    }
    return in;
}

void timing_leaders(uint32_t start, uint32_t end, bool *leader)
{
    for (uint32_t a = start; a < end; a += 2)
        leader[(a - start) / 2] = a == start;
    for (uint32_t a = start; a < end;) {
        timing_insn in = timing_count(a);
        a += in.len;
        if (in.ends && a < end)
            leader[(a - start) / 2] = true;
        if (in.target >= start && in.target < end)
            leader[(in.target - start) / 2] = true;
    }
}
