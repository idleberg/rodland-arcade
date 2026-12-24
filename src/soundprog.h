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
#define OKI1 0x0A0000u        /* a command, or read, its status; 2 on, a second word */
#define OKI2 0x0C0000u

/* Its RAM, likewise. */
#define TRACK_SIZE 0x0EBBBCu /* these three hold constants */
#define TRACK_VOICE_OFS 0x0EBBC0u
#define GROUP_SIZE 0x0EBBC4u
#define G0_CODE 0x0EBBC8u
#define G1_TRACKS 0x0E9C40u
#define CUR_CON 0x0EBBA0u      /* the connection, from 0, of the instrument at hand */
#define ACTIVE_CODES 0x0EBC7Cu /* the groups' codes in this timer-A tick */
#define FM_CLAIMED 0x0EBC5Cu   /* 8 words: the channels an earlier group has in it */
#define OKI1_CLAIMED 0x0EBC6Cu /* 4 words: voices 1, 2, 4 and 8, likewise */
#define OKI2_CLAIMED 0x0EBC74u /* 4 words, the last of the claims */
#define G1_MUTED 0x0EBC88u     /* the music has played in it */
#define CMD_NONZERO 0x0EBC8Eu
#define RESTORE_PENDING 0x0EBC9Cu /* a track's sequence has ended */
#define TMP_CODE 0x0EBC9Eu
#define FM_LEVEL_OFS 0x0EBCA2u
#define OKI_LEVEL_OFS 0x0EBCA4u
#define LOOP_COUNT 0x0EBCA6u
#define FADE_TIMER 0x0EBCB0u
#define MUSIC_FADING 0x0EBC40u /* in group 0's header */

/* The RAM is there again at $F0000, and an instrument in the ROM makes the program
   read it there. */
static inline uint32_t snd_addr(uint32_t a)
{
    a &= SND_MEM_SIZE - 1;
    return a < SND_RAM + SND_RAM_SIZE ? a : a - SND_RAM_SIZE;
}

static inline uint16_t snd_rd16(uint32_t a)
{
    a = snd_addr(a);
    return (uint16_t)(snd_mem[a] << 8 | snd_mem[a + 1]);
}

static inline void snd_wr16(uint32_t a, uint16_t v)
{
    a = snd_addr(a);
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

/* Translated routines, each named as in re/symbols-sound.txt with snd_ before
   it. */
void snd_reset(void); /* never returns */
void snd_command_read(void);
void snd_track_init(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code);
void snd_track_init_b(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code);
void snd_ym_write(uint16_t reg, uint16_t value, uint16_t channel);

/* The track engine's (soundtrack.c). A track is at its address, on an FM channel or an
   OKI voice's bit, and has its group's header. */
void snd_fm_track_tick(uint32_t header, uint32_t track, uint16_t channel);
/* oki 0 is oki1_track_tick, 1 oki2_track_tick. */
void snd_oki_track_tick(unsigned oki, uint32_t header, uint32_t track, uint16_t voice);
void snd_release_track(uint32_t track, uint16_t channel);
void snd_fm_set_volume(uint32_t track, uint16_t channel);
extern uint16_t SndD2High; /* D2's high word, which the original carries between tracks */

#endif
