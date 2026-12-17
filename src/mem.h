#ifndef MEM_H
#define MEM_H

#include <stdint.h>

/* The main 68000's address space as one flat array, each byte at its
   original address, words big-endian (ADR 0003). The board decodes 20 bits.
   The program image sits at 0, so its data tables are read in place. */
#define MEM_SIZE 0x100000u
extern uint8_t mem[MEM_SIZE];

/* In ROM: what each sprite table entry starts as, off screen at $180, $180. */
#define SPRITE_TEMPLATE 0x016EFAu
#define SPRITE_TABLE 0x0F8000u /* 128 sprites of 16 bytes, before they go to OBJ_RAM */
#define SPRITE_TABLE_LEN 0x800u

static inline uint16_t rd16(uint32_t a)
{
    return (uint16_t)(mem[a] << 8 | mem[a + 1]);
}

static inline void wr16(uint32_t a, uint16_t v)
{
    mem[a] = (uint8_t)(v >> 8);
    mem[a + 1] = (uint8_t)v;
}

#endif
