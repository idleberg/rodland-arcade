#ifndef SOUNDPROG_H
#define SOUNDPROG_H

#include <stdint.h>

/* The translated sound program (docs/research/sound-program.md), on its own
   flat memory and clock (ADR 0011). */

/* The sound 68000's address space, as mem is main's: the program at 0, whose
   tables are read in place. */
#define SND_MEM_SIZE 0x100000u
extern uint8_t snd_mem[SND_MEM_SIZE];

#define SND_RAM 0x0E0000u
#define SND_RAM_SIZE 0x10000u

/* The board, named as in re/symbols-sound.txt. */
#define LATCH_IN 0x040000u  /* main's command */
#define LATCH_OUT 0x060000u /* the echo */
#define YM2151 0x080000u
#define YM2151_DATA 0x080002u /* read, its status */

/* Its RAM, likewise. */
#define TRACK_SIZE 0x0EBBBCu /* these three hold constants */
#define TRACK_VOICE_OFS 0x0EBBC0u
#define GROUP_SIZE 0x0EBBC4u
#define ACTIVE_CODES 0x0EBC7Cu /* the groups' codes in this timer-A tick */
#define FM_CLAIMED 0x0EBC5Cu   /* 8 words: the channels an earlier group has in it */
#define OKI2_CLAIMED 0x0EBC74u /* 4 words, the last of the claims */
#define G1_MUTED 0x0EBC88u     /* the music has played in it */
#define CMD_NONZERO 0x0EBC8Eu
#define TMP_CODE 0x0EBC9Eu
#define FM_LEVEL_OFS 0x0EBCA2u
#define OKI_LEVEL_OFS 0x0EBCA4u
#define LOOP_COUNT 0x0EBCA6u
#define FADE_TIMER 0x0EBCB0u
#define MUSIC_FADING 0x0EBC40u /* in group 0's header */

static inline uint16_t snd_rd16(uint32_t a)
{
    a &= SND_MEM_SIZE - 1;
    return (uint16_t)(snd_mem[a] << 8 | snd_mem[a + 1]);
}

static inline void snd_wr16(uint32_t a, uint16_t v)
{
    a &= SND_MEM_SIZE - 1;
    snd_mem[a] = (uint8_t)(v >> 8);
    snd_mem[a + 1] = (uint8_t)v;
}

static inline uint32_t snd_rd32(uint32_t a)
{
    return (uint32_t)snd_rd16(a) << 16 | snd_rd16(a + 2);
}

static inline void snd_wr32(uint32_t a, uint32_t v)
{
    snd_wr16(a, (uint16_t)(v >> 16));
    snd_wr16(a + 2, (uint16_t)v);
}

/* The host's, the hybrid for now. */

/* As main's charge(): called at the top of each basic block, with its original
   address and the cycles tools/charges gives it. It waits there while the sound
   side is caught up with main. */
void snd_charge(uint32_t block, unsigned cycles);
/* The board's registers. after is how many cycles of the block charged last come
   from the access's instruction on, itself included. */
uint16_t snd_read(uint32_t reg, unsigned after);
void snd_write(uint32_t reg, uint16_t v, unsigned after);

/* Runs the original routine at addr on the registers as they stand, as its bsr
   would. The call sites are what's left to translate. */
void snd_call_original(uint32_t addr);
/* The same on a track and its channel, the original's A1 and D7, where the
   original saves the registers around it. */
void snd_call_original_saved(uint32_t addr, uint32_t track, uint16_t channel);

/* Translated routines, each named as in re/symbols-sound.txt with snd_ before
   it. */
void snd_reset(void); /* never returns */
void snd_command_read(void);
void snd_track_init(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code);
void snd_track_init_b(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code);
void snd_ym_write(uint16_t reg, uint16_t value, uint16_t channel);

#endif
