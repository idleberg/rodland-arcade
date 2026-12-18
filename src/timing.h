#ifndef TIMING_H
#define TIMING_H

#include <stdbool.h>
#include <stdint.h>

/* 68000 cycles as MAME 0.289 counts them (ADR 0008), from one table:
   Musashi's, corrected for the four instructions where it differs. The
   hybrid times untranslated code with it, and the block-charge generator
   counts translated code's charges with it. Never shipped. Reads code
   through the host's m68k_read_memory_16/32. */

/* Initialises Musashi as a 68000 and corrects its cycle table. */
void timing_init(void);

/* Runs one instruction on Musashi and returns its cycles. */
int timing_step(void);

/* The generator's count for the instruction at pc. A conditional branch
   counts as taken; nottaken is what falling through costs on top. */
typedef struct {
    unsigned len;    /* bytes */
    int cycles;      /* the taken path, for a conditional branch */
    int nottaken;    /* extra cycles when a conditional branch falls through */
    bool cond;       /* a conditional branch: Bcc or DBcc */
    bool ends;       /* ends a basic block: branch, jump, call or return */
    bool dyn;        /* also data-dependent: the C charges the rest at run time */
    uint32_t target; /* branch target, or 0 if none is known */
} timing_insn;
timing_insn timing_count(uint32_t pc);

/* Marks the basic blocks' first instructions in [start, end): leader[(a -
   start) / 2] for address a. A block starts at start, at each branch target
   inside, and after each instruction that ends one. */
void timing_leaders(uint32_t start, uint32_t end, bool *leader);

#endif
