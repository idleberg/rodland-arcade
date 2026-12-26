#ifndef MEM_H
#define MEM_H

#include <stdint.h>

/* The main 68000's address space as one flat array, each byte at its
   original address, words big-endian (ADR 0003). The board decodes 20 bits.
   The program image sits at 0, so its data tables are read in place. */
#define MEM_SIZE 0x100000u
extern uint8_t mem[MEM_SIZE];

/* The board, named as in re/symbols.txt. The inputs and DIPs are in mem at
   their addresses, put there by the host. */
#define IO_SYSTEM 0x080000u
#define IO_P1 0x080002u
#define IO_P2 0x080004u
#define IO_DSW 0x080006u /* active low: high byte SW1, low byte SW2 */
#define VREG_ACTIVE_LAYERS 0x084000u
#define VREG_SCROLL3 0x084008u /* x, y and flags, as are the other two */
#define VREG_SPRITE_FLAG 0x084100u
#define VREG_SCROLL1 0x084200u
#define VREG_SCROLL2 0x084208u
#define VREG_SCREEN_FLAG 0x084300u
#define VREG_SOUND_LATCH 0x084308u
#define PALETTE_RAM 0x088000u
#define OBJ_RAM 0x08E000u
#define SCROLL1_RAM 0x090000u
#define SCROLL2_RAM 0x094000u
#define SCROLL3_RAM 0x098000u
#define WORK_RAM 0x0F0000u
#define SYSTEM_HELD 0x0F000Cu
#define VBLANK_FLAG 0x0F0010u
#define FLIP_SCREEN 0x0F0D60u
#define CREDITS 0x0F0D62u
#define SOUND_REQUEST 0x0F0D64u
#define COIN_A_COINS 0x0F0D72u
#define MAP1 0x0F2FEEu /* the map in layer 1's tile RAM */
#define MAP2 0x0F2FFEu /* and in layer 2's */
#define GAME_ACTIVE 0x0F300Eu
#define DIFFICULTY 0x0F3010u
#define EPISODE 0x0F3046u
#define EPISODE_SELECT 0x0F3048u
#define ROUND 0x0F304Au        /* from 1, or -SPECIAL_ROUND in a special one */
#define ROUND_BCD 0x0F304Eu    /* as it's shown */
#define FLOWERS_DONE 0x0F3072u /* 1 with the last one picked */
#define P1_SCORE 0x0F4224u
#define P2_SCORE 0x0F4228u
#define NEW_LETTERS 0x0F4234u /* 5 words a player: the letters of EXTRA they've just got */
#define PLAYERS_ON 0x0F424Au  /* bit 0 player 1, bit 1 player 2 */
#define ENEMIES 0x0F426Au     /* 10 of $A0 bytes */
#define ENEMY_COUNT 0x0F48AAu /* the round's */
#define ENEMIES_LEFT 0x0F48ACu
#define RISERS 0x0F51A2u /* the movers: 2 of each kind */
#define DRIFTERS 0x0F51EAu
#define BOBBERS 0x0F524Eu
/* Not 0: an enemy's end leaves something. The low byte is 1 if it was player 1's, and
   the high one goes to drop_kind. */
#define DROP_BY 0x0F591Eu
#define DROP_X 0x0F5920u
#define DROP_Y 0x0F5922u
#define FLOWERS_PICKED 0x0F594Cu /* each flower's player, 1 or 2 */
#define FLOWERS 0x0F6064u        /* where each is in tile RAM, up to 16 */
#define HISCORE_TABLE 0x0F60FCu  /* 25 of 22 bytes: score, name, 2 more digits */
#define FLOWER_COUNT 0x0F63B8u   /* left */

/* Palette uploads waiting for the next vblank: four banks of 256 colours,
   each a flag word and a source pointer, 6 bytes apart. */
#define PALETTE_BANKS 0x0F496Cu

/* In ROM: what each sprite table entry starts as, off screen at $180, $180. */
#define SPRITE_TEMPLATE 0x016EFAu
#define SPRITE_TABLE 0x0F8000u /* 128 sprites of 16 bytes, before they go to OBJ_RAM */
#define SPRITE_TABLE_LEN 0x800u
#define ENEMY_SPRITES 0x0F83A0u  /* in it: one an enemy */
#define LADDER_SPRITES 0x0F8480u /* 8 ladders of 3 */

static inline uint16_t rd16(uint32_t a)
{
    a &= MEM_SIZE - 1;
    return (uint16_t)(mem[a] << 8 | mem[a + 1]);
}

static inline void wr16(uint32_t a, uint16_t v)
{
    a &= MEM_SIZE - 1;
    mem[a] = (uint8_t)(v >> 8);
    mem[a + 1] = (uint8_t)v;
}

static inline void add16(uint32_t a, uint16_t n) { wr16(a, (uint16_t)(rd16(a) + n)); }

static inline uint32_t rd32(uint32_t a) { return (uint32_t)rd16(a) << 16 | rd16(a + 2); }

static inline void wr32(uint32_t a, uint32_t v)
{
    wr16(a, (uint16_t)(v >> 16));
    wr16(a + 2, (uint16_t)v);
}

static inline void add32(uint32_t a, uint32_t n) { wr32(a, rd32(a) + n); }

#endif
